/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.fresco

import android.net.Uri
import com.facebook.fresco.ui.common.ControllerListener2
import com.facebook.fresco.ui.common.ImageLoadStatus
import com.facebook.fresco.ui.common.ImagePerfData
import com.facebook.imagepipeline.producers.BitmapMemoryCacheGetProducer
import com.facebook.imagepipeline.producers.DiskCacheReadProducer
import com.facebook.imagepipeline.producers.LocalFileFetchProducer
import com.facebook.imagepipeline.producers.NetworkFetchProducer
import com.facebook.imagepipeline.producers.ProducerContext
import com.facebook.imagepipeline.request.ImageRequest
import com.facebook.react.modules.network.InspectorNetworkInterceptor
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.any
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)
class InspectorNetworkCacheListenerTest {
  private val url = "https://www.facebook.com/image.png"

  private lateinit var interceptor: InspectorNetworkInterceptor
  private lateinit var listener: InspectorNetworkCacheListener

  @Before
  fun setUp() {
    interceptor = mock()
    listener = InspectorNetworkCacheListener(interceptor)
  }

  private fun imageRequest(uri: String): ImageRequest {
    val imageRequest = mock<ImageRequest>()
    whenever(imageRequest.sourceUri).thenReturn(Uri.parse(uri))
    return imageRequest
  }

  private fun producerContext(uri: String): ProducerContext {
    val imageRequest = imageRequest(uri)
    val producerContext = mock<ProducerContext>()
    whenever(producerContext.imageRequest).thenReturn(imageRequest)
    return producerContext
  }

  private fun imagePerfData(uri: String, datasourceExtras: Map<String, Any>?): ImagePerfData {
    val extras = ControllerListener2.Extras()
    extras.datasourceExtras = datasourceExtras
    extras.mainUri = Uri.parse(uri)
    val imagePerfData = mock<ImagePerfData>()
    whenever(imagePerfData.extraData).thenReturn(extras)
    return imagePerfData
  }

  @Test
  fun testReportsMemoryCacheHit() {
    listener.onUltimateProducerReached(
        producerContext(url),
        BitmapMemoryCacheGetProducer.PRODUCER_NAME,
        true,
    )

    verify(interceptor).reportServedFromCache(url, false)
  }

  @Test
  fun testReportsDiskCacheHit() {
    listener.onUltimateProducerReached(
        producerContext(url),
        DiskCacheReadProducer.PRODUCER_NAME,
        true,
    )

    verify(interceptor).reportServedFromCache(url, true)
  }

  @Test
  fun testDoesNotReportNetworkFetch() {
    listener.onUltimateProducerReached(
        producerContext(url),
        NetworkFetchProducer.PRODUCER_NAME,
        true,
    )

    verify(interceptor, never()).reportServedFromCache(any(), any())
  }

  @Test
  fun testDoesNotReportCacheMiss() {
    listener.onUltimateProducerReached(
        producerContext(url),
        BitmapMemoryCacheGetProducer.PRODUCER_NAME,
        false,
    )

    verify(interceptor, never()).reportServedFromCache(any(), any())
  }

  @Test
  fun testDoesNotReportLocalImage() {
    listener.onUltimateProducerReached(
        producerContext("file:///image.png"),
        LocalFileFetchProducer.PRODUCER_NAME,
        true,
    )

    verify(interceptor, never()).reportServedFromCache(any(), any())
  }

  @Test
  fun testReportsBitmapTakenWithoutRequest() {
    listener.onImageLoadStatusUpdated(imagePerfData(url, null), ImageLoadStatus.REQUESTED)

    verify(interceptor).reportServedFromCache(url, false)
  }

  @Test
  fun testDoesNotReportBitmapLoadedByRequest() {
    listener.onImageLoadStatusUpdated(
        imagePerfData(url, mapOf("uri_source" to url)),
        ImageLoadStatus.REQUESTED,
    )

    verify(interceptor, never()).reportServedFromCache(any(), any())
  }

  @Test
  fun testDoesNotReportBitmapTwice() {
    listener.onImageLoadStatusUpdated(imagePerfData(url, null), ImageLoadStatus.SUCCESS)

    verify(interceptor, never()).reportServedFromCache(any(), any())
  }
}
