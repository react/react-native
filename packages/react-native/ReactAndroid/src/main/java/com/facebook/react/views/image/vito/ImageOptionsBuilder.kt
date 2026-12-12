/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import android.graphics.PorterDuff
import android.graphics.PorterDuffColorFilter
import android.graphics.Shader
import android.graphics.drawable.Drawable
import com.facebook.common.util.UriUtil
import com.facebook.drawee.drawable.RoundedCornersDrawable
import com.facebook.drawee.drawable.ScalingUtils
import com.facebook.fresco.vito.core.NopDrawable
import com.facebook.fresco.vito.options.ImageOptions
import com.facebook.imagepipeline.common.Priority
import com.facebook.imagepipeline.common.ResizeOptions.Companion.forDimensions
import com.facebook.imagepipeline.common.RotationOptions
import com.facebook.imagepipeline.core.DownsampleMode
import com.facebook.imagepipeline.postprocessors.IterativeBoxBlurPostProcessor
import com.facebook.imagepipeline.request.Postprocessor
import com.facebook.react.uimanager.PixelUtil.dpToPx
import com.facebook.react.views.image.GlobalImageLoadListener
import com.facebook.react.views.image.ImageResizeMethod
import com.facebook.react.views.image.MultiPostprocessor
import com.facebook.react.views.imagehelper.ImageSource
import java.util.LinkedList
import kotlin.math.roundToInt

/** Builds Fresco Vito [ImageOptions.Builder] instances from React Native image properties. */
internal object ImageOptionsBuilder {

  private const val REMOTE_IMAGE_FADE_DURATION_MS: Int = 300

  fun shouldResize(imageSource: ImageSource?, resizeMethod: ImageResizeMethod): Boolean =
      when {
        imageSource == null -> {
          false
        }
        // Resizing is inferior to scaling. See http://frescolib.org/docs/resizing-rotating.html
        // We resize here only for images likely to be from the device's camera, where the app
        // developer has no control over the original size
        resizeMethod == ImageResizeMethod.AUTO -> {
          UriUtil.isLocalContentUri(imageSource.uri) || UriUtil.isLocalFileUri(imageSource.uri)
        }
        else -> {
          resizeMethod == ImageResizeMethod.RESIZE
        }
      }

  fun create(
      defaultImageOptions: ImageOptions,
      imageSource: ImageSource?,
      globalImageLoadListener: GlobalImageLoadListener?,
      defaultImageResId: Int,
      scaleType: ScalingUtils.ScaleType,
      loadingImageDrawable: Drawable?,
      width: Int,
      height: Int,
      resizeMultiplier: Float,
      resizeMethod: ImageResizeMethod,
      blurRadius: Float,
      tileMode: Shader.TileMode,
      downloadListener: ReactImageDownloadListener?,
      overlayColor: Int?,
      tintColor: Int?,
      progressiveRenderingEnabled: Boolean?,
      fadeDurationMs: Int = REMOTE_IMAGE_FADE_DURATION_MS,
      priority: Priority? = null,
  ): ImageOptions.Builder {
    val postprocessors: MutableList<Postprocessor> = LinkedList()
    // BlurRadius is in points, but we need to convert it to pixels.
    // Divide `blurRadius` by 2 to more closely match other platforms.
    val pixelBlurRadius = blurRadius.dpToPx().toInt() / 2
    if (pixelBlurRadius > 0) {
      postprocessors.add(IterativeBoxBlurPostProcessor(2, pixelBlurRadius))
    }
    val isTiled = tileMode != Shader.TileMode.CLAMP
    if (isTiled) {
      postprocessors.add(TilePostprocessor(width, height, scaleType, tileMode))
    }

    val builder = defaultImageOptions.extend()
    builder.autoPlay(true)
    builder.rotate(RotationOptions.autoRotate())
    globalImageLoadListener?.let { imageSource?.uri?.let(it::onLoadAttempt) }
    if (defaultImageResId != 0) {
      builder.placeholderRes(defaultImageResId, scaleType)
    }
    loadingImageDrawable?.let { builder.placeholder(it, ScalingUtils.ScaleType.CENTER) }
    if (shouldResize(imageSource, resizeMethod)) {
      val resizedWidth = width * resizeMultiplier
      val resizedHeight = height * resizeMultiplier
      builder.resize(forDimensions(resizedWidth.roundToInt(), resizedHeight.roundToInt()))
    }
    if (resizeMethod == ImageResizeMethod.NONE) {
      builder.downsampleOverride(DownsampleMode.NEVER)
    }
    builder.scale(scaleType)
    builder.postprocess(MultiPostprocessor.from(postprocessors))
    downloadListener?.let(builder::progress)
    val roundedCornersDrawable =
        overlayColor?.let { RoundedCornersDrawable(NopDrawable).apply { setOverlayColor(it) } }
    builder.overlay(roundedCornersDrawable)
    if (tintColor != null) {
      builder.colorFilter(PorterDuffColorFilter(tintColor, PorterDuff.Mode.SRC_IN))
    }
    builder.fadeDurationMs(fadeDurationMs)
    builder.progressiveRendering(progressiveRenderingEnabled)
    if (priority != null) {
      builder.priority(priority)
    }
    return builder
  }
}
