/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import android.graphics.Rect
import android.graphics.drawable.Drawable
import com.facebook.datasource.DataSource
import com.facebook.drawee.drawable.AutoRotateDrawable
import com.facebook.fresco.vito.core.PrefetchTarget
import com.facebook.fresco.vito.core.VitoImageRequest
import com.facebook.fresco.vito.options.ImageOptions
import com.facebook.fresco.vito.provider.FrescoVitoProvider
import com.facebook.fresco.vito.source.DrawableResImageSource
import com.facebook.fresco.vito.source.ImageSourceProvider
import com.facebook.imagepipeline.common.Priority
import com.facebook.react.common.mapbuffer.MapBuffer
import com.facebook.react.modules.fresco.ImageCacheControl
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.views.image.ImageResizeMode
import com.facebook.react.views.image.ReactCallerContextFactory
import com.facebook.react.views.imagehelper.ImageSource
import com.facebook.react.views.imagehelper.ResourceDrawableIdHelper

internal class ImagePrefetcher(val callerContextFactory: ReactCallerContextFactory) :
    PrefetchedResourceProvider<VitoImageRequest> {

  private data class PrefetchKey(val surfaceId: Int, val reactTag: Int)

  private val PREFETCH_RESOURCE_TAG = "ImagePrefetcher_prefetchResource"
  private val MAX_CACHE_SIZE = 128

  private val storedImageRequests =
      object :
          LinkedHashMap<PrefetchKey, Pair<VitoImageRequest, DataSource<Void?>>>(
              MAX_CACHE_SIZE,
              0.75f,
              true,
          ) {
        override fun removeEldestEntry(
            eldest: MutableMap.MutableEntry<PrefetchKey, Pair<VitoImageRequest, DataSource<Void?>>>,
        ): Boolean {
          val shouldEvict = size > MAX_CACHE_SIZE
          if (shouldEvict) {
            eldest.value.second.close()
          }
          return shouldEvict
        }
      }

  fun prefetchResources(
      surfaceId: Int,
      reactContext: ThemedReactContext,
      params: MapBuffer,
  ) {
    val mapBufferList = params.getMapBufferList(0)
    val count = mapBufferList.size
    for (i in 0 until count) {
      val mapBuffer = mapBufferList.get(i)
      val parsedParams = ImagePrefetcherRequestParams(mapBuffer)
      val imageSource =
          ImageSource(
              reactContext,
              parsedParams.uri,
              parsedParams.imageWidth.toDouble(),
              parsedParams.imageHeight.toDouble(),
          )

      val vitoImageSource = ImageSourceProvider.forUri(imageSource.uri)
      if (vitoImageSource is DrawableResImageSource) {
        vitoImageSource.prefetch(reactContext.resources)
        continue // We don't need URI-based prefetching
      }

      val cacheControl = parsedParams.cacheControl
      if (cacheControl == ImageCacheControl.ONLY_IF_CACHED) {
        continue
      }

      val defaultImageResId =
          ResourceDrawableIdHelper.getResourceDrawableId(
              reactContext,
              parsedParams.defaultSrc,
          )
      val scaleType = ImageResizeMode.toScaleType(parsedParams.resizeMode)
      var loadingImageDrawable: Drawable? = null
      if (!parsedParams.loadingIndicatorSrc.isBlank()) {
        val loadingIndicatorDrawable =
            ResourceDrawableIdHelper.getResourceDrawable(
                reactContext,
                parsedParams.loadingIndicatorSrc,
            )
        val animatedDrawable = loadingIndicatorDrawable?.let { AutoRotateDrawable(it, 1_000) }
        loadingImageDrawable = animatedDrawable ?: loadingIndicatorDrawable
      }
      val tileMode = ImageResizeMode.toTileMode(parsedParams.resizeMode)

      val downloadListener =
          if (parsedParams.shouldNotifyLoadEvents)
              ImagePrefetcherDownloadListener.createNullable(
                  surfaceId,
                  parsedParams.tag,
                  reactContext,
                  imageSource,
              )
          else null

      val imageOptions =
          ImageOptionsBuilder.create(
                  ImageOptions.create().build(),
                  imageSource,
                  null /*globalImageLoadListener*/,
                  defaultImageResId,
                  scaleType,
                  loadingImageDrawable,
                  parsedParams.viewWidth,
                  parsedParams.viewHeight,
                  parsedParams.resizeMultiplier,
                  parsedParams.resizeMethod,
                  parsedParams.blurRadius,
                  tileMode,
                  downloadListener,
                  parsedParams.overlayColor,
                  parsedParams.tintColor,
                  parsedParams.progressiveRenderingEnabled,
                  parsedParams.fadeDuration,
                  Priority.LOW,
              )
              .build()

      val viewport = Rect(0, 0, parsedParams.viewWidth, parsedParams.viewHeight)
      val callerContext =
          callerContextFactory.getOrCreateCallerContext(
              reactContext.moduleName,
              parsedParams.analyticTag,
          )
      val imageRequest =
          FrescoVitoProvider.getImagePipeline()
              .createImageRequest(
                  reactContext.resources,
                  vitoImageSource,
                  imageOptions,
                  false,
                  viewport,
                  callerContext,
              )

      if (cacheControl == ImageCacheControl.RELOAD) {
        FrescoVitoProvider.getImagePipeline().evictFromCaches(imageRequest)
      }

      val dataSource =
          FrescoVitoProvider.getPrefetcher()
              .prefetch(
                  PrefetchTarget.MEMORY_DECODED,
                  imageRequest,
                  callerContext,
                  null,
                  PREFETCH_RESOURCE_TAG,
              )

      val key = PrefetchKey(surfaceId, parsedParams.tag)
      storedImageRequests[key]?.second?.close()
      storedImageRequests[key] = Pair(imageRequest, dataSource)
    }
  }

  fun discardPrefetchedResource(surfaceId: Int, reactTag: Int) {
    val key = PrefetchKey(surfaceId, reactTag)
    storedImageRequests[key]?.second?.close()
    storedImageRequests.remove(key)
  }

  override fun getPrefetchedResource(surfaceId: Int, reactTag: Int): VitoImageRequest? {
    return storedImageRequests[PrefetchKey(surfaceId, reactTag)]?.first
  }
}
