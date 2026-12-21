/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.fresco

import android.net.Uri
import com.facebook.common.util.UriUtil
import com.facebook.fresco.ui.common.ImageLoadStatus
import com.facebook.fresco.ui.common.ImagePerfData
import com.facebook.fresco.ui.common.ImagePerfDataListener
import com.facebook.fresco.ui.common.VisibilityState
import com.facebook.imagepipeline.listener.BaseRequestListener2
import com.facebook.imagepipeline.producers.DiskCacheReadProducer
import com.facebook.imagepipeline.producers.NetworkFetchProducer
import com.facebook.imagepipeline.producers.PartialDiskCacheProducer
import com.facebook.imagepipeline.producers.ProducerContext
import com.facebook.react.modules.network.InspectorNetworkInterceptor

/**
 * Reports network images that Fresco serves from its memory or disk caches, which make no call on
 * the OkHttp client that [interceptor] reports.
 */
internal class InspectorNetworkCacheListener(val interceptor: InspectorNetworkInterceptor) :
    BaseRequestListener2(), ImagePerfDataListener {
  override fun onUltimateProducerReached(
      producerContext: ProducerContext,
      producerName: String,
      successful: Boolean,
  ) {
    if (successful && producerName != NetworkFetchProducer.PRODUCER_NAME) {
      reportServedFromCache(
          producerContext.imageRequest.sourceUri,
          fromDiskCache = producerName in DISK_CACHE_PRODUCER_NAMES,
      )
    }
  }

  override fun onImageLoadStatusUpdated(
      imagePerfData: ImagePerfData,
      imageLoadStatus: ImageLoadStatus,
  ) {
    val extras = imagePerfData.extraData
    val takesCachedBitmapWithoutRequest = extras?.datasourceExtras == null
    if (imageLoadStatus == ImageLoadStatus.REQUESTED && takesCachedBitmapWithoutRequest) {
      reportServedFromCache(extras?.mainUri, fromDiskCache = false)
    }
  }

  override fun onImageVisibilityUpdated(
      imagePerfData: ImagePerfData,
      visibilityState: VisibilityState,
  ): Unit = Unit

  private fun reportServedFromCache(sourceUri: Uri?, fromDiskCache: Boolean) {
    if (UriUtil.isNetworkUri(sourceUri)) {
      interceptor.reportServedFromCache(sourceUri.toString(), fromDiskCache)
    }
  }
}

private val DISK_CACHE_PRODUCER_NAMES =
    setOf(DiskCacheReadProducer.PRODUCER_NAME, PartialDiskCacheProducer.PRODUCER_NAME)
