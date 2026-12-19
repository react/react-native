/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.core

import android.app.Activity
import android.app.ActivityManager
import android.app.Application
import android.content.Context
import android.hardware.display.DisplayManager
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.util.SparseArray
import android.view.Choreographer
import android.view.Display
import com.facebook.proguard.annotations.DoNotStrip
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.LifecycleEventListener
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.UiThreadUtil
import com.facebook.react.bridge.WritableArray
import com.facebook.react.common.LifecycleState
import com.facebook.react.common.SystemClock.currentTimeMillis
import com.facebook.react.common.SystemClock.nanoTime
import com.facebook.react.common.SystemClock.uptimeMillis
import com.facebook.react.common.annotations.internal.LegacyArchitecture
import com.facebook.react.devsupport.interfaces.DevSupportManager
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.jstasks.HeadlessJsTaskContext
import com.facebook.react.jstasks.HeadlessJsTaskEventListener
import java.util.Collections
import java.util.PriorityQueue
import java.util.WeakHashMap
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.concurrent.Volatile
import kotlin.math.abs
import kotlin.math.ceil
import kotlin.math.max
import kotlin.math.sign

/**
 * This class is the native implementation for JS timer execution on Android. It schedules JS timers
 * to be invoked on frame boundaries using [ReactChoreographer].
 */
public open class JavaTimerManager(
    private val reactApplicationContext: ReactApplicationContext,
    private val javaScriptTimerExecutor: JavaScriptTimerExecutor,
    private val reactChoreographer: ReactChoreographer,
    private val devSupportManager: DevSupportManager,
) : LifecycleEventListener, HeadlessJsTaskEventListener {
  private class Timer(
      val timerId: Int,
      var targetTime: Long,
      val interval: Int,
      val repeat: Boolean,
  )

  private val timerGuard = Any()
  private val idleCallbackGuard = Any()
  private val timerIdsToTimers: SparseArray<Timer> = SparseArray()
  private val isPaused = AtomicBoolean(true)
  private val isDestroyed = AtomicBoolean(false)
  private val isRunningTasks = AtomicBoolean(false)
  @Volatile private var appForegroundTracker: AppForegroundTracker? = null
  private val timerFrameCallback = TimerFrameCallback()
  private val idleFrameCallback = IdleFrameCallback()
  private var currentIdleCallbackRunnable: IdleCallbackRunnable? = null
  @Volatile private var frameCallbackPosted = false
  private var frameIdleCallbackPosted = false
  private var sendIdleEvents = false

  // With scheduleTimersFrameCallbackByDueTimeAndroid, while timers are not stopped and the queue is
  // not empty, exactly one of these holds: the frame callback is posted, or a wake-up is pending
  // that posts it timerFrameWindowMs before the earliest timer is due.
  // updateTimerFrameCallback restores this on the UI thread after every change.
  private val uiHandler = Handler(Looper.getMainLooper())
  // UI thread only. Two frame periods of the app's display, so a frame begins between the wake-up
  // and the due time even if the wake-up runs up to a frame late, and the timer fires on the same
  // frame as when the callback is re-posted every frame. Refreshed when timers start.
  private var timerFrameWindowMs = ceil(2 * DEFAULT_FRAME_PERIOD_MS).toLong()
  // UI thread only.
  private var wakeUpTargetTime = NO_WAKE_UP
  private val timerWakeUp = Runnable {
    wakeUpTargetTime = NO_WAKE_UP
    if (!isStopped()) {
      setChoreographerCallback()
    }
  }
  private val isUpdatePending = AtomicBoolean(false)
  private val timerFrameCallbackUpdate = Runnable {
    isUpdatePending.set(false)
    updateTimerFrameCallback()
  }

  // We store timers sorted by finish time.
  private val timers: PriorityQueue<Timer> =
      PriorityQueue(TIMER_QUEUE_CAPACITY) { lhs, rhs -> (lhs.targetTime - rhs.targetTime).sign }

  init {
    reactApplicationContext.addLifecycleEventListener(this)
    HeadlessJsTaskContext.getInstance(reactApplicationContext).addTaskEventListener(this)
    if (ReactNativeFeatureFlags.keepTimersRunningWhileHostPausedAndroid()) {
      // The host may never resume (e.g. no React screen is shown), so start timers here.
      UiThreadUtil.runOnUiThread {
        if (!isDestroyed.get()) {
          (reactApplicationContext.applicationContext as? Application)?.let {
            appForegroundTracker = AppForegroundTracker(it)
          }
          if (appForegroundTracker?.isInForeground != false) {
            updateTimerFrameWindow()
            setChoreographerCallback()
            maybeSetChoreographerIdleCallback()
          }
        }
      }
    }
  }

  override fun onHostPause() {
    isPaused.set(true)
    clearFrameCallback()
    maybeIdleCallback()
  }

  override fun onHostDestroy() {
    clearFrameCallback()
    maybeIdleCallback()
  }

  override fun onHostResume() {
    isPaused.set(false)
    // TODO(5195192) Investigate possible problems related to restarting all tasks at the same
    // moment
    updateTimerFrameWindow()
    setChoreographerCallback()
    maybeSetChoreographerIdleCallback()
  }

  // UI thread.
  private fun updateTimerFrameWindow() {
    if (!ReactNativeFeatureFlags.scheduleTimersFrameCallbackByDueTimeAndroid()) {
      return
    }
    val display =
        reactApplicationContext.currentActivity?.window?.decorView?.display
            ?: (reactApplicationContext.getSystemService(Context.DISPLAY_SERVICE)
                    as? DisplayManager)
                ?.getDisplay(Display.DEFAULT_DISPLAY)
    val refreshRate = display?.refreshRate?.takeIf { it > 0f } ?: (1000f / DEFAULT_FRAME_PERIOD_MS)
    val framePeriodMs = (1000f / refreshRate).coerceIn(MIN_FRAME_PERIOD_MS, MAX_FRAME_PERIOD_MS)
    timerFrameWindowMs = ceil(2 * framePeriodMs).toLong()
  }

  override fun onHeadlessJsTaskStart(taskId: Int) {
    if (!isRunningTasks.getAndSet(true)) {
      setChoreographerCallback()
      maybeSetChoreographerIdleCallback()
    }
  }

  override fun onHeadlessJsTaskFinish(taskId: Int) {
    val headlessJsTaskContext = HeadlessJsTaskContext.getInstance(reactApplicationContext)
    if (!headlessJsTaskContext.hasActiveTasks()) {
      isRunningTasks.set(false)
      clearFrameCallback()
      maybeIdleCallback()
    }
  }

  public open fun onInstanceDestroy() {
    HeadlessJsTaskContext.getInstance(reactApplicationContext).removeTaskEventListener(this)
    reactApplicationContext.removeLifecycleEventListener(this)
    isDestroyed.set(true)
    clearFrameCallback()
    clearChoreographerIdleCallback()
    // Registration happens on the UI thread, so unregister there to not race with it.
    UiThreadUtil.runOnUiThread {
      appForegroundTracker?.unregister()
      appForegroundTracker = null
    }
  }

  // Timers always stop once the instance is destroyed: its JS thread and runtime are gone, so
  // headless tasks left active on its context can no longer run JS. With the flag, timers keep
  // running while no React screen is resumed but another activity of the app is (e.g. a native
  // screen covers the React one), and stop while no activity of the app is resumed: in the
  // background, where iOS suspends the app but Android keeps the process running, and between one
  // screen pausing and the next resuming, as they do without the flag.
  private fun isStopped(): Boolean =
      isDestroyed.get() ||
          (!isRunningTasks.get() &&
              if (ReactNativeFeatureFlags.keepTimersRunningWhileHostPausedAndroid()) {
                appForegroundTracker?.isInForeground == false
              } else {
                isPaused.get()
              })

  @LegacyArchitecture
  private fun maybeSetChoreographerIdleCallback() {
    synchronized(idleCallbackGuard) {
      if (sendIdleEvents) {
        setChoreographerIdleCallback()
      }
    }
  }

  @LegacyArchitecture
  private fun maybeIdleCallback() {
    if (isStopped()) {
      clearFrameCallback()
    }
  }

  private fun setChoreographerCallback() {
    if (!frameCallbackPosted) {
      if (ReactNativeFeatureFlags.scheduleTimersFrameCallbackByDueTimeAndroid()) {
        cancelTimerWakeUp()
      }
      reactChoreographer.postFrameCallback(
          ReactChoreographer.CallbackType.TIMERS_EVENTS,
          timerFrameCallback,
      )
      frameCallbackPosted = true
    }
  }

  /**
   * Restores the invariant above. Posts the frame callback if headless JS tasks are running or the
   * earliest timer is due within two frame periods, otherwise keeps one wake-up aimed at the
   * earliest timer, or none while there are no timers or timers are stopped. Idempotent.
   */
  private fun updateTimerFrameCallback() {
    UiThreadUtil.assertOnUiThread()
    if (frameCallbackPosted) {
      // Its frame updates again.
      return
    }
    if (isStopped()) {
      cancelTimerWakeUp()
      return
    }
    val nextTargetTime = synchronized(timerGuard) { timers.peek()?.targetTime }
    val timeUntilNext = nextTargetTime?.let { it - nanoTime() / 1000000 }
    when {
      isRunningTasks.get() || (timeUntilNext != null && timeUntilNext <= timerFrameWindowMs) ->
          setChoreographerCallback()
      nextTargetTime == null || timeUntilNext == null -> cancelTimerWakeUp()
      nextTargetTime != wakeUpTargetTime -> {
        cancelTimerWakeUp()
        uiHandler.postDelayed(timerWakeUp, timeUntilNext - timerFrameWindowMs)
        wakeUpTargetTime = nextTargetTime
      }
    }
  }

  private fun cancelTimerWakeUp() {
    if (wakeUpTargetTime != NO_WAKE_UP) {
      uiHandler.removeCallbacks(timerWakeUp)
      wakeUpTargetTime = NO_WAKE_UP
    }
  }

  /**
   * Any thread: runs [updateTimerFrameCallback] on the UI thread, at most one pending at a time.
   */
  private fun requestTimerFrameCallbackUpdate() {
    if (!frameCallbackPosted && isUpdatePending.compareAndSet(false, true)) {
      uiHandler.post(timerFrameCallbackUpdate)
    }
  }

  private fun clearFrameCallback() {
    if (frameCallbackPosted && isStopped()) {
      reactChoreographer.removeFrameCallback(
          ReactChoreographer.CallbackType.TIMERS_EVENTS,
          timerFrameCallback,
      )
      frameCallbackPosted = false
    }
    if (ReactNativeFeatureFlags.scheduleTimersFrameCallbackByDueTimeAndroid()) {
      if (UiThreadUtil.isOnUiThread()) {
        updateTimerFrameCallback()
      } else {
        requestTimerFrameCallbackUpdate()
      }
    }
  }

  @LegacyArchitecture
  private fun setChoreographerIdleCallback() {
    if (!frameIdleCallbackPosted) {
      reactChoreographer.postFrameCallback(
          ReactChoreographer.CallbackType.IDLE_EVENT,
          idleFrameCallback,
      )
      frameIdleCallbackPosted = true
    }
  }

  @LegacyArchitecture
  private fun clearChoreographerIdleCallback() {
    if (frameIdleCallbackPosted) {
      reactChoreographer.removeFrameCallback(
          ReactChoreographer.CallbackType.IDLE_EVENT,
          idleFrameCallback,
      )
      frameIdleCallbackPosted = false
    }
  }

  /**
   * A method to be used for synchronously creating a timer. The timer will not be invoked until the
   * next frame, regardless of whether it has already expired (i.e. the delay is 0).
   *
   * @param timerId An identifier for the callback that can be passed to JS or C++ to invoke it.
   * @param delay The time in ms before the callback should be invoked.
   * @param repeat Whether the timer should be repeated (used for setInterval).
   */
  @DoNotStrip
  public open fun createTimer(timerId: Int, delay: Long, repeat: Boolean) {
    val initialTargetTime = nanoTime() / 1000000 + delay
    val timer = Timer(timerId, initialTargetTime, delay.toInt(), repeat)
    synchronized(timerGuard) {
      timers.add(timer)
      timerIdsToTimers.put(timerId, timer)
    }
    if (ReactNativeFeatureFlags.scheduleTimersFrameCallbackByDueTimeAndroid()) {
      requestTimerFrameCallbackUpdate()
    }
  }

  /**
   * A method to be used for asynchronously creating a timer. If the timer has already expired,
   * (based on the provided jsSchedulingTime) then it will be immediately invoked.
   *
   * @param timerId An identifier that can be passed back to JS to invoke the callback.
   * @param duration The time in ms before the callback should be invoked.
   * @param jsSchedulingTime The time (ms since epoch) when this timer was created in JS.
   * @param repeat Whether the timer should be repeated (used for setInterval)
   */
  public open fun createAndMaybeCallTimer(
      timerId: Int,
      duration: Int,
      jsSchedulingTime: Double,
      repeat: Boolean,
  ) {
    val deviceTime = currentTimeMillis()
    val remoteTime = jsSchedulingTime.toLong()

    // If the times on the server and device have drifted throw an exception to warn the developer
    // that things might not work or results may not be accurate. This is required only for
    // developer builds.
    if (devSupportManager.devSupportEnabled) {
      val driftTime = abs(remoteTime - deviceTime)
      if (driftTime > 60000) {
        javaScriptTimerExecutor.emitTimeDriftWarning(
            "Debugger and device times have drifted by more than 60s. Please correct this by " +
                "running adb shell \"date `date +%m%d%H%M%Y.%S`\" on your debugger machine.",
        )
      }
    }

    // Adjust for the amount of time it took for native to receive the timer registration call
    val adjustedDuration = max(0, remoteTime - deviceTime + duration)
    if (duration == 0 && !repeat) {
      val timerToCall = Arguments.createArray()
      timerToCall.pushInt(timerId)
      javaScriptTimerExecutor.callTimers(timerToCall)
      return
    }
    createTimer(timerId, adjustedDuration, repeat)
  }

  @DoNotStrip
  public open fun deleteTimer(timerId: Int) {
    synchronized(timerGuard) {
      val timer = timerIdsToTimers[timerId] ?: return
      timerIdsToTimers.remove(timerId)
      timers.remove(timer)
    }
    if (ReactNativeFeatureFlags.scheduleTimersFrameCallbackByDueTimeAndroid()) {
      requestTimerFrameCallbackUpdate()
    }
  }

  @DoNotStrip
  @LegacyArchitecture
  public open fun setSendIdleEvents(sendIdleEvents: Boolean) {
    synchronized(idleCallbackGuard) { this.sendIdleEvents = sendIdleEvents }
    UiThreadUtil.runOnUiThread {
      synchronized(idleCallbackGuard) {
        if (sendIdleEvents) {
          setChoreographerIdleCallback()
        } else {
          clearChoreographerIdleCallback()
        }
      }
    }
  }

  /**
   * Returns a bool representing whether there are any active timers that will be fired within a
   * certain period of time. Disregards repeating timers (setInterval). Used for testing to
   * determine if RN is idle.
   *
   * @param rangeMs The time range, in ms, to check
   * @return True if there are pending timers within the given range; false otherwise
   */
  internal fun hasActiveTimersInRange(rangeMs: Long): Boolean {
    synchronized(timerGuard) {
      val nextTimer =
          timers.peek()
              ?: // Timers queue is empty
              return false
      if (isTimerInRange(nextTimer, rangeMs)) {
        // First check the next timer, so we can avoid iterating over the entire queue if it's
        // already within range.
        return true
      }
      for (timer in timers) {
        if (isTimerInRange(timer, rangeMs)) {
          return true
        }
      }
    }
    return false
  }

  // Tracks whether any activity of the app is resumed, independently of the React host.
  private inner class AppForegroundTracker(private val application: Application) :
      Application.ActivityLifecycleCallbacks {
    // Tracked by identity: a pause of an activity resumed before registration must not cancel the
    // resume of another one.
    private val resumedActivities = Collections.newSetFromMap(WeakHashMap<Activity, Boolean>())

    // Activities resumed before registration aren't seen by these callbacks, so the process
    // importance decides the initial state.
    @Volatile
    var isInForeground: Boolean =
        ActivityManager.RunningAppProcessInfo()
            .also { ActivityManager.getMyMemoryState(it) }
            .importance == ActivityManager.RunningAppProcessInfo.IMPORTANCE_FOREGROUND
      private set

    init {
      // Unlike other activities resumed before registration, the React host's is known to be.
      if (reactApplicationContext.lifecycleState == LifecycleState.RESUMED) {
        reactApplicationContext.currentActivity?.let {
          resumedActivities.add(it)
          isInForeground = true
        }
      }
      application.registerActivityLifecycleCallbacks(this)
    }

    fun unregister() {
      application.unregisterActivityLifecycleCallbacks(this)
    }

    override fun onActivityResumed(activity: Activity) {
      resumedActivities.add(activity)
      if (!isInForeground) {
        isInForeground = true
        setChoreographerCallback()
        maybeSetChoreographerIdleCallback()
      }
    }

    override fun onActivityPaused(activity: Activity) {
      resumedActivities.remove(activity)
      if (resumedActivities.isEmpty() && isInForeground) {
        isInForeground = false
        clearFrameCallback()
        maybeIdleCallback()
      }
    }

    override fun onActivityCreated(activity: Activity, savedInstanceState: Bundle?) = Unit

    // Covered by onActivityResumed, which follows once the activity comes to the front. Starting
    // alone doesn't count: the next screen starts before the previous one stops, which would leave
    // no gap for timers to stop in, unlike without the flag.
    override fun onActivityStarted(activity: Activity) = Unit

    // Covered by onActivityPaused, which always comes before a resumed activity stops.
    override fun onActivityStopped(activity: Activity) = Unit

    override fun onActivitySaveInstanceState(activity: Activity, outState: Bundle) = Unit

    override fun onActivityDestroyed(activity: Activity) = Unit
  }

  private inner class TimerFrameCallback : Choreographer.FrameCallback {
    // Temporary map for constructing the individual arrays of timers to call
    private var timersToCall: WritableArray? = null

    /** Calls all timers that have expired since the last time this frame callback was called. */
    override fun doFrame(frameTimeNanos: Long) {
      if (isStopped()) {
        return
      }
      val frameTimeMillis = frameTimeNanos / 1000000
      synchronized(timerGuard) {
        while (!timers.isEmpty() && timers.peek()!!.targetTime < frameTimeMillis) {
          val timer = timers.poll()
          if (timer == null) {
            break
          }
          if (timersToCall == null) {
            timersToCall = Arguments.createArray()
          }
          timersToCall?.pushInt(timer.timerId)
          if (timer.repeat) {
            timer.targetTime = frameTimeMillis + timer.interval
            timers.add(timer)
          } else {
            timerIdsToTimers.remove(timer.timerId)
          }
        }
      }
      timersToCall?.let { timers ->
        javaScriptTimerExecutor.callTimers(timers)
        timersToCall = null
      }
      if (ReactNativeFeatureFlags.scheduleTimersFrameCallbackByDueTimeAndroid()) {
        frameCallbackPosted = false
        updateTimerFrameCallback()
      } else {
        reactChoreographer.postFrameCallback(ReactChoreographer.CallbackType.TIMERS_EVENTS, this)
      }
    }
  }

  private inner class IdleFrameCallback : Choreographer.FrameCallback {
    override fun doFrame(frameTimeNanos: Long) {
      if (isStopped()) {
        return
      }

      // If the JS thread is busy for multiple frames we cancel any other pending runnable.
      // We also capture the idleCallbackRunnable to tentatively fix:
      // https://github.com/facebook/react-native/issues/44842
      // https://github.com/facebook/react-native/issues/54983
      currentIdleCallbackRunnable?.cancel()
      val idleCallbackRunnable = IdleCallbackRunnable(frameTimeNanos)
      currentIdleCallbackRunnable = idleCallbackRunnable
      reactApplicationContext.runOnJSQueueThread(idleCallbackRunnable)
      reactChoreographer.postFrameCallback(ReactChoreographer.CallbackType.IDLE_EVENT, this)
    }
  }

  @LegacyArchitecture
  private inner class IdleCallbackRunnable(private val frameStartTime: Long) : Runnable {
    @Volatile private var isCancelled = false

    override fun run() {
      if (isCancelled) {
        return
      }
      val frameTimeMillis = frameStartTime / 1000000
      val timeSinceBoot = uptimeMillis()
      val frameTimeElapsed = timeSinceBoot - frameTimeMillis
      val time = currentTimeMillis()
      val absoluteFrameStartTime = time - frameTimeElapsed
      if (FRAME_DURATION_MS - frameTimeElapsed.toFloat() < IDLE_CALLBACK_FRAME_DEADLINE_MS) {
        return
      }
      val sendIdleEvents: Boolean
      synchronized(idleCallbackGuard) { sendIdleEvents = this@JavaTimerManager.sendIdleEvents }
      if (sendIdleEvents) {
        javaScriptTimerExecutor.callIdleCallbacks(absoluteFrameStartTime.toDouble())
      }
      currentIdleCallbackRunnable = null
    }

    fun cancel() {
      isCancelled = true
    }
  }

  private companion object {
    // These timing constants should be kept in sync with the ones in `JSTimers.js`.
    // The minimum time in milliseconds left in the frame to call idle callbacks.
    private const val IDLE_CALLBACK_FRAME_DEADLINE_MS = 1f

    // The total duration of a frame in milliseconds, this assumes that devices run at 60 fps.
    // TODO: Lower frame duration on devices that are too slow to run consistently
    // at 60 fps.
    private const val FRAME_DURATION_MS = 1000f / 60f

    private const val TIMER_QUEUE_CAPACITY = 11

    // Frame period used for the timer wake-up window when the display's is unknown (60 Hz), and the
    // bounds it is clamped to (250 Hz to about 29 Hz).
    private const val DEFAULT_FRAME_PERIOD_MS = 1000f / 60f
    private const val MIN_FRAME_PERIOD_MS = 4f
    private const val MAX_FRAME_PERIOD_MS = 34f

    private const val NO_WAKE_UP = Long.MIN_VALUE

    private fun isTimerInRange(timer: Timer, rangeMs: Long): Boolean =
        !timer.repeat && timer.interval < rangeMs
  }
}
