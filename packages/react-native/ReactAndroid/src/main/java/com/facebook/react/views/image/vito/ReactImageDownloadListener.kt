/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import android.graphics.drawable.Drawable
import com.facebook.drawee.drawable.ForwardingDrawable
import com.facebook.fresco.ui.common.DimensionsInfo
import com.facebook.fresco.vito.core.NopDrawable
import com.facebook.fresco.vito.listener.ImageListener
import com.facebook.imagepipeline.image.ImageInfo

/** Base [ImageListener] and progress drawable for [ReactVitoImageView] image loads. */
internal open class ReactImageDownloadListener : ForwardingDrawable(NopDrawable), ImageListener {

  open fun onProgressChange(loaded: Int, total: Int): Unit = Unit

  override fun onLevelChange(level: Int): Boolean {
    onProgressChange(level, MAX_LEVEL)
    return super.onLevelChange(level)
  }

  override fun onSubmit(id: Long, callerContext: Any?): Unit = Unit

  override fun onPlaceholderSet(id: Long, placeholder: Drawable?): Unit = Unit

  override fun onFinalImageSet(
      id: Long,
      imageOrigin: Int,
      imageInfo: ImageInfo?,
      drawable: Drawable?,
  ): Unit = Unit

  override fun onIntermediateImageSet(id: Long, imageInfo: ImageInfo?): Unit = Unit

  override fun onIntermediateImageFailed(id: Long, throwable: Throwable?): Unit = Unit

  override fun onFailure(id: Long, error: Drawable?, throwable: Throwable?): Unit = Unit

  override fun onRelease(id: Long): Unit = Unit

  override fun onImageDrawn(
      id: String,
      imageInfo: ImageInfo,
      dimensionsInfo: DimensionsInfo,
  ): Unit = Unit

  companion object {
    private const val MAX_LEVEL: Int = 10_000

    internal val MISSING_IMAGE_LOAD_FAILURE: Throwable =
        Throwable("Image load failure: null throwable")
  }
}
