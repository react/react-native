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
import android.os.Looper
import android.os.SystemClock
import android.view.MotionEvent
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
    parent.addView(host, FrameLayout.LayoutParams(120, 0))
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
  fun waitsForPositiveBoundsBeforeShowing() {
    var showCount = 0
    host.onShowListener = DialogInterface.OnShowListener { showCount++ }
    host.showOrUpdate()
    host.layout(0, 0, 120, 0)
    shadowOf(Looper.getMainLooper()).idle()
    assertThat(host.dialog).isNull()
    assertThat(showCount).isZero()

    host.layoutParams = FrameLayout.LayoutParams(120, 80)
    host.layout(0, 0, 120, 80)
    shadowOf(Looper.getMainLooper()).idle()
    assertThat(host.dialog?.isShowing).isTrue()
    val dialog = checkNotNull(host.dialog)
    assertThat(dialog.window?.attributes?.width).isEqualTo(120)
    assertThat(dialog.window?.attributes?.height).isEqualTo(80)
    assertThat(showCount).isEqualTo(1)

    host.layoutParams = FrameLayout.LayoutParams(160, 100)
    host.layout(0, 0, 160, 100)
    shadowOf(Looper.getMainLooper()).idle()
    assertThat(host.dialog).isSameAs(dialog)
    assertThat(dialog.window?.attributes?.width).isEqualTo(160)
    assertThat(dialog.window?.attributes?.height).isEqualTo(100)
    assertThat(showCount).isEqualTo(1)
  }

  @Test
  fun switchingToContentSizedUsesNewBoundsBeforeFirstFrame() {
    host.contentSized = false
    host.layout(0, 0, 320, 240)
    host.showOrUpdate()
    val fullScreenDialog = checkNotNull(host.dialog)
    assertThat(fullScreenDialog.isShowing).isTrue()

    // Fabric applies props before layout in the same mount transaction.
    host.contentSized = true
    host.showOrUpdate()
    val contentSizedDialog = checkNotNull(host.dialog)
    assertThat(contentSizedDialog).isNotSameAs(fullScreenDialog)
    assertThat(contentSizedDialog.window?.attributes?.width).isEqualTo(320)
    assertThat(contentSizedDialog.window?.attributes?.height).isEqualTo(240)

    host.layout(0, 0, 120, 80)
    assertThat(host.dialog).isSameAs(contentSizedDialog)
    assertThat(contentSizedDialog.window?.attributes?.width).isEqualTo(120)
    assertThat(contentSizedDialog.window?.attributes?.height).isEqualTo(80)
  }

  @Test
  fun detachedLayoutDoesNotReopenDialog() {
    host.showOrUpdate()
    host.layout(0, 0, 120, 80)
    assertThat(host.dialog?.isShowing).isTrue()

    parent.removeView(host)
    host.layout(0, 0, 160, 100)
    assertThat(host.dialog).isNull()
  }

  @Test
  fun layoutAfterHostDestroyDoesNotReopenDialog() {
    host.showOrUpdate()
    host.layout(0, 0, 120, 80)
    assertThat(host.dialog?.isShowing).isTrue()

    host.onHostDestroy()
    assertThat(host.isAttachedToWindow).isTrue()
    host.layout(0, 0, 160, 100)
    assertThat(host.dialog).isNull()
  }

  @Test
  fun completedOutsideTapRequestsCloseWithoutDismissing() {
    val dialog = showContentSizedDialog()
    var closeRequests = 0
    host.onRequestCloseListener = ReactModalHostView.OnRequestCloseListener { closeRequests++ }
    host.dismissOnClickOutside = true
    val down = SystemClock.uptimeMillis()

    assertThat(dialog.sendTouch(down, MotionEvent.ACTION_DOWN)).isTrue()
    assertThat(closeRequests).isZero()
    assertThat(dialog.sendTouch(down, MotionEvent.ACTION_UP)).isTrue()

    assertThat(closeRequests).isEqualTo(1)
    assertThat(dialog.isShowing).isTrue()
  }

  @Test
  fun outsideNotificationsAndCanceledOrDraggedGesturesDoNotRequestClose() {
    val dialog = showContentSizedDialog()
    var closeRequests = 0
    host.onRequestCloseListener = ReactModalHostView.OnRequestCloseListener { closeRequests++ }
    host.dismissOnClickOutside = true

    val canceledDown = SystemClock.uptimeMillis()
    dialog.sendTouch(canceledDown, MotionEvent.ACTION_DOWN)
    dialog.sendTouch(canceledDown, MotionEvent.ACTION_CANCEL)
    dialog.sendTouch(canceledDown, MotionEvent.ACTION_OUTSIDE)

    val dragDown = canceledDown + 100
    dialog.sendTouch(dragDown, MotionEvent.ACTION_DOWN)
    dialog.sendTouch(dragDown, MotionEvent.ACTION_MOVE, x = 10f)
    dialog.sendTouch(dragDown, MotionEvent.ACTION_UP)

    assertThat(closeRequests).isZero()
    assertThat(dialog.isShowing).isTrue()
  }

  @Test
  fun disablingOutsideDismissalKeepsDialogTouchModal() {
    val dialog = showContentSizedDialog()
    var closeRequests = 0
    host.onRequestCloseListener = ReactModalHostView.OnRequestCloseListener { closeRequests++ }
    val down = SystemClock.uptimeMillis()

    assertThat(dialog.sendTouch(down, MotionEvent.ACTION_DOWN)).isTrue()
    assertThat(dialog.sendTouch(down, MotionEvent.ACTION_UP)).isTrue()
    val flags = checkNotNull(dialog.window).attributes.flags
    assertThat(flags and WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL).isZero()
    assertThat(closeRequests).isZero()
    assertThat(dialog.isShowing).isTrue()
  }

  private fun showContentSizedDialog(): Dialog {
    host.layoutParams = FrameLayout.LayoutParams(120, 80)
    host.layout(0, 0, 120, 80)
    shadowOf(Looper.getMainLooper()).idle()
    val dialog = checkNotNull(host.dialog)
    val decor = checkNotNull(dialog.window).decorView
    decor.layout(0, 0, 120, 80)
    return dialog
  }

  private fun Dialog.sendTouch(down: Long, action: Int, x: Float = -40f): Boolean {
    val event = MotionEvent.obtain(down, down + 10, action, x, 40f, 0)
    try {
      return dispatchTouchEvent(event)
    } finally {
      event.recycle()
    }
  }

  @Test
  fun layoutWithDestroyedCurrentActivityDoesNotCreateDialog() {
    // Keep the original, live host view attached while React points at a destroyed Activity.
    val destroyed = Robolectric.buildActivity(Activity::class.java).create().destroy().get()
    reactContext.onHostResume(destroyed)
    host.showOrUpdate()
    host.layout(0, 0, 120, 80)
    assertThat(host.dialog).isNull()
  }
}
