/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.annotation.SuppressLint
import android.graphics.text.LineBreakConfig
import android.text.Layout
import android.text.SpannableString
import android.text.TextPaint
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.mapbuffer.WritableMapBuffer
import com.facebook.yoga.YogaMeasureMode
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

@OptIn(UnstableReactNativeAPI::class)
@RunWith(RobolectricTestRunner::class)
@SuppressLint("NewApi")
@Config(sdk = [34])
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class PreparedLayoutTest {

  private fun createPreparedLayout(reactTags: IntArray): PreparedLayout {
    val text = SpannableString("Hello world")
    val layout =
        TextLayoutManager.createLayout(
            text,
            null,
            200f,
            YogaMeasureMode.AT_MOST,
            true,
            Layout.BREAK_STRATEGY_SIMPLE,
            Layout.HYPHENATION_FREQUENCY_NONE,
            LineBreakConfig.LINE_BREAK_STYLE_NONE,
            LineBreakConfig.LINE_BREAK_WORD_STYLE_NONE,
            Layout.Alignment.ALIGN_NORMAL,
            Layout.JUSTIFICATION_MODE_NONE,
            null,
            -1,
            TextPaint().apply { textSize = 14f },
        )
    return PreparedLayout(
        layout = layout,
        maximumNumberOfLines = 2,
        verticalOffset = 1.5f,
        reactTags = reactTags,
        textBreakStrategy = Layout.BREAK_STRATEGY_SIMPLE,
        justificationMode = Layout.JUSTIFICATION_MODE_NONE,
        baseTextAttributes = TextAttributeProps.fromMapBuffer(WritableMapBuffer()),
        sourceText = text,
    )
  }

  @Test
  fun `withReactTags returns same instance when tags match`() {
    val original = createPreparedLayout(intArrayOf(10, 20))

    val reused = original.withReactTags(intArrayOf(10, 20))

    assertThat(reused).isSameAs(original)
  }

  @Test
  fun `withReactTags clones wrapper sharing layout when tags differ`() {
    val original = createPreparedLayout(intArrayOf(10, 20))

    val reused = original.withReactTags(intArrayOf(30, 40))

    assertThat(reused).isNotSameAs(original)
    assertThat(reused.layout).isSameAs(original.layout)
    assertThat(reused.sourceText).isSameAs(original.sourceText)
    assertThat(reused.baseTextAttributes).isSameAs(original.baseTextAttributes)
    assertThat(reused.maximumNumberOfLines).isEqualTo(original.maximumNumberOfLines)
    assertThat(reused.verticalOffset).isEqualTo(original.verticalOffset)
    assertThat(reused.textBreakStrategy).isEqualTo(original.textBreakStrategy)
    assertThat(reused.justificationMode).isEqualTo(original.justificationMode)
    assertThat(reused.reactTags).containsExactly(30, 40)
    assertThat(original.reactTags).containsExactly(10, 20)
  }
}
