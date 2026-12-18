/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION_ERROR") // Conflicting okhttp versions
@file:OptIn(UnstableReactNativeAPI::class)

package com.facebook.react.modules.network

import android.util.LruCache
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import java.io.IOException
import java.util.Collections
import java.util.UUID
import java.util.concurrent.atomic.AtomicBoolean
import okhttp3.Call
import okhttp3.Interceptor
import okhttp3.MediaType
import okhttp3.Response
import okhttp3.ResponseBody
import okio.Buffer
import okio.BufferedSource
import okio.ForwardingSource
import okio.Okio
import okio.Source

/**
 * Reports every call of an OkHttp client to [InspectorNetworkReporter]. For clients whose calls are
 * made from native code, which have no caller reporting them as [NetworkingModule] does.
 */
internal class InspectorNetworkInterceptor : Interceptor {
  private val responsesByRequestUrl = LruCache<String, ReportedResponse>(MAX_REMEMBERED_RESPONSES)
  private val requestUrlsReportedInSession = Collections.synchronizedSet(HashSet<String>())

  /** Starts a session, in which [reportServedFromCache] reports each URL at most once. */
  fun startSession() {
    requestUrlsReportedInSession.clear()
  }

  /**
   * Reports a request that the client's caller served from its own cache, with no call, as served
   * from cache, unless a request to the URL was reported earlier in the session. Its response is
   * the one last received by a call to the same URL.
   */
  fun reportServedFromCache(requestUrl: String, fromDiskCache: Boolean) {
    if (!requestUrlsReportedInSession.add(requestUrl)) {
      return
    }
    val devToolsRequestId = UUID.randomUUID().toString()
    val response = responsesByRequestUrl.get(requestUrl)
    NetworkEventUtil.onCreateRequest(devToolsRequestId, requestUrl, "GET", emptyMap(), null, 0)
    if (!fromDiskCache) {
      InspectorNetworkReporter.reportServedFromCache(devToolsRequestId)
    }
    InspectorNetworkReporter.reportResponseStart(
        devToolsRequestId,
        requestUrl,
        response?.status ?: 200,
        response?.headers ?: emptyMap(),
        0,
        fromDiskCache,
    )
    InspectorNetworkReporter.reportResponseEnd(devToolsRequestId, 0)
  }

  @Throws(IOException::class)
  override fun intercept(chain: Interceptor.Chain): Response {
    val request = chain.request()
    val devToolsRequestId = UUID.randomUUID().toString()
    requestUrlsReportedInSession.add(request.url().toString())
    NetworkEventUtil.onCreateRequest(
        devToolsRequestId,
        request.url().toString(),
        request.method(),
        NetworkEventUtil.okHttpHeadersToMap(request.headers()),
        NetworkEventUtil.getRequestBodyPreview(request.body()),
        request.body()?.contentLength() ?: 0,
    )

    val response =
        try {
          chain.proceed(request)
        } catch (e: IOException) {
          InspectorNetworkReporter.reportRequestFailed(devToolsRequestId, chain.call().isCanceled())
          throw e
        }

    val responseBody: ResponseBody? = response.body() // Nullable before OkHttp 5
    val responseHeaders = NetworkEventUtil.okHttpHeadersToMap(response.headers())
    responsesByRequestUrl.put(
        request.url().toString(),
        ReportedResponse(response.code(), responseHeaders),
    )
    InspectorNetworkReporter.reportResponseStart(
        devToolsRequestId,
        response.request().url().toString(),
        response.code(),
        responseHeaders,
        responseBody?.contentLength() ?: 0L,
    )
    if (responseBody == null) {
      InspectorNetworkReporter.reportResponseEnd(devToolsRequestId, 0L)
      return response
    }
    return response
        .newBuilder()
        .body(ReportingResponseBody(devToolsRequestId, responseBody, chain.call()))
        .build()
  }
}

private const val MAX_REMEMBERED_RESPONSES = 256

private class ReportedResponse(val status: Int, val headers: Map<String, String>)

private class ReportingResponseBody(
    private val devToolsRequestId: String,
    private val responseBody: ResponseBody,
    private val call: Call,
) : ResponseBody() {
  private val isRequestOpen = AtomicBoolean(true)
  private val bodyPreview: Buffer? =
      if (InspectorNetworkReporter.isDebuggingEnabled()) Buffer() else null
  private var totalBytesRead = 0L
  private val bufferedSource: BufferedSource by lazy {
    Okio.buffer(reportingSource(responseBody.source()))
  }

  override fun contentType(): MediaType? = responseBody.contentType()

  override fun contentLength(): Long = responseBody.contentLength()

  override fun source(): BufferedSource = bufferedSource

  private fun reportingSource(source: Source): Source =
      object : ForwardingSource(source) {
        @Throws(IOException::class)
        override fun read(sink: Buffer, byteCount: Long): Long {
          val bytesRead =
              try {
                super.read(sink, byteCount)
              } catch (e: IOException) {
                reportRequestFailed()
                throw e
              }
          if (bytesRead == -1L) {
            reportResponseEnd()
            return bytesRead
          }
          totalBytesRead += bytesRead
          bodyPreview?.let {
            sink.copyTo(it, sink.size() - bytesRead, bytesRead)
            InspectorNetworkReporter.reportDataReceivedImpl(devToolsRequestId, bytesRead.toInt())
          }
          return bytesRead
        }

        @Throws(IOException::class)
        override fun close() {
          super.close()
          if (call.isCanceled()) {
            reportRequestFailed()
          } else {
            reportResponseEnd()
          }
        }
      }

  private fun reportResponseEnd() {
    if (isRequestOpen.getAndSet(false)) {
      bodyPreview?.let {
        InspectorNetworkReporter.maybeStoreResponseBody(
            devToolsRequestId,
            it.readByteString().base64(),
            true,
        )
      }
      InspectorNetworkReporter.reportResponseEnd(devToolsRequestId, totalBytesRead)
    }
  }

  private fun reportRequestFailed() {
    if (isRequestOpen.getAndSet(false)) {
      InspectorNetworkReporter.reportRequestFailed(devToolsRequestId, call.isCanceled())
    }
  }
}
