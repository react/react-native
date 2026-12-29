/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.view

import android.app.Activity
import android.content.Context
import android.graphics.Color
import android.graphics.drawable.ColorDrawable
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.BackgroundStyleApplicator
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.LengthPercentage
import com.facebook.react.uimanager.LengthPercentageType
import com.facebook.react.uimanager.style.BorderRadiusProp
import com.facebook.react.uimanager.style.BoxShadow
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)
class ReactViewGroupClipToOutlineTest {

  private lateinit var context: Context

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    context = Robolectric.buildActivity(Activity::class.java).create().get()
  }

  @After
  fun tearDown() {
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun `clipToOutline - follows a rounded overflow clip until something draws outside`() {
    enableOverflowClipSync()
    val rvg = roundedViewGroup()
    assertThat(rvg.clipToOutline).isFalse()

    rvg.overflow = "hidden"
    assertThat(rvg.clipToOutline).isTrue()

    BackgroundStyleApplicator.setBoxShadow(rvg, listOf(BoxShadow(offsetX = 0f, offsetY = 4f)))
    assertThat(rvg.clipToOutline).isFalse()

    BackgroundStyleApplicator.setBoxShadow(rvg, emptyList())
    assertThat(rvg.clipToOutline).isTrue()

    BackgroundStyleApplicator.setFeedbackOverlay(rvg, ColorDrawable(Color.RED))
    assertThat(rvg.clipToOutline).isFalse()

    BackgroundStyleApplicator.setFeedbackOverlay(rvg, null)
    assertThat(rvg.clipToOutline).isTrue()

    rvg.overflow = "visible"
    assertThat(rvg.clipToOutline).isFalse()
  }

  @Test
  fun `clipToOutline - needs rounded corners`() {
    enableOverflowClipSync()
    val rvg = ReactViewGroup(context)
    BackgroundStyleApplicator.setBackgroundColor(rvg, Color.RED)
    rvg.overflow = "hidden"
    assertThat(rvg.clipToOutline).isFalse()

    BackgroundStyleApplicator.setBorderRadius(
        rvg,
        BorderRadiusProp.BORDER_RADIUS,
        LengthPercentage(8f, LengthPercentageType.POINT),
    )
    assertThat(rvg.clipToOutline).isTrue()

    BackgroundStyleApplicator.setBorderRadius(rvg, BorderRadiusProp.BORDER_RADIUS, null)
    assertThat(rvg.clipToOutline).isFalse()
  }

  @Test
  fun `clipToOutline - is not set without syncAndroidClipBoundsWithOverflow`() {
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(context)
    val rvg = roundedViewGroup()
    rvg.overflow = "hidden"
    assertThat(rvg.clipToOutline).isFalse()
  }

  @Test
  fun `clipToOutline - leaves an outline clip it did not set alone`() {
    enableOverflowClipSync()
    val rvg = roundedViewGroup()
    rvg.clipToOutline = true

    rvg.overflow = "hidden"
    BackgroundStyleApplicator.setBoxShadow(rvg, listOf(BoxShadow(offsetX = 0f, offsetY = 4f)))
    assertThat(rvg.clipToOutline).isTrue()

    rvg.overflow = "visible"
    assertThat(rvg.clipToOutline).isTrue()
  }

  private fun enableOverflowClipSync() {
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun syncAndroidClipBoundsWithOverflow(): Boolean = true
        },
    )
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(context)
  }

  private fun roundedViewGroup(): ReactViewGroup =
      ReactViewGroup(context).apply {
        BackgroundStyleApplicator.setBorderRadius(
            this,
            BorderRadiusProp.BORDER_RADIUS,
            LengthPercentage(8f, LengthPercentageType.POINT),
        )
      }
}
