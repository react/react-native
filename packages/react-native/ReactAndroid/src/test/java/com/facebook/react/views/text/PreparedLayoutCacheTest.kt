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

  private fun createPreparedLayout(content: String, reactTags: IntArray): PreparedLayout {
    val text = SpannableString(content)
    val layout =
        TextLayoutManager.createLayout(
            text,
            null,
            200f,
            YogaMeasureMode.AT_MOST,
            true,
            Layout.BREAK_STRATEGY_SIMPLE,
            0,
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
        verticalOffset = 0f,
        reactTags = reactTags,
        textBreakStrategy = Layout.BREAK_STRATEGY_SIMPLE,
        justificationMode = Layout.JUSTIFICATION_MODE_NONE,
        baseTextAttributes = TextAttributeProps.fromMapBuffer(WritableMapBuffer()),
        sourceText = text,
    )
  }

  @Test
  fun putAndGet_returnsStoredEntryAndIgnoresZeroKey() {
    val cache = PreparedLayoutCache(initialCapacity = 8)
    val layout = createPreparedLayout("hello", intArrayOf(10, 20))

    cache.put(0L, layout)
    assertThat(cache.get(0L)).isNull()

    cache.put(1L, layout)
    assertThat(cache.get(1L)).isSameAs(layout)
    assertThat(cache.get(2L)).isNull()
  }

  @Test
  fun getWithReactTags_attachesDivergentTagsWithoutMutatingCachedEntry() {
    val cache = PreparedLayoutCache(initialCapacity = 8)
    val cached = createPreparedLayout("hello world", intArrayOf(10, 20))
    cache.put(1L, cached)

    assertThat(cache.getWithReactTags(1L, null)).isSameAs(cached)
    assertThat(cache.getWithReactTags(1L, intArrayOf(10, 20))).isSameAs(cached)

    val rebound = cache.getWithReactTags(1L, intArrayOf(30, 40))
    assertThat(rebound).isNotNull()
    assertThat(rebound).isNotSameAs(cached)
    assertThat(rebound!!.layout).isSameAs(cached.layout)
    assertThat(rebound.reactTags).containsExactly(30, 40)
    assertThat(cached.reactTags).containsExactly(10, 20)

    val manyTags = IntArray(12) { it + 100 }
    val reboundMany = cache.getWithReactTags(1L, manyTags)
    assertThat(reboundMany).isNotNull()
    assertThat(reboundMany!!.reactTags).containsExactly(*manyTags)
  }

  @Test
  fun growthRemoveAllAndClear_preserveProbeChains() {
    val cache = PreparedLayoutCache(initialCapacity = 8)
    val layouts = (1..200).map { createPreparedLayout("item-$it", intArrayOf(it)) }

    for (i in 1..200) {
      cache.put(i.toLong(), layouts[i - 1])
    }
    for (i in 1..200) {
      assertThat(cache.get(i.toLong())).isSameAs(layouts[i - 1])
    }

    val toRemove = LongArray(150) { (it + 1).toLong() }
    cache.removeAll(toRemove)
    for (i in 1..150) {
      assertThat(cache.get(i.toLong())).isNull()
    }
    for (i in 151..200) {
      assertThat(cache.get(i.toLong())).isSameAs(layouts[i - 1])
    }

    val replacement = createPreparedLayout("replaced", intArrayOf(999))
    cache.put(200L, replacement)
    assertThat(cache.get(200L)).isSameAs(replacement)

    cache.removeAll(null)
    cache.removeAll(longArrayOf(0L, 9999L))
    assertThat(cache.get(200L)).isSameAs(replacement)

    cache.clear()
    for (i in 151..200) {
      assertThat(cache.get(i.toLong())).isNull()
    }
  }

  @Test
  fun getWithReactTags_evictsStaleIdsAndCloseRejectsSubsequentPuts() {
    val cache = PreparedLayoutCache(initialCapacity = 8)
    val layout1 = createPreparedLayout("first", intArrayOf(1))
    val layout2 = createPreparedLayout("second", intArrayOf(2))
    cache.put(1L, layout1)
    cache.put(2L, layout2)

    val resolved = cache.getWithReactTags(2L, intArrayOf(20), longArrayOf(1L))
    assertThat(resolved).isNotNull()
    assertThat(resolved!!.reactTags).containsExactly(20)
    assertThat(cache.get(1L)).isNull()
    assertThat(cache.get(2L)).isSameAs(layout2)

    cache.close()
    assertThat(cache.get(2L)).isNull()

    val lateLayout = createPreparedLayout("late", intArrayOf(3))
    cache.put(3L, lateLayout)
    assertThat(cache.get(3L)).isNull()
  }
}
