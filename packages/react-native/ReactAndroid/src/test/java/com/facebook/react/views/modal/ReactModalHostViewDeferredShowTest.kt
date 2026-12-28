/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.modal

import android.app.Activity
import android.content.DialogInterface
import android.os.Looper
import android.view.View
import android.view.Window
import android.view.WindowManager
import android.widget.FrameLayout
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.bridge.queue.MessageQueueThread
import com.facebook.react.bridge.queue.ReactQueueConfiguration
import com.facebook.react.interfaces.ExtraWindowEventListener
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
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
import org.robolectric.annotation.LooperMode

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
@LooperMode(LooperMode.Mode.PAUSED)
class ReactModalHostViewDeferredShowTest {
  private lateinit var controller: ActivityController<Activity>
  private lateinit var reactContext: ReactApplicationContext
  private val createdWindows = mutableListOf<Window>()
  private lateinit var themedContext: ThemedReactContext
  private lateinit var parent: FrameLayout
  private val hosts = mutableListOf<ReactModalHostView>()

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
    themedContext = ThemedReactContext(reactContext, activity, null, -1)
    val queueThread = mock<MessageQueueThread>()
    val queues = mock<ReactQueueConfiguration>()
    whenever(queues.getUIQueueThread()).thenReturn(queueThread)
    whenever(queues.getNativeModulesQueueThread()).thenReturn(queueThread)
    whenever(queues.getJSQueueThread()).thenReturn(queueThread)
    themedContext.initializeMessageQueueThreads(queues)
    reactContext.initializeMessageQueueThreads(queues)
    reactContext.onHostResume(activity)
    reactContext.addExtraWindowEventListener(
        object : ExtraWindowEventListener {
          override fun onExtraWindowCreate(window: Window) {
            createdWindows.add(window)
          }

          override fun onExtraWindowDestroy(window: Window) = Unit
        }
    )
  }

  @After
  fun tearDown() {
    hosts.forEach { it.onDropInstance() }
    if (!controller.get().isDestroyed) {
      controller.pause().stop().destroy()
    }
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  private fun deferShow(enabled: Boolean) {
    ReactNativeFeatureFlags.dangerouslyReset()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun deferModalDialogShowAndroid(): Boolean = enabled
        }
    )
  }

  private fun newHost(
      contentSized: Boolean = false,
      attached: Boolean = true,
  ): Pair<ReactModalHostView, View> {
    val host = ReactModalHostView(themedContext)
    host.contentSized = contentSized
    val content = View(controller.get())
    host.addView(content, 0)
    if (attached) {
      parent.addView(host, FrameLayout.LayoutParams(320, 240))
    }
    hosts.add(host)
    return host to content
  }

  private fun runPostedWork() {
    shadowOf(Looper.getMainLooper()).idle()
  }

  @Test
  fun theDialogWindowIsShownAfterTheCurrentMessage() {
    deferShow(true)
    val (host, _) = newHost()
    var showCount = 0
    host.onShowListener = DialogInterface.OnShowListener { showCount++ }

    host.showOrUpdate()
    val dialog = checkNotNull(host.dialog)
    val window = checkNotNull(dialog.window)

    assertThat(dialog.isShowing).isFalse()
    assertThat(window.attributes.flags and WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE)
        .isNotZero()
    assertThat(createdWindows).isEmpty()

    runPostedWork()

    assertThat(dialog.isShowing).isTrue()
    assertThat(window.attributes.flags and WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE).isZero()
    assertThat(createdWindows).containsExactly(window)
    assertThat(showCount).isEqualTo(1)
  }

  @Test
  fun withTheFlagOffTheDialogWindowIsShownRightAway() {
    deferShow(false)
    val (host, _) = newHost()
    var showCount = 0
    host.onShowListener = DialogInterface.OnShowListener { showCount++ }

    host.showOrUpdate()
    val dialog = checkNotNull(host.dialog)
    val window = checkNotNull(dialog.window)

    assertThat(dialog.isShowing).isTrue()
    assertThat(window.attributes.flags and WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE).isZero()
    assertThat(createdWindows).containsExactly(window)
    runPostedWork()
    assertThat(showCount).isEqualTo(1)
  }

  @Test
  fun withTheFlagOffAContentSizedDialogIsShownRightAway() {
    deferShow(false)
    val (host, content) = newHost(contentSized = true)
    host.layout(0, 0, 320, 240)

    content.layout(0, 0, 120, 80)

    val dialog = checkNotNull(host.dialog)
    assertThat(dialog.isShowing).isTrue()
    assertThat(checkNotNull(dialog.window).attributes.width).isEqualTo(120)
  }

  @Test
  fun updatesBeforeThePostedShowRunsShowTheWindowOnce() {
    deferShow(true)
    val (host, _) = newHost()
    var showCount = 0
    host.onShowListener = DialogInterface.OnShowListener { showCount++ }

    host.showOrUpdate()
    host.transparent = true
    host.showOrUpdate()
    host.onHostResume()

    assertThat(showCount).isZero()
    runPostedWork()
    assertThat(host.dialog?.isShowing).isTrue()
    assertThat(showCount).isEqualTo(1)
  }

  @Test
  fun aModalDroppedBeforeThePostedShowRunsNeverShowsItsWindow() {
    deferShow(true)
    val (host, _) = newHost()
    host.showOrUpdate()
    val dialog = checkNotNull(host.dialog)

    host.onDropInstance()
    runPostedWork()

    assertThat(host.dialog).isNull()
    assertThat(dialog.isShowing).isFalse()
  }

  @Test
  fun aDialogRecreatedBeforeThePostedShowRunsShowsOnlyTheNewWindow() {
    deferShow(true)
    val (host, _) = newHost()
    host.showOrUpdate()
    val firstDialog = checkNotNull(host.dialog)

    host.animationType = "fade"
    host.showOrUpdate()
    val secondDialog = checkNotNull(host.dialog)
    runPostedWork()

    assertThat(secondDialog).isNotSameAs(firstDialog)
    assertThat(firstDialog.isShowing).isFalse()
    assertThat(secondDialog.isShowing).isTrue()
    assertThat(createdWindows).containsExactly(secondDialog.window)
  }

  @Test
  fun anActivityFinishingBeforeThePostedShowRunsLeavesTheWindowHidden() {
    deferShow(true)
    val (host, _) = newHost()
    host.showOrUpdate()
    val dialog = checkNotNull(host.dialog)

    controller.get().finish()
    runPostedWork()

    assertThat(dialog.isShowing).isFalse()
  }

  @Test
  fun anActivityDestroyedBeforeThePostedShowRunsLeavesTheWindowHidden() {
    deferShow(true)
    val (host, _) = newHost()
    host.showOrUpdate()
    val dialog = checkNotNull(host.dialog)

    controller.pause().stop().destroy()
    runPostedWork()

    assertThat(dialog.isShowing).isFalse()
    assertThat(createdWindows).isEmpty()
  }

  @Test
  fun anActivityDestroyedBeforeThePostedShowOfAnUnattachedModalRunsLeavesTheWindowHidden() {
    deferShow(true)
    val (host, _) = newHost(attached = false)
    host.showOrUpdate()
    val dialog = checkNotNull(host.dialog)

    controller.pause().stop().destroy()
    runPostedWork()

    assertThat(dialog.isShowing).isFalse()
    assertThat(createdWindows).isEmpty()
  }

  @Test
  fun aContentSizeChangeBeforeThePostedShowRunsResizesTheWindow() {
    deferShow(true)
    val (host, content) = newHost(contentSized = true)
    host.layout(0, 0, 320, 240)
    content.layout(0, 0, 120, 80)
    val dialog = checkNotNull(host.dialog)
    assertThat(dialog.isShowing).isFalse()

    content.layout(0, 0, 160, 90)
    runPostedWork()

    val attributes = checkNotNull(dialog.window).attributes
    assertThat(dialog.isShowing).isTrue()
    assertThat(attributes.width).isEqualTo(160)
    assertThat(attributes.height).isEqualTo(90)
  }
}
