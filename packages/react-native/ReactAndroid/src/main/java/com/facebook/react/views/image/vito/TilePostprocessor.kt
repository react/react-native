/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import android.graphics.Bitmap
import android.graphics.BitmapShader
import android.graphics.Canvas
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.Rect
import android.graphics.Shader
import com.facebook.common.references.CloseableReference
import com.facebook.drawee.drawable.ScalingUtils
import com.facebook.imagepipeline.bitmaps.PlatformBitmapFactory
import com.facebook.imagepipeline.request.BasePostprocessor

// Fresco lacks support for repeating images, see https://github.com/facebook/fresco/issues/1575
// We implement it here as a postprocessing step.
/** Postprocessor that tiles a decoded image across the target view dimensions. */
internal class TilePostprocessor(
    val width: Int,
    val height: Int,
    val scaleType: ScalingUtils.ScaleType,
    val tileMode: Shader.TileMode,
    val tileMatrix: Matrix = Matrix(),
) : BasePostprocessor() {
  override fun process(
      source: Bitmap,
      bitmapFactory: PlatformBitmapFactory,
  ): CloseableReference<Bitmap> {
    val destRect = Rect(0, 0, width, height)
    scaleType.getTransform(tileMatrix, destRect, source.width, source.height, 0.0f, 0.0f)
    val paint = Paint()
    paint.isAntiAlias = true
    val shader = BitmapShader(source, tileMode, tileMode)
    shader.setLocalMatrix(tileMatrix)
    paint.shader = shader
    val output = bitmapFactory.createBitmap(width, height)
    return try {
      val canvas = Canvas(output.get())
      canvas.drawRect(destRect, paint)
      output.clone()
    } finally {
      CloseableReference.closeSafely(output)
    }
  }
}
