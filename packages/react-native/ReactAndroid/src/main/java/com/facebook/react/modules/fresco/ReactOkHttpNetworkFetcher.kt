/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.fresco

import android.os.SystemClock
import com.facebook.imagepipeline.backends.okhttp3.OkHttpNetworkFetcher
import com.facebook.imagepipeline.producers.NetworkFetcher
import com.facebook.react.bridge.ReadableMap
import java.util.concurrent.TimeUnit
import okhttp3.CacheControl
import okhttp3.Headers
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.RequestBody

internal class ReactOkHttpNetworkFetcher(okHttpClient: OkHttpClient) :
    OkHttpNetworkFetcher(okHttpClient) {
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

    val imageRequest = fetchState.context.imageRequest as? ReactNetworkImageRequest
    val method = imageRequest?.method ?: "GET"
    val body =
        imageRequest?.body
            ?: if (method in setOf("POST", "PUT", "PATCH", "PROPPATCH", "REPORT")) "" else null
    // Fresco partitions private responses. A separate HTTP cache can key solely on the URL.
    if (imageRequest?.customCacheKey != null) cacheControlBuilder.noCache().noStore()
    val request =
        try {
          @Suppress("DEPRECATION_ERROR")
          Request.Builder()
              .headers(headers)
              .cacheControl(cacheControlBuilder.build())
              .url(uri.toString())
              .method(
                  method,
                  body?.let { RequestBody.create(null, it.toByteArray(Charsets.UTF_8)) },
              )
              .build()
        } catch (error: IllegalArgumentException) {
          callback.onFailure(error)
          return
        }
    fetchWithRequest(fetchState, callback, request)
  }
}
