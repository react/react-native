/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import android.graphics.drawable.Drawable
import com.facebook.imagepipeline.image.ImageInfo
import com.facebook.react.bridge.ReactContext
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.events.EventDispatcher
import com.facebook.react.views.image.ImageLoadEvent
import com.facebook.react.views.imagehelper.ImageSource

/** Dispatches React Native [ImageLoadEvent]s for Fresco Vito image loads and prefetches. */
internal class ImagePrefetcherDownloadListener(
    val surfaceId: Int,
    val reactTag: Int,
    val eventDispatcher: EventDispatcher,
    val downloadListenerImageSource: ImageSource?,
) : ReactImageDownloadListener() {
  // TODO: Somehow get image size and convert `loaded` and `total` to image bytes.
  // Note: this todo is from the original implementation in ReactVitoImageView.
  override fun onProgressChange(loaded: Int, total: Int): Unit =
      eventDispatcher.dispatchEvent(
          ImageLoadEvent.createProgressEvent(
              surfaceId,
              reactTag,
              downloadListenerImageSource?.source,
              loaded,
              total,
          ),
      )

  override fun onSubmit(id: Long, callerContext: Any?): Unit =
      eventDispatcher.dispatchEvent(ImageLoadEvent.createLoadStartEvent(surfaceId, reactTag))

  override fun onFailure(id: Long, error: Drawable?, throwable: Throwable?) {
    eventDispatcher.dispatchEvent(
        ImageLoadEvent.createErrorEvent(
            surfaceId,
            reactTag,
            throwable ?: MISSING_IMAGE_LOAD_FAILURE,
        ),
    )
    eventDispatcher.dispatchEvent(ImageLoadEvent.createLoadEndEvent(surfaceId, reactTag))
  }

  override fun onFinalImageSet(
      id: Long,
      imageOrigin: Int,
      imageInfo: ImageInfo?,
      drawable: Drawable?,
  ) {
    if (imageInfo != null) {
      eventDispatcher.dispatchEvent(
          ImageLoadEvent.createLoadEvent(
              surfaceId,
              reactTag,
              downloadListenerImageSource?.source,
              imageInfo.width,
              imageInfo.height,
          ),
      )
      eventDispatcher.dispatchEvent(ImageLoadEvent.createLoadEndEvent(surfaceId, reactTag))
    }
  }

  companion object {
    fun createNullable(
        surfaceId: Int,
        reactTag: Int,
        reactContext: ReactContext,
        downloadListenerImageSource: ImageSource?,
    ): ImagePrefetcherDownloadListener? =
        UIManagerHelper.getEventDispatcher(reactContext)?.let {
          ImagePrefetcherDownloadListener(surfaceId, reactTag, it, downloadListenerImageSource)
        }
  }
}
