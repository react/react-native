/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text.internal.span

import android.text.TextPaint
import android.text.style.CharacterStyle

internal class ShadowStyleSpan(
    private val dx: Float,
    private val dy: Float,
    private val radius: Float,
    val color: Int,
) : CharacterStyle(), ReactSpan {
  override fun updateDrawState(textPaint: TextPaint) {
    textPaint.setShadowLayer(radius, dx, dy, color)
  }

  override fun hasSameStyle(other: ReactSpan): Boolean =
      other is ShadowStyleSpan &&
          other.dx.compareTo(dx) == 0 &&
          other.dy.compareTo(dy) == 0 &&
          other.radius.compareTo(radius) == 0 &&
          other.color == color
}
