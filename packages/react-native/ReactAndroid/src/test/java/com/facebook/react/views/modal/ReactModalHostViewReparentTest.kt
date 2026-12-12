/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.modal

import android.app.Activity
import android.app.Dialog
import android.os.Looper
import android.widget.FrameLayout
import com.facebook.react.ReactRootView
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.bridge.UiThreadUtil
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
import org.mockito.kotlin.any
import org.mockito.kotlin.mock
import org.mockito.kotlin.whenever
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ReactModalHostViewReparentTest {
  private lateinit var activity: Activity
  private lateinit var reactContext: ReactApplicationContext
  private lateinit var root: ReactRootView
  private lateinit var host: ReactModalHostView
  private lateinit var dialog: Dialog

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    SoLoader.setInTestMode()
    activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    DisplayMetricsHolder.initDisplayMetrics(activity)

    val uiQueueThread = mock<MessageQueueThread>()
    whenever(uiQueueThread.runOnQueue(any())).thenAnswer {
      UiThreadUtil.runOnUiThread(it.getArgument(0))
    }
    val otherQueueThread = mock<MessageQueueThread>()
    val queues = mock<ReactQueueConfiguration>()
    whenever(queues.getUIQueueThread()).thenReturn(uiQueueThread)
    whenever(queues.getNativeModulesQueueThread()).thenReturn(otherQueueThread)
    whenever(queues.getJSQueueThread()).thenReturn(otherQueueThread)
    reactContext = createTestReactApplicationContext()
    reactContext.initializeMessageQueueThreads(queues)
    val themedContext = ThemedReactContext(reactContext, activity, null, -1)
    themedContext.initializeMessageQueueThreads(queues)
    reactContext.onHostResume(activity)

    root = ReactRootView(activity)
    activity.setContentView(root)
    host = ReactModalHostView(themedContext)
    root.addView(host)
    host.showOrUpdate()
    shadowOf(Looper.getMainLooper()).idle()
    dialog = checkNotNull(host.dialog)
  }

  @After
  fun tearDown() {
    host.onDropInstance()
  }

  @Test
  fun keepsTheDialogWhenMovedToAnotherParent() {
    val newParent = FrameLayout(activity)
    root.addView(newParent)

    root.removeView(host)
    newParent.addView(host)
    shadowOf(Looper.getMainLooper()).idle()

    assertThat(host.dialog).isSameAs(dialog)
    assertThat(dialog.isShowing).isTrue()
  }

  @Test
  fun dismissesTheDialogWhenDetachedForGood() {
    root.removeView(host)
    shadowOf(Looper.getMainLooper()).idle()
    reactContext.onHostResume(activity)

    assertThat(host.dialog).isNull()
    assertThat(dialog.isShowing).isFalse()
  }

  @Test
  fun dismissesTheDialogAtOnceWhenTheRootViewIsDetached() {
    activity.setContentView(FrameLayout(activity))

    assertThat(host.dialog).isNull()
    assertThat(dialog.isShowing).isFalse()
  }
}
