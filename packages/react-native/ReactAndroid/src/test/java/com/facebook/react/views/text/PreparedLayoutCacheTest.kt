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
class PreparedLayoutCacheTest {

  private fun createPreparedLayout(text: String, reactTags: IntArray): PreparedLayout {
    val spannable = SpannableString(text)
    val layout =
        TextLayoutManager.createLayout(
            spannable,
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
        maximumNumberOfLines = -1,
        verticalOffset = 0f,
        reactTags = reactTags,
        textBreakStrategy = Layout.BREAK_STRATEGY_SIMPLE,
        justificationMode = Layout.JUSTIFICATION_MODE_NONE,
        baseTextAttributes = TextAttributeProps.fromMapBuffer(WritableMapBuffer()),
        sourceText = spannable,
    )
  }

  @Test
  fun putAndGet_evictsLeastRecentlyUsedEntries() {
    val cache = PreparedLayoutCache(maxSize = 2)
    val first = createPreparedLayout("first", intArrayOf(1))
    val second = createPreparedLayout("second", intArrayOf(2))
    val third = createPreparedLayout("third", intArrayOf(3))

    cache.put(1L, first)
    cache.put(2L, second)
    assertThat(cache.get(1L)).isSameAs(first)

    cache.put(3L, third)
    assertThat(cache.get(1L)).isSameAs(first)
    assertThat(cache.get(2L)).isNull()
    assertThat(cache.get(3L)).isSameAs(third)
  }

  @Test
  fun maxSizeZero_disablesCachingWithoutThrowing() {
    val cache = PreparedLayoutCache(maxSize = 0)
    val first = createPreparedLayout("first", intArrayOf(1))

    cache.put(1L, first)
    assertThat(cache.get(1L)).isNull()
    assertThat(cache.getWithReactTags(1L, intArrayOf(1))).isNull()
  }

  @Test
  fun getWithReactTags_reusesOrClonesWrapperAndHandlesEviction() {
    val cache = PreparedLayoutCache(maxSize = 2)
    val original = createPreparedLayout("hello", intArrayOf(10, 20))
    cache.put(1L, original)

    assertThat(cache.getWithReactTags(1L, null)).isSameAs(original)
    assertThat(cache.getWithReactTags(1L, intArrayOf(10, 20))).isSameAs(original)

    val rebound = cache.getWithReactTags(1L, intArrayOf(30, 40))
    assertThat(rebound).isNotNull()
    assertThat(rebound).isNotSameAs(original)
    assertThat(rebound!!.layout).isSameAs(original.layout)
    assertThat(rebound.reactTags).containsExactly(30, 40)

    cache.clear()
    assertThat(cache.getWithReactTags(1L, intArrayOf(30, 40))).isNull()
  }
}
