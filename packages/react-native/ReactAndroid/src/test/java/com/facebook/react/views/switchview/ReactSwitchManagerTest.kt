/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.switchview

import android.content.Context
import android.content.res.ColorStateList
import android.content.res.Configuration
import android.content.res.Resources
import android.graphics.Color
import android.graphics.drawable.ColorDrawable
import android.graphics.drawable.RippleDrawable
import android.util.DisplayMetrics
import android.view.ContextThemeWrapper
import android.view.View
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.BackgroundStyleApplicator
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.PixelUtil
import com.facebook.react.uimanager.drawable.CompositeBackgroundDrawable
import com.facebook.react.uimanager.style.BoxShadow
import com.facebook.yoga.YogaMeasureMode
import com.facebook.yoga.YogaMeasureOutput
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment

/** Tests for how [ReactSwitchManager] applies a background color alongside other view styles. */
@RunWith(RobolectricTestRunner::class)
class ReactSwitchManagerTest {

  private lateinit var manager: ReactSwitchManager
  private lateinit var view: ReactSwitch

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics().apply { density = 2f })
    manager = ReactSwitchManager()
    view =
        ReactSwitch(
            ContextThemeWrapper(
                RuntimeEnvironment.getApplication(),
                androidx.appcompat.R.style.Theme_AppCompat,
            )
        )
  }

  @After
  fun tearDown() {
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun backgroundColorKeepsOutlinePropsSetBeforeIt() {
    manager.setOutlineColor(view, Color.BLUE)
    manager.setOutlineOffset(view, 8f)
    manager.setBackgroundColor(view, Color.WHITE)
    manager.setOutlineWidth(view, 3f)

    assertThat(BackgroundStyleApplicator.getOutlineColor(view)).isEqualTo(Color.BLUE)
    assertThat(BackgroundStyleApplicator.getOutlineOffset(view)).isEqualTo(16f)
    assertThat(rippleColor()).isEqualTo(Color.WHITE)
  }

  @Test
  fun backgroundColorUpdateKeepsOutline() {
    manager.setBackgroundColor(view, Color.WHITE)
    manager.setOutlineColor(view, Color.BLUE)
    manager.setOutlineWidth(view, 3f)
    manager.setBackgroundColor(view, Color.YELLOW)

    assertThat(BackgroundStyleApplicator.getOutlineColor(view)).isEqualTo(Color.BLUE)
    assertThat(rippleColor()).isEqualTo(Color.YELLOW)
  }

  @Test
  fun accessibilityLabelKeepsTheStateDescriptionOfTheSwitch() {
    manager.setValue(view, true)
    val stateDescription = view.stateDescription
    assertThat(stateDescription).isNotNull()

    manager.setAccessibilityLabel(view, "Wi-Fi")

    assertThat(view.stateDescription).isEqualTo(stateDescription)
  }

  @Test
  fun backgroundColorKeepsBoxShadow() {
    BackgroundStyleApplicator.setBoxShadow(
        view,
        listOf(BoxShadow(offsetX = 0f, offsetY = 0f, color = Color.RED, spreadDistance = 6f)),
    )
    manager.setBackgroundColor(view, Color.WHITE)

    val composite = view.background as CompositeBackgroundDrawable
    assertThat(composite.outerShadows).hasSize(1)
    assertThat(rippleColor()).isEqualTo(Color.WHITE)
  }

  @Test
  fun thumbColorTintsRippleWrappedByOtherStyles() {
    manager.setBackgroundColor(view, Color.WHITE)
    manager.setOutlineWidth(view, 3f)
    manager.setThumbColor(view, Color.GREEN)

    val pressed = intArrayOf(android.R.attr.state_pressed)
    assertThat(rippleEffectColor().getColorForState(pressed, 0)).isEqualTo(Color.GREEN)
  }

  @Test
  fun backgroundColorKeepsThumbColorSetBeforeIt() {
    manager.setThumbColor(view, Color.GREEN)
    manager.setBackgroundColor(view, Color.WHITE)

    val pressed = intArrayOf(android.R.attr.state_pressed)
    assertThat(rippleEffectColor().getColorForState(pressed, 0)).isEqualTo(Color.GREEN)
    assertThat(rippleColor()).isEqualTo(Color.WHITE)
  }

  @Test
  fun backgroundColorDoesNotUseClearedThumbColor() {
    manager.setThumbColor(view, Color.GREEN)
    manager.setThumbColor(view, null)
    manager.setBackgroundColor(view, Color.WHITE)

    val pressed = intArrayOf(android.R.attr.state_pressed)
    assertThat(rippleEffectColor().getColorForState(pressed, 0)).isEqualTo(Color.WHITE)
  }

  @Test
  fun measureMatchesAFreshlyMeasuredSwitch() {
    val context = themedContext()
    val fresh = ReactSwitch(context).apply { showText = false }
    val spec = View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED)
    fresh.measure(spec, spec)

    val size = measure(context)

    assertThat(YogaMeasureOutput.getWidth(size))
        .isEqualTo(PixelUtil.toDIPFromPixel(fresh.measuredWidth.toFloat()))
    assertThat(YogaMeasureOutput.getHeight(size))
        .isEqualTo(PixelUtil.toDIPFromPixel(fresh.measuredHeight.toFloat()))
  }

  @Test
  fun measureBuildsOneSwitchPerConfiguration() {
    val context = CountingContext(RuntimeEnvironment.getApplication())

    measure(context)
    val themeCalls = context.themeCalls
    assertThat(themeCalls).isGreaterThan(0)
    measure(context, width = 10f, widthMode = YogaMeasureMode.EXACTLY)
    measure(context)
    assertThat(context.themeCalls).isEqualTo(themeCalls)

    // Same context, new configuration, as after a font scale or density change.
    context.resources.configuration.densityDpi *= 2
    measure(context)
    assertThat(context.themeCalls).isGreaterThan(themeCalls)
  }

  @Test
  fun measureBuildsOneSwitchPerContext() {
    val first = CountingContext(RuntimeEnvironment.getApplication())
    val second = CountingContext(RuntimeEnvironment.getApplication())

    measure(first)
    val firstThemeCalls = first.themeCalls
    measure(second)
    assertThat(second.themeCalls).isGreaterThan(0)

    // Measuring the second context keeps the first context's size.
    measure(first)
    assertThat(first.themeCalls).isEqualTo(firstThemeCalls)
  }

  @Test
  fun measureReturnsTheSameSizeWhateverTheConstraints() {
    val context = themedContext()

    val first = measure(context, width = 10f, widthMode = YogaMeasureMode.EXACTLY)
    val second = measure(context, width = 500f, widthMode = YogaMeasureMode.AT_MOST)

    assertThat(second).isEqualTo(first)
  }

  @Test
  fun measureMeasuresAgainWhenTheConfigurationChanges() {
    val context = themedContext()
    val denser = denserContext(context)

    val size = measure(context)
    val denserSize = measure(denser)

    assertThat(YogaMeasureOutput.getWidth(denserSize))
        .isGreaterThan(YogaMeasureOutput.getWidth(size))
  }

  private fun denserContext(context: Context): Context =
      ContextThemeWrapper(
          context.createConfigurationContext(
              Configuration(context.resources.configuration).apply { densityDpi *= 2 }
          ),
          androidx.appcompat.R.style.Theme_AppCompat,
      )

  /** Counts theme lookups, which building a switch makes and a cached measure does not. */
  private class CountingContext(base: Context) :
      ContextThemeWrapper(
          base.createConfigurationContext(Configuration(base.resources.configuration)),
          androidx.appcompat.R.style.Theme_AppCompat,
      ) {
    var themeCalls = 0

    override fun getTheme(): Resources.Theme {
      themeCalls++
      return super.getTheme()
    }
  }

  private fun themedContext(): Context =
      ContextThemeWrapper(
          RuntimeEnvironment.getApplication(),
          androidx.appcompat.R.style.Theme_AppCompat,
      )

  private fun measure(
      context: Context,
      width: Float = 0f,
      widthMode: YogaMeasureMode = YogaMeasureMode.UNDEFINED,
  ): Long =
      manager.measure(
          context,
          null,
          null,
          null,
          width,
          widthMode,
          0f,
          YogaMeasureMode.UNDEFINED,
          null,
      )

  private fun ripple(): RippleDrawable {
    val background = view.background
    val drawable =
        if (background is CompositeBackgroundDrawable) background.originalBackground else background
    return drawable as RippleDrawable
  }

  private fun rippleColor(): Int = (ripple().getDrawable(0) as ColorDrawable).color

  // RippleDrawable has no public getter for the color passed to setColor().
  private fun rippleEffectColor(): ColorStateList {
    val state =
        RippleDrawable::class
            .java
            .getDeclaredField("mState")
            .apply { isAccessible = true }
            .get(ripple())
    return state.javaClass.getDeclaredField("mColor").apply { isAccessible = true }.get(state)
        as ColorStateList
  }
}
