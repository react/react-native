/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image

import android.net.Uri
import com.facebook.imagepipeline.core.ImagePipeline
import com.facebook.imagepipeline.core.ImagePipelineFactory
import com.facebook.react.modules.fresco.ImageCacheControl
import com.facebook.react.views.imagehelper.ImageSource
import com.facebook.react.views.imagehelper.MultiSourceHelper
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.any
import org.mockito.kotlin.mock
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment

@RunWith(RobolectricTestRunner::class)
class MultiSourceHelperTest {

  @Test
  fun diskCacheProbeCandidatesAreOrderedByPrecision() {
    val best = imageSource("best", 100.0)
    val closest = imageSource("closest", 90.0)
    val smaller = imageSource("smaller", 50.0)

    val result =
        MultiSourceHelper.findDiskCacheProbeSources(
            width = 100,
            height = 100,
            sources = listOf(smaller, closest, best),
            multiplier = 1.0,
            best = best,
            bestCached = null,
        )

    assertThat(result).containsExactly(closest, smaller)
  }

  @Test
  fun diskCacheProbeCandidatesSkipReloadSources() {
    val best = imageSource("best", 100.0)
    val reload = imageSource("reload", 90.0, ImageCacheControl.RELOAD)
    val smaller = imageSource("smaller", 50.0)

    val result =
        MultiSourceHelper.findDiskCacheProbeSources(
            width = 100,
            height = 100,
            sources = listOf(smaller, reload, best),
            multiplier = 1.0,
            best = best,
            bestCached = null,
        )

    assertThat(result).containsExactly(smaller)
  }

  @Test
  fun diskCacheProbeCandidatesTryMemoryCandidateAfterMorePreciseSources() {
    val best = imageSource("best", 100.0)
    val probeCandidate = imageSource("disk", 90.0)
    val memoryCandidate = imageSource("memory", 20.0)

    val result =
        MultiSourceHelper.findDiskCacheProbeSources(
            width = 100,
            height = 100,
            sources = listOf(memoryCandidate, probeCandidate, best),
            multiplier = 1.0,
            best = best,
            bestCached = memoryCandidate,
        )

    assertThat(result).containsExactly(probeCandidate, memoryCandidate)
  }

  @Test
  fun diskCacheProbeCandidatesAreEmptyWithoutAlternateSource() {
    val best = imageSource("best", 100.0)

    val result =
        MultiSourceHelper.findDiskCacheProbeSources(
            width = 100,
            height = 100,
            sources = listOf(best),
            multiplier = 1.0,
            best = best,
            bestCached = null,
        )

    assertThat(result).isEmpty()
  }

  @Test
  fun getBestSourceForSizeUsesDirectImagePipelineOverride() {
    val best = imageSource("best", 100.0)
    val cached = imageSource("cached", 50.0)
    val pipeline = mock<ImagePipeline>()
    whenever(pipeline.isInBitmapMemoryCache(any<Uri>())).thenReturn(false)
    whenever(pipeline.isInBitmapMemoryCache(cached.uri)).thenReturn(true)
    whenever(pipeline.isInDiskCacheSync(any<Uri>())).thenReturn(false)

    ImagePipelineFactory.initialize(pipeline)
    try {
      assertThat(ImagePipelineFactory.hasBeenInitialized()).isFalse()

      val result = MultiSourceHelper.getBestSourceForSize(100, 100, listOf(cached, best))

      assertThat(result.bestResult).isEqualTo(best)
      assertThat(result.bestResultInCache).isEqualTo(cached)
    } finally {
      ImagePipelineFactory.shutDown()
    }
  }

  private fun imageSource(
      name: String,
      side: Double,
      cacheControl: ImageCacheControl = ImageCacheControl.DEFAULT,
  ): ImageSource =
      ImageSource(
          RuntimeEnvironment.getApplication(),
          "https://example.com/$name.png",
          side,
          side,
          cacheControl,
      )
}
