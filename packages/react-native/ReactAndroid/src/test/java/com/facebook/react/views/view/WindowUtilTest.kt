/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.view

import android.app.Activity
import android.graphics.Color
import android.os.Build
import android.view.WindowManager
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.any
import org.mockito.kotlin.never
import org.mockito.kotlin.spy
import org.mockito.kotlin.verify
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Suppress("DEPRECATION")
class WindowUtilTest {

  @Before
  fun setUp() {
    isEdgeToEdgeFeatureFlagOn = false
  }

  @After
  fun tearDown() {
    isEdgeToEdgeFeatureFlagOn = false
  }

  @Test
  @Config(sdk = [Build.VERSION_CODES.VANILLA_ICE_CREAM])
  fun enableEdgeToEdge_skipsDeprecatedBarColorApis_whenEdgeToEdgeIsEnforced() {
    val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    withTargetSdk(activity, Build.VERSION_CODES.VANILLA_ICE_CREAM) {
      val window = spy(checkNotNull(activity.window))

      window.enableEdgeToEdge()

      verify(window, never()).setStatusBarColor(any())
      verify(window, never()).setNavigationBarColor(any())
      verify(window, never()).setStatusBarContrastEnforced(any())
    }
  }

  @Test
  @Config(sdk = [Build.VERSION_CODES.VANILLA_ICE_CREAM])
  fun enableEdgeToEdge_setsTransparentBarColors_whenTargetSdkIsBelow35() {
    val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    withTargetSdk(activity, Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
      val window = spy(checkNotNull(activity.window))

      window.enableEdgeToEdge()

      verify(window).setStatusBarColor(Color.TRANSPARENT)
      verify(window).setNavigationBarColor(Color.TRANSPARENT)
      verify(window).setStatusBarContrastEnforced(false)
    }
  }

  @Test
  @Config(sdk = [Build.VERSION_CODES.UPSIDE_DOWN_CAKE])
  fun enableEdgeToEdge_setsTransparentBarColors_belowApi35() {
    val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    val window = spy(checkNotNull(activity.window))

    window.enableEdgeToEdge()

    verify(window).setStatusBarColor(Color.TRANSPARENT)
    verify(window).setNavigationBarColor(Color.TRANSPARENT)
    verify(window).setStatusBarContrastEnforced(false)
  }

  @Test
  @Config(sdk = [Build.VERSION_CODES.VANILLA_ICE_CREAM])
  fun statusBarHideAndShow_useAlwaysCutoutMode_whenEdgeToEdgeIsEnforced() {
    val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    withTargetSdk(activity, Build.VERSION_CODES.VANILLA_ICE_CREAM) {
      val window = checkNotNull(activity.window)
      assertThat(window.decorView.isAttachedToWindow).isTrue()

      window.setStatusBarVisibility(true)

      assertThat(window.attributes.layoutInDisplayCutoutMode)
          .isEqualTo(WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS)

      window.setStatusBarVisibility(false)

      assertThat(window.attributes.layoutInDisplayCutoutMode)
          .isEqualTo(WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS)
    }
  }

  @Test
  @Config(sdk = [Build.VERSION_CODES.VANILLA_ICE_CREAM])
  fun statusBarHideAndShow_keepLegacyCutoutModes_whenTargetSdkIsBelow35() {
    val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    withTargetSdk(activity, Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
      val window = checkNotNull(activity.window)
      assertThat(window.decorView.isAttachedToWindow).isTrue()

      window.setStatusBarVisibility(true)

      assertThat(window.attributes.layoutInDisplayCutoutMode)
          .isEqualTo(WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES)

      window.setStatusBarVisibility(false)

      assertThat(window.attributes.layoutInDisplayCutoutMode)
          .isEqualTo(WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_DEFAULT)
    }
  }

  @Test
  @Config(sdk = [Build.VERSION_CODES.UPSIDE_DOWN_CAKE])
  fun statusBarHideAndShow_keepLegacyCutoutModes_belowApi35() {
    val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    val window = checkNotNull(activity.window)
    assertThat(window.decorView.isAttachedToWindow).isTrue()

    window.setStatusBarVisibility(true)

    assertThat(window.attributes.layoutInDisplayCutoutMode)
        .isEqualTo(WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES)

    window.setStatusBarVisibility(false)

    assertThat(window.attributes.layoutInDisplayCutoutMode)
        .isEqualTo(WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_DEFAULT)
  }

  private fun withTargetSdk(activity: Activity, targetSdk: Int, block: () -> Unit) {
    val originalTargetSdk = activity.applicationInfo.targetSdkVersion
    activity.applicationInfo.targetSdkVersion = targetSdk
    try {
      block()
    } finally {
      activity.applicationInfo.targetSdkVersion = originalTargetSdk
    }
  }
}
