/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image

import com.facebook.imagepipeline.cache.DefaultCacheKeyFactory
import com.facebook.imagepipeline.request.ImageRequest
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment

@RunWith(RobolectricTestRunner::class)
class ReactImageRequestsTest {
  private val context = RuntimeEnvironment.getApplication()
  private val url = "https://example.org/image"

  @Test
  fun cacheOnlyUsesSameRepresentationAsFetchAndIsolatesOtherHeaders() {
    fun request(headers: JavaOnlyMap?, cache: String): ImageRequest {
      val raw = JavaOnlyMap.of("uri", url, "headers", headers, "cache", cache)
      return checkNotNull(ReactImageRequests.forScene(context, JavaOnlyArray.of(raw), 16, 16))
    }
    val first = request(JavaOnlyMap.of("Authorization", "A", "Accept", "image/png"), "default")
    val cached =
        request(JavaOnlyMap.of("Accept", "image/png", "Authorization", "A"), "only-if-cached")
    val other = request(JavaOnlyMap.of("Authorization", "B", "Accept", "image/png"), "default")
    val anonymous = request(null, "default")
    val factory = DefaultCacheKeyFactory.getInstance()
    assertThat(cached.lowestPermittedRequestLevel).isEqualTo(ImageRequest.RequestLevel.DISK_CACHE)
    assertThat(first.sourceUri.toString()).isEqualTo(url)
    assertThat(anonymous.customCacheKey).isNull()
    fun encoded(request: ImageRequest) = factory.getEncodedCacheKey(request, null)
    fun decoded(request: ImageRequest) = factory.getBitmapCacheKey(request, null)
    assertThat(encoded(cached)).isEqualTo(encoded(first))
    assertThat(decoded(cached)).isEqualTo(decoded(first))
    for (request in listOf(other, anonymous)) {
      assertThat(encoded(request)).isNotEqualTo(encoded(first))
      assertThat(decoded(request)).isNotEqualTo(decoded(first))
    }
  }

  @Test
  fun selectsCandidateByPhysicalSizeAfterLayout() {
    val sources =
        JavaOnlyArray.of(
            JavaOnlyMap.of("uri", "$url/small", "width", 32.0, "height", 32.0),
            JavaOnlyMap.of("uri", "$url/large", "width", 96.0, "height", 96.0),
        )
    assertThat(ReactImageRequests.forScene(context, sources, 0, 0)).isNull()
    assertThat(ReactImageRequests.forScene(context, sources, 40, 40)?.sourceUri.toString())
        .isEqualTo("$url/small")
    assertThat(ReactImageRequests.forScene(context, sources, 90, 90)?.sourceUri.toString())
        .isEqualTo("$url/large")
  }
}
