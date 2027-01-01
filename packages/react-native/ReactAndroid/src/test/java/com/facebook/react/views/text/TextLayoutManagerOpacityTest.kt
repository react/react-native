/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.graphics.Color
import android.text.Spannable
import android.text.TextPaint
import android.text.style.CharacterStyle
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.mapbuffer.WritableMapBuffer
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.testutils.shadows.ShadowNativeLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.ParameterizedRobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

@OptIn(UnstableReactNativeAPI::class)
@RunWith(ParameterizedRobolectricTestRunner::class)
@Config(sdk = [34], shadows = [ShadowNativeLoader::class])
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class TextLayoutManagerOpacityTest(private val prepared: Boolean) {
  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enablePreparedTextLayout(): Boolean = prepared
        },
    )
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(RuntimeEnvironment.getApplication())
  }

  @After
  fun tearDown() {
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun `opacity applies to the color of the text`() {
    val paint = draw(attributes(opacity = 0.5, color = Color.RED))

    assertThat(paint.color).isEqualTo(Color.argb(128, 255, 0, 0))
  }

  @Test
  fun `opacity applies to the background color of the text`() {
    val paint = draw(attributes(opacity = 0.5, backgroundColor = Color.BLUE))

    assertThat(paint.bgColor).isEqualTo(Color.argb(128, 0, 0, 255))
  }

  @Test
  fun `opacity applies to the inherited color`() {
    val paint = draw(attributes(opacity = 0.5))

    assertThat(paint.color).isEqualTo(Color.argb(128, 0, 0, 0))
  }

  @Test
  fun `opacity multiplies the alpha of the color`() {
    val paint = draw(attributes(opacity = 0.5, color = Color.argb(200, 255, 0, 0)))

    assertThat(paint.color).isEqualTo(Color.argb(100, 255, 0, 0))
  }

  @Test
  fun `color keeps its own alpha without opacity`() {
    val color = Color.argb(200, 255, 0, 0)

    assertThat(draw(attributes(color = color)).color).isEqualTo(color)
  }

  private fun attributes(
      opacity: Double? = null,
      color: Int? = null,
      backgroundColor: Int? = null,
  ): WritableMapBuffer =
      WritableMapBuffer().apply {
        color?.let { put(TextAttributeProps.TA_KEY_FOREGROUND_COLOR, it) }
        backgroundColor?.let { put(TextAttributeProps.TA_KEY_BACKGROUND_COLOR, it) }
        opacity?.let { put(TextAttributeProps.TA_KEY_OPACITY, it) }
        put(TextAttributeProps.TA_KEY_FONT_SIZE, 16.0)
      }

  // Applies the spans to a black paint in the order in which Android applies them when it draws.
  private fun draw(attributes: WritableMapBuffer): TextPaint {
    val text = build(attributes)
    val paint = TextPaint().apply { color = Color.BLACK }
    text.getSpans(0, text.length, CharacterStyle::class.java).forEach { it.updateDrawState(paint) }
    return paint
  }

  private fun build(attributes: WritableMapBuffer): Spannable {
    val fragment =
        WritableMapBuffer()
            .put(TextLayoutManager.FR_KEY_STRING, "Hello")
            .put(TextLayoutManager.FR_KEY_REACT_TAG, 1)
            .put(TextLayoutManager.FR_KEY_TEXT_ATTRIBUTES, attributes)
    val attributedString =
        WritableMapBuffer()
            .put(TextLayoutManager.AS_KEY_FRAGMENTS, WritableMapBuffer().put(0, fragment))
    return TextLayoutManager.getOrCreateSpannableForText(
        RuntimeEnvironment.getApplication().assets,
        attributedString,
        null,
    )
  }

  companion object {
    @JvmStatic
    @ParameterizedRobolectricTestRunner.Parameters(name = "prepared={0}")
    fun parameters(): List<Array<Boolean>> = listOf(arrayOf(false), arrayOf(true))
  }
}
