/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.text.Layout
import android.text.SpannableString
import android.text.TextPaint
import com.facebook.react.common.mapbuffer.WritableMapBuffer
import com.facebook.yoga.YogaMeasureMode
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34])
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class TextLayoutManagerTextDirectionTest {

  @Test
  fun `rtl text with only isolated strong characters is laid out right to left`() {
    val layout = createLayout("⁨Anna⁩ – ⁨Bob⁩", "rtl")

    assertThat(layout.getParagraphDirection(0)).isEqualTo(Layout.DIR_RIGHT_TO_LEFT)
  }

  @Test
  fun `rtl text without strong characters is laid out right to left`() {
    val layout = createLayout("1 – 2", "rtl")

    assertThat(layout.getParagraphDirection(0)).isEqualTo(Layout.DIR_RIGHT_TO_LEFT)
  }

  @Test
  fun `rtl text starting with a left to right character is laid out left to right`() {
    val layout = createLayout("Anna – Bob", "rtl")

    assertThat(layout.getParagraphDirection(0)).isEqualTo(Layout.DIR_LEFT_TO_RIGHT)
  }

  @Test
  fun `ltr text with only isolated strong characters is laid out left to right`() {
    val layout = createLayout("⁨Anna⁩ – ⁨Bob⁩", "ltr")

    assertThat(layout.getParagraphDirection(0)).isEqualTo(Layout.DIR_LEFT_TO_RIGHT)
  }

  private fun createLayout(text: String, layoutDirection: String): Layout {
    val attributes =
        WritableMapBuffer()
            .put(TextAttributeProps.TA_KEY_FONT_SIZE, 16.0)
            .put(TextAttributeProps.TA_KEY_LAYOUT_DIRECTION, layoutDirection)
    val fragment =
        WritableMapBuffer()
            .put(TextLayoutManager.FR_KEY_STRING, text)
            .put(TextLayoutManager.FR_KEY_TEXT_ATTRIBUTES, attributes)
    val attributedString =
        WritableMapBuffer()
            .put(TextLayoutManager.AS_KEY_FRAGMENTS, WritableMapBuffer().put(0, fragment))
            .put(TextLayoutManager.AS_KEY_BASE_ATTRIBUTES, attributes)

    return TextLayoutManager.createLayout(
            SpannableString(text),
            TextPaint(TextPaint.ANTI_ALIAS_FLAG).apply { textSize = 16f },
            attributedString,
            WritableMapBuffer()
                .put(TextLayoutManager.PA_KEY_TEXT_BREAK_STRATEGY, "highQuality")
                .put(TextLayoutManager.PA_KEY_HYPHENATION_FREQUENCY, "none"),
            /* width = */ 400f,
            YogaMeasureMode.EXACTLY,
            /* height = */ Float.NaN,
            YogaMeasureMode.UNDEFINED,
        )
        .layout
  }
}
