/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import com.facebook.react.common.mapbuffer.MapBuffer
import com.facebook.react.modules.fresco.ImageCacheControl
import com.facebook.react.views.image.ImageResizeMethod
import com.facebook.react.views.image.ImageResizeMode

/** Parsed image prefetch parameters decoded from a native [MapBuffer]. */
internal class ImagePrefetcherRequestParams(params: MapBuffer) {

  val uri: String = params.getString(IS_KEY_URI)
  val defaultSrc: String = params.getString(IS_KEY_DEFAULT_SRC)
  val resizeMode: String = ImageResizeMode.fromInt(params.getInt(IS_KEY_RESIZE_MODE))
  val resizeMethod: ImageResizeMethod =
      ImageResizeMethod.parse(params.getString(IS_KEY_RESIZE_METHOD))
  val blurRadius: Float = params.getDouble(IS_KEY_BLUR_RADIUS).toFloat()
  val imageWidth: Int = params.getInt(IS_KEY_IMAGE_WIDTH)
  val imageHeight: Int = params.getInt(IS_KEY_IMAGE_HEIGHT)
  val resizeMultiplier: Float = params.getDouble(IS_KEY_RESIZE_MULTIPLIER).toFloat()
  val shouldNotifyLoadEvents: Boolean = params.getBoolean(IS_KEY_SHOULD_NOTIFY_LOAD_EVENTS)
  val overlayColor: Int? = getNullableInt(params, IS_KEY_OVERLAY_COLOR)
  val tintColor: Int? = getNullableInt(params, IS_KEY_TINT_COLOR)
  val fadeDuration: Int = params.getInt(IS_KEY_FADE_DURATION)
  val progressiveRenderingEnabled: Boolean = params.getBoolean(IS_KEY_PROGRESSIVE_RENDERING_ENABLED)
  val loadingIndicatorSrc: String = params.getString(IS_KEY_LOADING_INDICATOR_SRC)
  val analyticTag: String = params.getString(IS_KEY_ANALYTIC_TAG)
  val tag: Int = params.getInt(IS_KEY_TAG)
  val viewWidth: Int = params.getInt(IS_KEY_VIEW_WIDTH)
  val viewHeight: Int = params.getInt(IS_KEY_VIEW_HEIGHT)
  val cacheControl: ImageCacheControl =
      imageCacheControlFromString(
          if (params.contains(IS_KEY_CACHE_CONTROL)) params.getString(IS_KEY_CACHE_CONTROL)
          else null,
      )

  // TODO: add support for custom headers for OSS.
  // Note: this todo is from the original implementation in ReactVitoImageView.

  private companion object {
    // Keep in sync with ReactCommon/react/renderer/imagemanager/platform/android/conversions.h
    private const val IS_KEY_URI = 0
    private const val IS_KEY_DEFAULT_SRC = 1
    private const val IS_KEY_RESIZE_MODE = 2
    private const val IS_KEY_RESIZE_METHOD = 3
    private const val IS_KEY_BLUR_RADIUS = 4
    private const val IS_KEY_IMAGE_WIDTH = 5
    private const val IS_KEY_IMAGE_HEIGHT = 6
    private const val IS_KEY_RESIZE_MULTIPLIER = 7
    private const val IS_KEY_SHOULD_NOTIFY_LOAD_EVENTS = 8
    private const val IS_KEY_OVERLAY_COLOR = 9
    private const val IS_KEY_TINT_COLOR = 10
    private const val IS_KEY_FADE_DURATION = 11
    private const val IS_KEY_PROGRESSIVE_RENDERING_ENABLED = 12
    private const val IS_KEY_LOADING_INDICATOR_SRC = 13
    private const val IS_KEY_ANALYTIC_TAG = 14
    private const val IS_KEY_TAG = 15
    private const val IS_KEY_VIEW_WIDTH = 16
    private const val IS_KEY_VIEW_HEIGHT = 17
    private const val IS_KEY_CACHE_CONTROL = 18

    private fun getNullableInt(mapBuffer: MapBuffer, key: Int): Int? {
      return if (mapBuffer.contains(key)) mapBuffer.getInt(key) else null
    }
  }
}
