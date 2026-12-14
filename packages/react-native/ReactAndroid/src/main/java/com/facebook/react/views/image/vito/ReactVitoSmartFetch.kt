/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import android.content.res.Resources
import android.graphics.Rect
import android.net.Uri
import com.facebook.common.util.UriUtil
import com.facebook.drawee.drawable.SizingHint
import com.facebook.fresco.urimod.SmartFetchStrategy
import com.facebook.fresco.vito.core.VitoImageRequest
import com.facebook.fresco.vito.options.ImageOptions
import com.facebook.fresco.vito.provider.FrescoVitoProvider
import com.facebook.fresco.vito.source.SmartFetchOptIn
import com.facebook.fresco.vito.source.SmartImageSource
import com.facebook.react.modules.fresco.ImageCacheControl

internal object ReactVitoSmartFetch {
  private const val MIN_VIEWPORT_SIZE_PX = 10

  fun isEligibleSource(
      analyticTag: String?,
      supportedAnalyticTags: Set<String>,
      cacheControl: ImageCacheControl,
      uri: Uri,
  ): Boolean =
      analyticTag in supportedAnalyticTags &&
          cacheControl == ImageCacheControl.DEFAULT &&
          UriUtil.isNetworkUri(uri)

  fun isEligible(
      analyticTag: String?,
      supportedAnalyticTags: Set<String>,
      cacheControl: ImageCacheControl,
      uri: Uri,
      viewportWidth: Int,
      viewportHeight: Int,
  ): Boolean =
      isEligibleSource(analyticTag, supportedAnalyticTags, cacheControl, uri) &&
          viewportWidth >= MIN_VIEWPORT_SIZE_PX &&
          viewportHeight >= MIN_VIEWPORT_SIZE_PX

  fun createImageRequest(
      resources: Resources,
      uri: Uri,
      imageOptions: ImageOptions,
      viewport: Rect,
      callerContext: Any?,
  ): VitoImageRequest {
    val imagePipeline = FrescoVitoProvider.getImagePipeline()
    val source =
        SmartImageSource(
            imageUri = uri,
            sizingHint = SizingHint.DEFAULT,
            smartFetchOptIn = SmartFetchOptIn.ENABLED_NO_FALLBACK,
        )

    return imagePipeline.createImageRequest(
        resources,
        source,
        imageOptions,
        false,
        viewport,
        callerContext,
        null,
        SmartFetchStrategy.DEFAULT,
    )
  }
}
