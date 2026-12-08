/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.fresco

import android.os.SystemClock
import com.facebook.imagepipeline.backends.okhttp3.OkHttpNetworkFetcher
import com.facebook.imagepipeline.producers.BaseProducerContextCallbacks
import com.facebook.imagepipeline.producers.NetworkFetcher
import com.facebook.react.bridge.ReadableMap
import java.io.InputStream
import java.util.concurrent.TimeUnit
import okhttp3.CacheControl
import okhttp3.Headers
import okhttp3.OkHttpClient
import okhttp3.Request

/**
 * Fetches network images with OkHttp, adding the request's headers and cache control.
 *
 * @param maxRequestsPerHost the image client's limit of downloads at once per host. Above OkHttp's
 *   default of 5, each host starts at 5 and gets this limit while its images are small (see
 *   [ImageRequestLimiter]).
 */
internal class ReactOkHttpNetworkFetcher(
    okHttpClient: OkHttpClient,
    maxRequestsPerHost: Int = ImageRequestLimiter.DEFAULT_REQUESTS_PER_HOST,
) : OkHttpNetworkFetcher(okHttpClient) {
  private val limiter: ImageRequestLimiter? =
      if (maxRequestsPerHost > ImageRequestLimiter.DEFAULT_REQUESTS_PER_HOST) {
        ImageRequestLimiter(ImageRequestLimiter.DEFAULT_REQUESTS_PER_HOST, maxRequestsPerHost)
      } else {
        null
      }

  private fun getHeaders(readableMap: ReadableMap?): Map<String, String>? {
    if (readableMap == null) {
      return null
    }
    val iterator = readableMap.keySetIterator()
    val map: MutableMap<String, String> = HashMap()
    while (iterator.hasNextKey()) {
      val key = iterator.nextKey()
      readableMap.getString(key)?.let { map[key] = it }
    }
    return map
  }

  override fun fetch(fetchState: OkHttpNetworkFetchState, callback: NetworkFetcher.Callback) {
    fetchState.submitTime = SystemClock.elapsedRealtime()
    val uri = fetchState.uri
    var requestHeaders: Map<String, String>? = null
    val cacheControlBuilder = CacheControl.Builder()
    if (fetchState.context.imageRequest is ReactNetworkImageRequest) {
      val networkImageRequest = fetchState.context.imageRequest as ReactNetworkImageRequest
      requestHeaders = getHeaders(networkImageRequest.headers)
      when (networkImageRequest.cacheControl) {
        ImageCacheControl.RELOAD -> {
          cacheControlBuilder.noStore().noCache()
        }
        ImageCacheControl.FORCE_CACHE -> {
          cacheControlBuilder.maxStale(Integer.MAX_VALUE, TimeUnit.SECONDS)
        }
        ImageCacheControl.ONLY_IF_CACHED -> {
          cacheControlBuilder.onlyIfCached().maxStale(Integer.MAX_VALUE, TimeUnit.SECONDS)
        }
        ImageCacheControl.DEFAULT -> {
          cacheControlBuilder.noStore()
        }
      }
    } else {
      cacheControlBuilder.noStore()
    }

    @Suppress("DEPRECATION_ERROR") // Conflicting okhttp versions
    val headers = Headers.of(requestHeaders ?: emptyMap())

    val request =
        Request.Builder()
            .headers(headers)
            .cacheControl(cacheControlBuilder.build())
            .url(uri.toString())
            .get()
            .build()
    val limiter = limiter
    if (limiter == null) {
      fetchWithRequest(fetchState, callback, request)
      return
    }
    val ticket =
        limiter.submit(uri.host.orEmpty().lowercase()) { ticket ->
          try {
            fetchWithRequest(fetchState, LimitedCallback(callback, ticket), request)
          } catch (e: Exception) {
            ticket.finish()
            callback.onFailure(e)
          }
        }
    fetchState.context.addCallbacks(
        object : BaseProducerContextCallbacks() {
          override fun onCancellationRequested() {
            if (ticket.cancelIfQueued()) {
              callback.onCancellation()
            }
          }
        }
    )
  }

  /** Reports a download's size to its host's limit and frees its slot when it ends. */
  private class LimitedCallback(
      private val callback: NetworkFetcher.Callback,
      private val ticket: ImageRequestLimiter.Ticket,
  ) : NetworkFetcher.Callback {
    override fun onResponse(response: InputStream, responseLength: Int) {
      // Fresco passes 0 when the length is unknown.
      ticket.onResponse(responseLength.toLong())
      try {
        callback.onResponse(response, responseLength)
      } finally {
        ticket.finish()
      }
    }

    override fun onFailure(throwable: Throwable) {
      try {
        callback.onFailure(throwable)
      } finally {
        ticket.finish()
      }
    }

    override fun onCancellation() {
      try {
        callback.onCancellation()
      } finally {
        ticket.finish()
      }
    }
  }
}
