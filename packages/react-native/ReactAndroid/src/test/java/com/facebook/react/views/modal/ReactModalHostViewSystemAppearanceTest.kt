/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")

package com.facebook.react.views.modal

import android.app.Activity
import android.app.Dialog
import android.os.Build
import android.os.Looper
import android.view.View
import android.view.Window
import android.widget.FrameLayout
import androidx.core.view.WindowInsetsControllerCompat
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.bridge.queue.MessageQueueThread
import com.facebook.react.bridge.queue.ReactQueueConfiguration
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.modules.statusbar.StatusBarModule
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.views.view.setStatusBarStyle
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
@Config(sdk = [30, 33], shadows = [ShadowSoLoader::class])
class ReactModalHostViewSystemAppearanceTest {
  private lateinit var controller: ActivityController<Activity>
  private lateinit var reactContext: ReactApplicationContext
  private lateinit var statusBarModule: StatusBarModule
  private lateinit var hostDialog: Dialog
  private lateinit var host: ReactModalHostView

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    SoLoader.setInTestMode()
    controller = Robolectric.buildActivity(Activity::class.java).setup()
    val activity = controller.get()
    DisplayMetricsHolder.initDisplayMetrics(activity)
    reactContext = createTestReactApplicationContext()
    reactContext.onHostResume(activity)
    // Copies the status bar style of the Activity to every Modal window.
    statusBarModule = StatusBarModule(reactContext)
    val themedContext = ThemedReactContext(reactContext, activity, null, -1)
    val queueThread = mock<MessageQueueThread>()
    val queues = mock<ReactQueueConfiguration>()
    whenever(queues.getUIQueueThread()).thenReturn(queueThread)
    whenever(queues.getNativeModulesQueueThread()).thenReturn(queueThread)
    whenever(queues.getJSQueueThread()).thenReturn(queueThread)
    reactContext.initializeMessageQueueThreads(queues)
    themedContext.initializeMessageQueueThreads(queues)
    host = ReactModalHostView(themedContext)

    activity.window.setStatusBarStyle("light-content")
    showHostDialog(Dialog(activity))
    checkNotNull(hostDialog.window).setStatusBarStyle("dark-content")
  }

  @After
  fun tearDown() {
    host.onDropInstance()
    hostDialog.dismiss()
    statusBarModule.invalidate()
    controller.pause().stop().destroy()
  }

  @Test
  fun followsTheHostWindowWhenShownBeforeAttach() {
    host.showOrUpdate()
    assertThat(hasDarkStatusBarIcons(host.dialog?.window)).isFalse()

    hostDialog.setContentView(FrameLayout(controller.get()).apply { addView(host) })
    assertThat(host.isAttachedToWindow).isTrue()

    assertThat(hasDarkStatusBarIcons(host.dialog?.window)).isTrue()
  }

  @Test
  fun followsTheHostWindowWhenShownAfterAttach() {
    hostDialog.setContentView(FrameLayout(controller.get()).apply { addView(host) })
    host.showOrUpdate()

    assertThat(hasDarkStatusBarIcons(host.dialog?.window)).isTrue()
  }

  @Test
  fun followsTheActivityWindowWhenHostedInTheActivity() {
    host.showOrUpdate()
    controller.get().setContentView(FrameLayout(controller.get()).apply { addView(host) })

    assertThat(hasDarkStatusBarIcons(host.dialog?.window)).isFalse()
  }

  @Test
  fun followsTheStyleFromTheThemeOfTheHostWindow() {
    hostDialog.dismiss()
    showHostDialog(Dialog(controller.get(), android.R.style.Theme_Material_Light_LightStatusBar))
    hostDialog.setContentView(FrameLayout(controller.get()).apply { addView(host) })
    host.showOrUpdate()

    assertThat(hasDarkStatusBarIcons(host.dialog?.window)).isTrue()
  }

  private fun showHostDialog(dialog: Dialog) {
    hostDialog = dialog
    dialog.show()
    // The window is attached by a posted message.
    shadowOf(Looper.getMainLooper()).idle()
  }

  private fun hasDarkStatusBarIcons(window: Window?): Boolean {
    val decorView = checkNotNull(window).decorView
    return if (Build.VERSION.SDK_INT > Build.VERSION_CODES.R) {
      WindowInsetsControllerCompat(window, decorView).isAppearanceLightStatusBars
    } else {
      (decorView.systemUiVisibility and View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR) != 0
    }
  }
}
