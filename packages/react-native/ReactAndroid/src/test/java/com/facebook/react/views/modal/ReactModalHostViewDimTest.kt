/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.modal

import android.app.Activity
import android.view.WindowManager.LayoutParams.FLAG_DIM_BEHIND
import android.widget.FrameLayout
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
import org.robolectric.android.controller.ActivityController
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ReactModalHostViewDimTest {
  private lateinit var controller: ActivityController<Activity>
  private lateinit var host: ReactModalHostView

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    SoLoader.setInTestMode()
    controller = Robolectric.buildActivity(Activity::class.java)
    controller.get().setTheme(android.R.style.Theme_Material)
    val activity = controller.setup().get()
    DisplayMetricsHolder.initDisplayMetrics(activity)
    val reactContext = createTestReactApplicationContext()
    val themedContext = ThemedReactContext(reactContext, activity, null, -1)
    val queueThread = mock<MessageQueueThread>()
    val queues = mock<ReactQueueConfiguration>()
    whenever(queues.getUIQueueThread()).thenReturn(queueThread)
    whenever(queues.getNativeModulesQueueThread()).thenReturn(queueThread)
    whenever(queues.getJSQueueThread()).thenReturn(queueThread)
    themedContext.initializeMessageQueueThreads(queues)
    host = ReactModalHostView(themedContext)
    val parent = FrameLayout(activity)
    activity.setContentView(parent)
    parent.addView(host)
    reactContext.onHostResume(activity)
    host.showOrUpdate()
  }

  @After
  fun tearDown() {
    host.onDropInstance()
    controller.pause().stop().destroy()
  }

  @Test
  fun usesTheAndroidThemeDimAmount() {
    val window = checkNotNull(host.dialog?.window)
    assertThat(window.attributes.dimAmount).isEqualTo(0.6f)
    assertThat(window.attributes.flags and FLAG_DIM_BEHIND).isEqualTo(FLAG_DIM_BEHIND)
  }

  @Test
  fun defaultsToHalfDimWhenTheThemeDoesNotResolveAnAmount() {
    val dialog = checkNotNull(host.dialog)
    dialog.context.theme.setTo(dialog.context.resources.newTheme())
    host.showOrUpdate()
    val window = checkNotNull(dialog.window)
    assertThat(window.attributes.dimAmount).isEqualTo(0.5f)
    assertThat(window.attributes.flags and FLAG_DIM_BEHIND).isEqualTo(FLAG_DIM_BEHIND)
  }

  @Test
  fun transparentDisablesDimmingAndCanBeToggledBack() {
    val dialog = checkNotNull(host.dialog)
    val window = checkNotNull(dialog.window)
    host.transparent = true
    host.showOrUpdate()
    assertThat(host.dialog).isSameAs(dialog)
    assertThat(window.attributes.flags and FLAG_DIM_BEHIND).isZero()

    host.transparent = false
    host.showOrUpdate()
    assertThat(host.dialog).isSameAs(dialog)
    assertThat(window.attributes.flags and FLAG_DIM_BEHIND).isEqualTo(FLAG_DIM_BEHIND)
    assertThat(window.attributes.dimAmount).isEqualTo(0.6f)
  }
}
