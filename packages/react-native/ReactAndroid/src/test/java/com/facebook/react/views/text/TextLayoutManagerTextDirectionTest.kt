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
  fun `isolated text in an rtl layout is laid out right to left`() {
    val layout = createLayout("\u2068Anna\u2069 \u2013 \u2068Bob\u2069", "rtl")

    assertThat(layout.getParagraphDirection(0)).isEqualTo(Layout.DIR_RIGHT_TO_LEFT)
  }

  @Test
  fun `text without strong characters in an rtl layout is laid out right to left`() {
    val layout = createLayout("1 \u2013 2", "rtl")

    assertThat(layout.getParagraphDirection(0)).isEqualTo(Layout.DIR_RIGHT_TO_LEFT)
  }

  @Test
  fun `text starting with a left to right character in an rtl layout is laid out left to right`() {
    val layout = createLayout("Anna \u2013 Bob\n1 \u2013 2", "rtl")

    assertThat(layout.getParagraphDirection(0)).isEqualTo(Layout.DIR_LEFT_TO_RIGHT)
    assertThat(layout.getParagraphDirection(layout.lineCount - 1))
        .isEqualTo(Layout.DIR_LEFT_TO_RIGHT)
  }

  @Test
  fun `isolated text in an ltr layout is laid out left to right`() {
    val layout = createLayout("\u2068Anna\u2069 \u2013 \u2068Bob\u2069", "ltr")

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
