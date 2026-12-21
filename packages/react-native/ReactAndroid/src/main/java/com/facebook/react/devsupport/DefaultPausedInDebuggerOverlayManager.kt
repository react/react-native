/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.devsupport

import android.app.Activity
import android.app.Application
import android.content.Context
import android.content.res.Configuration
import android.graphics.Color
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.text.Layout
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.text.style.AbsoluteSizeSpan
import android.text.style.AlignmentSpan
import android.text.style.ForegroundColorSpan
import android.text.style.StyleSpan
import android.view.View
import android.view.WindowManager
import com.facebook.react.R
import com.facebook.react.devsupport.interfaces.DevSupportManager
import com.facebook.react.devsupport.interfaces.PausedInDebuggerOverlayManager
import java.lang.ref.WeakReference
import java.util.Collections
import java.util.WeakHashMap
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicInteger

/**
 * Shows the paused-in-debugger banner on the main thread. When the main thread is blocked, e.g. by
 * JavaScript paused on it, the banner shows from the inspector thread instead, until the main
 * thread is free again and takes it over.
 */
internal class DefaultPausedInDebuggerOverlayManager(
    private val reactInstanceDevHelper: ReactInstanceDevHelper,
    applicationContext: Context,
) : PausedInDebuggerOverlayManager {
  // Dedicated banners, so the paused state neither replaces nor is replaced by the loading
  // messages.
  private val banner = PausedDevBanner(reactInstanceDevHelper, Handler(Looper.getMainLooper()))
  private val blockedMainThreadBanner =
      PausedDevBanner(reactInstanceDevHelper, InspectorThread.handler)
  // Incremented by each show and hide, so the steps of an earlier one do nothing.
  private val generation = AtomicInteger()
  @Volatile private var blockedMainThreadBannerShown = false

  init {
    if (blockedMainThreadBanner.handler.looper != banner.handler.looper) {
      ResumedActivityTracker.register(applicationContext, reactInstanceDevHelper, this)
    }
  }

  override fun showPausedInDebuggerOverlay(
      message: String,
      listener: DevSupportManager.PausedInDebuggerOverlayCommandListener,
  ) {
    val showGeneration = generation.incrementAndGet()
    val onResume = { listener.onResume() }
    val mainThreadShown = AtomicBoolean(false)
    val blockedMainThreadShown = AtomicBoolean(false)
    val showOnMainThread = {
      if (!mainThreadShown.getAndSet(true)) {
        // The main thread owns the banner from here, so the inspector thread's window is gone
        // before the main thread goes on to anything else, such as tearing down the activity that
        // the window belongs to.
        if (blockedMainThreadShown.get()) {
          InspectorThread.runNextOnInspectorThreadSync {
            blockedMainThreadBanner.dismissImmediately()
          }
        }
        if (generation.get() == showGeneration) {
          banner.onResume = onResume
          banner.show()
        }
      }
    }
    banner.handler.post(showOnMainThread)
    if (blockedMainThreadBanner.handler.looper == banner.handler.looper) {
      return
    }
    blockedMainThreadBanner.handler.postDelayed(
        {
          // Set before checking the main thread and the activity, which check them after setting
          // their own state, so at least one of each pair sees the other. Cleared if no window is
          // added, so pausing the activity waits for the inspector thread only when there is one.
          blockedMainThreadShown.set(true)
          blockedMainThreadBannerShown = true
          val activity = ResumedActivityTracker.resumedActivity
          if (
              generation.get() == showGeneration &&
                  !mainThreadShown.get() &&
                  activity != null &&
                  activity === reactInstanceDevHelper.currentActivity
          ) {
            blockedMainThreadBanner.onResume = onResume
            blockedMainThreadBanner.show()
            // Ahead of everything the main thread runs once it is free.
            banner.handler.postAtFrontOfQueue(showOnMainThread)
          } else if (!blockedMainThreadBanner.isVisible) {
            blockedMainThreadBannerShown = false
          }
        },
        MAIN_THREAD_TIMEOUT_MS,
    )
  }

  override fun hidePausedInDebuggerOverlay() {
    val hideGeneration = generation.incrementAndGet()
    // Skipped once a later show has run, which a show's takeover at the front of the queue can do
    // before this runs.
    banner.handler.post {
      if (generation.get() == hideGeneration) {
        banner.hide()
      }
    }
    blockedMainThreadBanner.handler.post {
      if (generation.get() == hideGeneration) {
        blockedMainThreadBanner.hide()
      }
    }
  }

  /** Removes the inspector thread's banner before the activity it was added to pauses. */
  internal fun onActivityPaused() {
    if (blockedMainThreadBannerShown) {
      InspectorThread.runNextOnInspectorThreadSync {
        blockedMainThreadBanner.dismissImmediately()
        blockedMainThreadBannerShown = false
      }
    }
  }

  private companion object {
    // How long the main thread has to show the banner before the inspector thread shows it.
    private const val MAIN_THREAD_TIMEOUT_MS = 250L
  }
}

/**
 * The activity between its resume and its pause, the only time the inspector thread adds a window
 * to it. When the activity pauses, the main thread has each manager remove that window, so it is
 * gone before the main thread can tear the activity down. One per process; it holds the activity
 * and the managers weakly.
 */
private object ResumedActivityTracker : Application.ActivityLifecycleCallbacks {
  private val registered = AtomicBoolean(false)
  // Whether a lifecycle callback has reported an activity's state yet. Main thread only.
  private var lifecycleObserved = false
  @Volatile private var resumedActivityRef: WeakReference<Activity>? = null
  private val managers =
      Collections.newSetFromMap(WeakHashMap<DefaultPausedInDebuggerOverlayManager, Boolean>())

  val resumedActivity: Activity?
    get() = resumedActivityRef?.get()

  fun register(
      applicationContext: Context,
      reactInstanceDevHelper: ReactInstanceDevHelper,
      manager: DefaultPausedInDebuggerOverlayManager,
  ) {
    synchronized(managers) { managers.add(manager) }
    if (registered.getAndSet(true)) {
      return
    }
    (applicationContext.applicationContext as? Application)?.registerActivityLifecycleCallbacks(
        this
    )
    // An activity resumed before the callbacks were registered is resumed until they report
    // otherwise. Read once the host that owns the manager is set up.
    Handler(Looper.getMainLooper()).post {
      if (!lifecycleObserved) {
        resumedActivityRef = reactInstanceDevHelper.currentActivity?.let { WeakReference(it) }
      }
    }
  }

  override fun onActivityResumed(activity: Activity) {
    lifecycleObserved = true
    resumedActivityRef = WeakReference(activity)
  }

  override fun onActivityPaused(activity: Activity) {
    lifecycleObserved = true
    if (resumedActivityRef?.get() === activity) {
      resumedActivityRef = null
    }
    // A copy through toArray, which allows for weak entries cleared while it copies.
    for (manager in synchronized(managers) { ArrayList(managers) }) {
      manager.onActivityPaused()
    }
  }

  override fun onActivityCreated(activity: Activity, savedInstanceState: Bundle?) = Unit

  override fun onActivityStarted(activity: Activity) = Unit

  override fun onActivityStopped(activity: Activity) = Unit

  override fun onActivitySaveInstanceState(activity: Activity, outState: Bundle) = Unit

  override fun onActivityDestroyed(activity: Activity) = Unit
}

/**
 * The paused-in-debugger state of the dev banner: a yellow capsule with a leading pause icon and a
 * "Tap to resume" line, over a dimmed app that takes no touches. It stays on top of any loading
 * banner, and a tap on it resumes.
 */
internal class PausedDevBanner(
    private val reactInstanceDevHelper: ReactInstanceDevHelper,
    override val handler: Handler,
) : DevBanner(reactInstanceDevHelper) {
  var onResume: (() -> Unit)? = null

  fun show() {
    // The debugger frontend sends a generic message with each pause; the banner shows React
    // Native's own wording, which also tells someone who is not debugging what happened to the app.
    val nightMode =
        reactInstanceDevHelper.currentActivity
            ?.resources
            ?.configuration
            ?.uiMode
            ?.and(Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES
    show(
        PAUSED_MESSAGE,
        Color.BLACK,
        if (nightMode) BACKGROUND_COLOR else BACKGROUND_COLOR_LIGHT,
        dismissButton = false,
    )
  }

  // Below the loading banners' windows, so they stay readable and tappable above the dimming while
  // the app is paused.
  override val windowLayoutType: Int = WindowManager.LayoutParams.TYPE_APPLICATION_PANEL

  override val dimsBackground: Boolean = true

  override val stackLevel: Int = 0

  override val minHeightDp: Float = MIN_HEIGHT_DP

  override val labelPaddingDp: LabelPadding =
      LabelPadding(top = 8f, start = (MIN_HEIGHT_DP - ICON_SIZE_DP) / 2, bottom = 8f, end = 20f)

  override val leadingIconRes: Int = R.drawable.ic_dev_loading_pause

  override val leadingIconSizeDp: Float = ICON_SIZE_DP

  override val messageGravity: Int = android.view.Gravity.START

  override fun formatMessage(pill: View, message: String, textColor: Int): CharSequence {
    val subtitle = pill.resources.getString(R.string.catalyst_paused_tap_to_resume)
    return SpannableStringBuilder(message).apply {
      val start = length + 1
      append("\n").append(subtitle)
      val flags = Spanned.SPAN_EXCLUSIVE_EXCLUSIVE
      setSpan(AbsoluteSizeSpan(SUBTITLE_TEXT_SIZE_SP, true), start, length, flags)
      setSpan(StyleSpan(android.graphics.Typeface.NORMAL), start, length, flags)
      setSpan(ForegroundColorSpan(withAlpha(textColor, 0.6f)), start, length, flags)
      setSpan(AlignmentSpan.Standard(Layout.Alignment.ALIGN_CENTER), start, length, flags)
    }
  }

  override fun contentDescription(pill: View, message: String): CharSequence =
      "$message. ${pill.resources.getString(R.string.catalyst_paused_tap_to_resume)}."

  override fun onTap() {
    onResume?.invoke()
  }

  private companion object {
    private const val PAUSED_MESSAGE = "App paused in debugger"
    private const val MIN_HEIGHT_DP = 50f
    private const val ICON_SIZE_DP = 26f
    private const val SUBTITLE_TEXT_SIZE_SP = 10
    private val BACKGROUND_COLOR = Color.rgb(255, 235, 140)
    private val BACKGROUND_COLOR_LIGHT = Color.rgb(255, 243, 174)

    private fun withAlpha(color: Int, alpha: Float): Int =
        Color.argb((alpha * 255).toInt(), Color.red(color), Color.green(color), Color.blue(color))
  }
}
