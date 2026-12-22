/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.modal

import android.app.Activity
import android.app.Dialog
import android.content.DialogInterface
import android.graphics.Insets
import android.graphics.Rect
import android.os.Looper
import android.os.SystemClock
import android.view.MotionEvent
import android.view.View
import android.view.WindowInsets
import android.view.WindowManager
import android.widget.FrameLayout
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.bridge.queue.MessageQueueThread
import com.facebook.react.bridge.queue.ReactQueueConfiguration
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.soloader.SoLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.mock
import org.mockito.kotlin.whenever
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.android.controller.ActivityController
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ReactModalHostViewContentSizedTest {
  private lateinit var controller: ActivityController<Activity>
  private lateinit var reactContext: ReactApplicationContext
  private lateinit var parent: FrameLayout
  private lateinit var host: ReactModalHostView
  private lateinit var content: View

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    SoLoader.setInTestMode()
    controller = Robolectric.buildActivity(Activity::class.java).setup()
    val activity = controller.get()
    DisplayMetricsHolder.initDisplayMetrics(activity)
    reactContext = createTestReactApplicationContext()
    parent = FrameLayout(activity)
    activity.setContentView(parent)
    val themedContext = ThemedReactContext(reactContext, activity, null, -1)
    // This fixture doesn't start a React instance; supply its queues for dialog layout callbacks.
    val queueThread = mock<MessageQueueThread>()
    val queues = mock<ReactQueueConfiguration>()
    whenever(queues.getUIQueueThread()).thenReturn(queueThread)
    whenever(queues.getNativeModulesQueueThread()).thenReturn(queueThread)
    whenever(queues.getJSQueueThread()).thenReturn(queueThread)
    themedContext.initializeMessageQueueThreads(queues)
    host = ReactModalHostView(themedContext)
    host.contentSized = true
    content = View(activity)
    host.addView(content, 0)
    parent.addView(host, FrameLayout.LayoutParams(320, 240))
    reactContext.onHostResume(activity)
  }

  @After
  fun tearDown() {
    host.onDropInstance()
    if (!controller.get().isDestroyed) {
      controller.pause().stop().destroy()
    }
  }

  @Test
  fun excludesHorizontalAndVerticalInsetsFromPresentingSize() {
    val decor = mock<View>()
    whenever(decor.width).thenReturn(800)
    whenever(decor.height).thenReturn(480)
    whenever(decor.rootWindowInsets)
        .thenReturn(
            WindowInsets.Builder()
                .setInsets(WindowInsets.Type.systemBars(), Insets.of(0, 24, 72, 0))
                .setInsets(WindowInsets.Type.displayCutout(), Insets.of(30, 0, 0, 0))
                .build()
        )

    assertThat(getContentSizedPresentingBounds(decor)).isEqualTo(Rect(30, 24, 728, 480))
  }

  @Test
  fun waitsForPositiveBoundsBeforeShowing() {
    var showCount = 0
    host.onShowListener = DialogInterface.OnShowListener { showCount++ }
    host.layout(0, 0, 320, 240)
    content.layout(0, 0, 120, 0)
    host.showOrUpdate()
    host.transparent = true
    host.animationType = "fade"
    host.showOrUpdate()
    shadowOf(Looper.getMainLooper()).idle()
    assertThat(host.dialog).isNull()
    assertThat(showCount).isZero()

    content.layout(0, 0, 120, 80)
    shadowOf(Looper.getMainLooper()).idle()
    val dialog = checkNotNull(host.dialog)
    assertThat(dialog.isShowing).isTrue()
    assertThat(dialog.window?.attributes?.width).isEqualTo(120)
    assertThat(dialog.window?.attributes?.height).isEqualTo(80)
    assertThat(dialog.window?.attributes?.flags?.and(WindowManager.LayoutParams.FLAG_DIM_BEHIND))
        .isZero()
    assertThat(showCount).isEqualTo(1)

    content.layout(0, 0, 160, 100)
    shadowOf(Looper.getMainLooper()).idle()
    assertThat(host.dialog).isSameAs(dialog)
    assertThat(dialog.window?.attributes?.width).isEqualTo(160)
    assertThat(dialog.window?.attributes?.height).isEqualTo(100)
    assertThat(showCount).isEqualTo(1)
  }

  @Test
  fun updatesAnExistingDialogWhileContentHasZeroBounds() {
    content.layout(0, 0, 120, 80)
    val dialog = checkNotNull(host.dialog)
    val window = checkNotNull(dialog.window)
    assertThat(window.attributes.flags and WindowManager.LayoutParams.FLAG_DIM_BEHIND).isNotZero()

    content.layout(0, 0, 120, 0)
    host.transparent = true
    host.showOrUpdate()

    assertThat(host.dialog).isSameAs(dialog)
    assertThat(window.attributes.flags and WindowManager.LayoutParams.FLAG_DIM_BEHIND).isZero()
    assertThat(window.attributes.height).isEqualTo(80)
  }

  @Test
  fun dismissesBeforeWaitingForBoundsWhenRecreationIsRequired() {
    content.layout(0, 0, 120, 80)
    val firstDialog = checkNotNull(host.dialog)

    content.layout(0, 0, 120, 0)
    host.animationType = "slide"
    host.showOrUpdate()

    assertThat(firstDialog.isShowing).isFalse()
    assertThat(host.dialog).isNull()

    content.layout(0, 0, 120, 80)
    assertThat(host.dialog).isNotSameAs(firstDialog)
    assertThat(host.dialog?.isShowing).isTrue()
  }

  @Test
  fun switchingToContentSizedWaitsForChildBounds() {
    host.contentSized = false
    host.layout(0, 0, 320, 240)
    host.showOrUpdate()
    val fullScreenDialog = checkNotNull(host.dialog)
    assertThat(fullScreenDialog.isShowing).isTrue()

    host.contentSized = true
    host.showOrUpdate()
    assertThat(fullScreenDialog.isShowing).isFalse()
    assertThat(host.dialog).isNull()

    content.layout(0, 0, 120, 80)
    val contentSizedDialog = checkNotNull(host.dialog)
    assertThat(contentSizedDialog.window?.attributes?.width).isEqualTo(120)
    assertThat(contentSizedDialog.window?.attributes?.height).isEqualTo(80)
  }

  @Test
  fun detachedLayoutDoesNotReopenDialog() {
    content.layout(0, 0, 120, 80)
    assertThat(host.dialog?.isShowing).isTrue()

    parent.removeView(host)
    content.layout(0, 0, 160, 100)
    assertThat(host.dialog).isNull()
  }

  @Test
  fun layoutAfterHostDestroyDoesNotReopenDialog() {
    content.layout(0, 0, 120, 80)
    assertThat(host.dialog?.isShowing).isTrue()

    reactContext.onHostDestroy()
    controller.pause().stop().destroy()
    assertThat(host.isAttachedToWindow).isFalse()
    content.layout(0, 0, 160, 100)
    assertThat(host.dialog).isNull()
  }

  @Test
  fun nativeOutsidePressRequestsCloseWithoutDismissing() {
    host.allowOutsidePressDismissal = true
    val dialog = showContentSizedDialog()
    var closeRequests = 0
    host.onRequestCloseListener = ReactModalHostView.OnRequestCloseListener { closeRequests++ }

    assertThat(dialog.sendOutsideTouch()).isTrue()
    assertThat(closeRequests).isEqualTo(1)
    assertThat(dialog.isShowing).isTrue()

    host.onDropInstance()
    assertThat(dialog.isShowing).isFalse()
    assertThat(closeRequests).isEqualTo(1)
  }

  @Test
  fun togglingOutsideDismissalUpdatesTheExistingTouchModalDialog() {
    val dialog = showContentSizedDialog()
    var closeRequests = 0
    host.onRequestCloseListener = ReactModalHostView.OnRequestCloseListener { closeRequests++ }
    val window = checkNotNull(dialog.window)

    dialog.sendOutsideTouch()
    assertThat(closeRequests).isZero()

    host.allowOutsidePressDismissal = true
    host.showOrUpdate()
    assertThat(host.dialog).isSameAs(dialog)
    assertThat(dialog.sendOutsideTouch()).isTrue()
    assertThat(closeRequests).isEqualTo(1)

    host.allowOutsidePressDismissal = false
    host.showOrUpdate()
    assertThat(host.dialog).isSameAs(dialog)
    dialog.sendOutsideTouch()
    assertThat(closeRequests).isEqualTo(1)
    assertThat(window.attributes.flags and WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL).isZero()
    assertThat(dialog.isShowing).isTrue()
  }

  private fun showContentSizedDialog(): Dialog {
    content.layout(0, 0, 120, 80)
    shadowOf(Looper.getMainLooper()).idle()
    val dialog = checkNotNull(host.dialog)
    val decor = checkNotNull(dialog.window).decorView
    decor.layout(0, 0, 120, 80)
    return dialog
  }

  private fun Dialog.sendOutsideTouch(): Boolean {
    val time = SystemClock.uptimeMillis()
    val event = MotionEvent.obtain(time, time, MotionEvent.ACTION_OUTSIDE, -40f, 40f, 0)
    try {
      return dispatchTouchEvent(event)
    } finally {
      event.recycle()
    }
  }

  @Test
  fun layoutWithDestroyedCurrentActivityDoesNotCreateDialog() {
    val destroyed = Robolectric.buildActivity(Activity::class.java).create().destroy().get()
    reactContext.onHostResume(destroyed)
    host.showOrUpdate()
    content.layout(0, 0, 120, 80)
    assertThat(host.dialog).isNull()
  }
}
