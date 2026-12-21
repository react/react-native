/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.text.Layout
import com.facebook.proguard.annotations.DoNotStrip

/**
 * Encapsulates an {android.text.Layout} along with any additional state needed to render or measure
 * it.
 */
@DoNotStrip
internal class PreparedLayout(
    val layout: Layout,
    val maximumNumberOfLines: Int,
    val verticalOffset: Float,
    val reactTags: IntArray,
    val textBreakStrategy: Int,
    val justificationMode: Int,
    val baseTextAttributes: TextAttributeProps,
    // The full, un-ellipsized logical text. Required (no default) because when the layout is
    // ellipsized `layout.text` is an Android `Ellipsizer` whose `toString()` is only the on-screen
    // (truncated) text; every caller must consciously supply the complete string so accessibility
    // and view-hierarchy consumers never fall back to the truncated text.
    val sourceText: CharSequence,
) {
  @DoNotStrip
  fun withReactTags(reactTags: IntArray): PreparedLayout {
    if (this.reactTags.contentEquals(reactTags)) {
      return this
    }
    return PreparedLayout(
        layout,
        maximumNumberOfLines,
        verticalOffset,
        reactTags,
        textBreakStrategy,
        justificationMode,
        baseTextAttributes,
        sourceText,
    )
  }
}
