/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION", "DEPRECATION_ERROR") // Conflicting okhttp versions
@file:OptIn(UnstableReactNativeAPI::class)

package com.facebook.react.modules.network

import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.testutils.shadows.ShadowInspectorNetworkReporter
import com.facebook.testutils.shadows.ShadowSoLoader
import java.io.IOException
import okhttp3.Call
import okhttp3.Interceptor
import okhttp3.MediaType
import okhttp3.Protocol
import okhttp3.Request
import okhttp3.Response
import okhttp3.ResponseBody
import org.assertj.core.api.Assertions.assertThat
import org.assertj.core.api.Assertions.assertThatThrownBy
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.MockedStatic
import org.mockito.Mockito.mockStatic
import org.mockito.kotlin.any
import org.mockito.kotlin.anyOrNull
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.eq
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.times
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@Config(shadows = [ShadowSoLoader::class, ShadowInspectorNetworkReporter::class])
@RunWith(RobolectricTestRunner::class)
class InspectorNetworkInterceptorTest {
  private val url = "https://www.facebook.com/image.png"
  private val request = Request.Builder().url(url).header("Accept", "image/*").build()
  private val responseBytes = byteArrayOf(1, 2, 3)

  private lateinit var reporter: MockedStatic<InspectorNetworkReporter>
  private lateinit var call: Call
  private lateinit var chain: Interceptor.Chain

  @Before
  fun setUp() {
    reporter = mockStatic(InspectorNetworkReporter::class.java)
    call = mock()
    chain = mock()
    whenever(chain.request()).thenReturn(request)
    whenever(chain.call()).thenReturn(call)
  }

  @After
  fun tearDown() {
    reporter.close()
  }

  private fun respondWith(code: Int) {
    whenever(chain.proceed(any()))
        .thenReturn(
            Response.Builder()
                .request(request)
                .protocol(Protocol.HTTP_1_1)
                .code(code)
                .message("")
                .header("Content-Type", "image/png")
                .body(ResponseBody.create(MediaType.parse("image/png"), responseBytes))
                .build()
        )
  }

  private fun reportedRequestId(): String {
    val requestId = argumentCaptor<String>()
    reporter.verify {
      InspectorNetworkReporter.reportRequestStart(
          requestId.capture(),
          eq(url),
          eq("GET"),
          eq(mapOf("Accept" to "image/*")),
          eq(""),
          eq(0L),
      )
    }
    return requestId.firstValue
  }

  private fun servedFromCacheRequestId(): String {
    val requestId = argumentCaptor<String>()
    reporter.verify { InspectorNetworkReporter.reportServedFromCache(requestId.capture()) }
    return requestId.firstValue
  }

  @Test
  fun testReportsRequestLifecycle() {
    respondWith(200)

    val response = InspectorNetworkInterceptor().intercept(chain)
    val responseBody: ResponseBody? = response.body()
    assertThat(responseBody?.bytes()).isEqualTo(responseBytes)

    val requestId = reportedRequestId()
    reporter.verify {
      InspectorNetworkReporter.reportConnectionTiming(requestId, mapOf("Accept" to "image/*"))
    }
    reporter.verify {
      InspectorNetworkReporter.reportResponseStart(
          requestId,
          url,
          200,
          mapOf("Content-Type" to "image/png"),
          3L,
      )
    }
    reporter.verify { InspectorNetworkReporter.reportResponseEnd(requestId, 3L) }
    reporter.verify({ InspectorNetworkReporter.reportRequestFailed(any(), any()) }, never())
  }

  @Test
  fun testReportsDataAndBodyPreviewWithDebugger() {
    reporter.`when`<Boolean> { InspectorNetworkReporter.isDebuggingEnabled() }.thenReturn(true)
    respondWith(200)

    val responseBody: ResponseBody? = InspectorNetworkInterceptor().intercept(chain).body()
    responseBody?.bytes()

    val requestId = reportedRequestId()
    reporter.verify { InspectorNetworkReporter.reportDataReceivedImpl(requestId, 3) }
    reporter.verify { InspectorNetworkReporter.maybeStoreResponseBody(requestId, "AQID", true) }
  }

  @Test
  fun testDoesNotBufferBodyWithoutDebugger() {
    respondWith(200)

    val responseBody: ResponseBody? = InspectorNetworkInterceptor().intercept(chain).body()
    responseBody?.bytes()

    reporter.verify({ InspectorNetworkReporter.reportDataReceivedImpl(any(), any()) }, never())
    reporter.verify(
        { InspectorNetworkReporter.maybeStoreResponseBody(any(), any(), any()) },
        never(),
    )
  }

  @Test
  fun testReportsResponseEndOnceWhenBodyIsClosedUnread() {
    respondWith(404)

    val responseBody: ResponseBody? = InspectorNetworkInterceptor().intercept(chain).body()
    responseBody?.close()
    responseBody?.close()

    val requestId = reportedRequestId()
    reporter.verify {
      InspectorNetworkReporter.reportResponseStart(eq(requestId), any(), eq(404), any(), any())
    }
    reporter.verify({ InspectorNetworkReporter.reportResponseEnd(requestId, 0L) }, times(1))
  }

  @Test
  fun testReportsRequestFailure() {
    whenever(chain.proceed(any())).thenThrow(IOException("Failed to connect"))

    assertThatThrownBy { InspectorNetworkInterceptor().intercept(chain) }
        .isInstanceOf(IOException::class.java)

    val requestId = reportedRequestId()
    reporter.verify { InspectorNetworkReporter.reportRequestFailed(requestId, false) }
    reporter.verify(
        { InspectorNetworkReporter.reportResponseStart(any(), any(), any(), any(), anyOrNull()) },
        never(),
    )
  }

  @Test
  fun testReportsCancellationBeforeResponse() {
    whenever(call.isCanceled()).thenReturn(true)
    whenever(chain.proceed(any())).thenThrow(IOException("Canceled"))

    assertThatThrownBy { InspectorNetworkInterceptor().intercept(chain) }
        .isInstanceOf(IOException::class.java)

    val requestId = reportedRequestId()
    reporter.verify { InspectorNetworkReporter.reportRequestFailed(requestId, true) }
  }

  @Test
  fun testReportsCancellationWhileReadingBody() {
    respondWith(200)

    val responseBody: ResponseBody? = InspectorNetworkInterceptor().intercept(chain).body()
    whenever(call.isCanceled()).thenReturn(true)
    responseBody?.close()

    val requestId = reportedRequestId()
    reporter.verify { InspectorNetworkReporter.reportRequestFailed(requestId, true) }
    reporter.verify({ InspectorNetworkReporter.reportResponseEnd(any(), any()) }, never())
  }

  @Test
  fun testReportsServedFromCacheWithLastResponse() {
    respondWith(200)
    val interceptor = InspectorNetworkInterceptor()
    val responseBody: ResponseBody? = interceptor.intercept(chain).body()
    responseBody?.close()

    interceptor.startSession()
    interceptor.reportServedFromCache(url, false)

    val requestId = servedFromCacheRequestId()
    reporter.verify {
      InspectorNetworkReporter.reportRequestStart(requestId, url, "GET", emptyMap(), "", 0L)
    }
    reporter.verify {
      InspectorNetworkReporter.reportResponseStart(
          requestId,
          url,
          200,
          mapOf("Content-Type" to "image/png"),
          0L,
          false,
      )
    }
    reporter.verify { InspectorNetworkReporter.reportResponseEnd(requestId, 0L) }
  }

  @Test
  fun testReportsServedFromCacheWithoutLastResponse() {
    InspectorNetworkInterceptor().reportServedFromCache(url, false)

    val requestId = servedFromCacheRequestId()
    reporter.verify {
      InspectorNetworkReporter.reportResponseStart(requestId, url, 200, emptyMap(), 0L, false)
    }
    reporter.verify { InspectorNetworkReporter.reportResponseEnd(requestId, 0L) }
  }

  @Test
  fun testReportsServedFromDiskCache() {
    InspectorNetworkInterceptor().reportServedFromCache(url, true)

    reporter.verify({ InspectorNetworkReporter.reportServedFromCache(any()) }, never())
    reporter.verify {
      InspectorNetworkReporter.reportResponseStart(any(), eq(url), eq(200), any(), eq(0L), eq(true))
    }
  }

  @Test
  fun testDoesNotReportServedFromCacheAfterCallInSession() {
    respondWith(200)
    val interceptor = InspectorNetworkInterceptor()
    val responseBody: ResponseBody? = interceptor.intercept(chain).body()
    responseBody?.close()

    interceptor.reportServedFromCache(url, false)

    reporter.verify({ InspectorNetworkReporter.reportServedFromCache(any()) }, never())
  }

  @Test
  fun testReportsServedFromCacheOncePerSession() {
    val interceptor = InspectorNetworkInterceptor()

    interceptor.reportServedFromCache(url, false)
    interceptor.reportServedFromCache(url, false)
    reporter.verify({ InspectorNetworkReporter.reportServedFromCache(any()) }, times(1))

    interceptor.startSession()
    interceptor.reportServedFromCache(url, false)
    reporter.verify({ InspectorNetworkReporter.reportServedFromCache(any()) }, times(2))
  }
}
