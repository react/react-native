/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import android.graphics.Canvas
import android.graphics.ColorFilter
import android.graphics.PixelFormat
import android.graphics.drawable.Drawable
import com.facebook.fresco.vito.options.ImageOptions

/**
 * Placeholder overlay drawable that records [overlayColor] for [ImageOptions] equality without
 * painting over the image (border-radius clipping is handled by `BackgroundStyleApplicator`).
 */
internal class OverlayColorDrawable(val overlayColor: Int) : Drawable() {
  override fun draw(canvas: Canvas): Unit = Unit

  override fun setAlpha(alpha: Int): Unit = Unit

  override fun setColorFilter(colorFilter: ColorFilter?): Unit = Unit

  @Deprecated("Deprecated in Java") override fun getOpacity(): Int = PixelFormat.TRANSPARENT

  override fun equals(other: Any?): Boolean =
      this === other || (other is OverlayColorDrawable && overlayColor == other.overlayColor)

  override fun hashCode(): Int = overlayColor
}
