/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image

import android.content.Context
import android.net.Uri
import com.facebook.drawee.backends.pipeline.Fresco
import com.facebook.imagepipeline.common.RotationOptions
import com.facebook.imagepipeline.request.ImageRequest
import com.facebook.imagepipeline.request.ImageRequest.RequestLevel
import com.facebook.imagepipeline.request.ImageRequestBuilder
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.modules.fresco.ImageCacheControl
import com.facebook.react.modules.fresco.ReactNetworkImageRequest
import com.facebook.react.views.imagehelper.ImageSource
import com.facebook.react.views.imagehelper.ImageSource.Companion.getTransparentBitmapImageSource
import com.facebook.react.views.imagehelper.MultiSourceHelper

internal object ReactImageRequests {
  private class Source(
      context: Context,
      uri: String?,
      width: Double,
      height: Double,
      cache: ImageCacheControl,
      val headers: ReadableMap?,
      val method: String,
      val body: String?,
  ) : ImageSource(context, uri, width, height, cache) {
    override fun equals(other: Any?): Boolean =
        other is Source &&
            super.equals(other) &&
            headers == other.headers &&
            method == other.method &&
            body == other.body

    override fun hashCode(): Int = java.util.Objects.hash(super.hashCode(), headers, method, body)
  }

  fun hasRequestMetadata(source: ImageSource): Boolean =
      source is Source && (source.headers != null || source.method != "GET" || source.body != null)

  fun sources(
      context: Context,
      sources: ReadableArray?,
      warn: (String?) -> Unit = {},
  ): List<ImageSource> {
    if (sources == null || sources.size() == 0)
        return listOf(getTransparentBitmapImageSource(context))
    return (0 until sources.size()).mapNotNull { index ->
      val raw = sources.getMap(index) ?: return@mapNotNull null
      val source =
          Source(
              context,
              raw.getString("uri"),
              if (sources.size() > 1) raw.getDouble("width") else 0.0,
              if (sources.size() > 1) raw.getDouble("height") else 0.0,
              computeCacheControl(raw.getString("cache")),
              raw.getMap("headers")?.takeIf { it.keySetIterator().hasNextKey() },
              raw.getString("method")?.takeIf { it.isNotEmpty() } ?: "GET",
              raw.getString("body")?.takeIf { it.isNotEmpty() },
          )
      if (source.uri == Uri.EMPTY) {
        warn(source.source)
        getTransparentBitmapImageSource(context)
      } else {
        source
      }
    }
  }

  private fun computeCacheControl(cacheControl: String?): ImageCacheControl {
    return when (cacheControl) {
      null,
      "default" -> ImageCacheControl.DEFAULT
      "reload" -> ImageCacheControl.RELOAD
      "force-cache" -> ImageCacheControl.FORCE_CACHE
      "only-if-cached" -> ImageCacheControl.ONLY_IF_CACHED
      else -> ImageCacheControl.DEFAULT
    }
  }

  private fun computeRequestLevel(cacheControl: ImageCacheControl): RequestLevel {
    return when (cacheControl) {
      ImageCacheControl.ONLY_IF_CACHED -> RequestLevel.DISK_CACHE
      else -> RequestLevel.FULL_FETCH
    }
  }

  fun request(
      source: ImageSource,
      headers: ReadableMap?,
      configure: ImageRequestBuilder.() -> Unit = {},
  ): ImageRequest {
    val builder =
        ImageRequestBuilder.newBuilderWithSource(source.uri)
            .setRotationOptions(RotationOptions.autoRotate())
            .setLowestPermittedRequestLevel(computeRequestLevel(source.cacheControl))
    builder.configure()
    val metadata = source as? Source
    val request =
        ReactNetworkImageRequest.create(
            builder,
            metadata?.headers ?: headers,
            source.cacheControl,
            metadata?.method ?: "GET",
            metadata?.body,
        )
    if (source.cacheControl == ImageCacheControl.RELOAD) {
      val pipeline = Fresco.getImagePipeline()
      pipeline.evictFromMemoryCache(request.customCacheKey?.let(Uri::parse) ?: source.uri)
      pipeline.evictFromDiskCache(request)
    }
    return request
  }

  @JvmStatic
  fun forScene(
      context: Context,
      candidates: ReadableArray,
      width: Int,
      height: Int,
  ): ImageRequest? {
    if (candidates.size() == 0) return null
    val sources = sources(context, candidates)
    if (sources.size > 1 && (width <= 0 || height <= 0)) return null
    val selected =
        if (sources.size == 1) sources.first()
        else MultiSourceHelper.findBestSourceForSize(width, height, sources, 1.0) ?: return null
    val first = candidates.getMap(0)
    return request(selected, first?.getMap("headers"))
  }
}
