/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.fresco

import android.util.Base64
import com.facebook.imagepipeline.request.ImageRequest
import com.facebook.imagepipeline.request.ImageRequestBuilder
import com.facebook.react.bridge.ReadableMap
import java.nio.ByteBuffer
import java.security.MessageDigest

/** Extended ImageRequest with request headers */
public class ReactNetworkImageRequest
private constructor(
    builder: ImageRequestBuilder,
    /** Headers for the request */
    internal val headers: ReadableMap?,
    internal val cacheControl: ImageCacheControl,
) : ImageRequest(builder) {
  internal var method: String = "GET"
    private set
  internal var body: String? = null
    private set

  public companion object {
    @JvmStatic
    @JvmOverloads
    public fun fromBuilderWithHeaders(
        builder: ImageRequestBuilder,
        headers: ReadableMap?,
        cacheControl: ImageCacheControl = ImageCacheControl.DEFAULT,
    ): ReactNetworkImageRequest {
      return create(builder, headers, cacheControl, "GET", null)
    }

    internal fun create(
        builder: ImageRequestBuilder,
        headers: ReadableMap?,
        cacheControl: ImageCacheControl,
        method: String,
        body: String?,
    ): ReactNetworkImageRequest {
      if (headers?.keySetIterator()?.hasNextKey() == true || method != "GET" || body != null) {
        // Fresco uses this key for encoded bytes, decoded bitmaps and in-flight multiplexing.
        val digest = MessageDigest.getInstance("SHA-256")
        fun add(value: String) {
          val bytes = value.toByteArray(Charsets.UTF_8)
          digest.update(ByteBuffer.allocate(4).putInt(bytes.size).array())
          digest.update(bytes)
        }
        add(builder.sourceUri.toString())
        add(method)
        add(body.orEmpty())
        val names =
            headers?.entryIterator?.asSequence()?.map { it.key }?.sorted()?.toList().orEmpty()
        for (name in names) {
          add(name)
          add(headers?.getString(name).orEmpty())
        }
        builder.setCustomCacheKey(
            "rn-image:" + Base64.encodeToString(digest.digest(), Base64.URL_SAFE or Base64.NO_WRAP)
        )
      }
      return ReactNetworkImageRequest(builder, headers, cacheControl).also {
        it.method = method
        it.body = body
      }
    }
  }
}
