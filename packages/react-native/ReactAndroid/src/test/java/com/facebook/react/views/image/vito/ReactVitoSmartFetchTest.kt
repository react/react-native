/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import android.content.res.Resources
import android.graphics.Rect
import android.net.Uri
import com.facebook.fresco.urimod.SmartFetchStrategy
import com.facebook.fresco.vito.core.VitoImagePipeline
import com.facebook.fresco.vito.core.VitoImageRequest
import com.facebook.fresco.vito.options.ImageOptions
import com.facebook.fresco.vito.provider.FrescoVitoProvider
import com.facebook.fresco.vito.source.SmartFetchOptIn
import com.facebook.fresco.vito.source.SmartImageSource
import com.facebook.react.modules.fresco.ImageCacheControl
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
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment

@RunWith(RobolectricTestRunner::class)
class ReactVitoSmartFetchTest {
  private lateinit var resources: Resources
  private lateinit var imagePipeline: VitoImagePipeline
  private lateinit var frescoVitoProvider: MockedStatic<FrescoVitoProvider>

  @Before
  fun setUp() {
    resources = RuntimeEnvironment.getApplication().resources
    imagePipeline = mock()
    frescoVitoProvider = mockStatic(FrescoVitoProvider::class.java)
    frescoVitoProvider
        .`when`<VitoImagePipeline> { FrescoVitoProvider.getImagePipeline() }
        .thenReturn(imagePipeline)
  }

  @After
  fun tearDown() {
    frescoVitoProvider.close()
  }

  @Test
  fun testEligibilityRequiresMarketplaceTagAndNetworkUri() {
    assertThat(
            ReactVitoSmartFetch.isEligible(
                HOME_SMART_FETCH_SURFACE,
                SUPPORTED_ANALYTIC_TAGS,
                ImageCacheControl.DEFAULT,
                Uri.parse("https://example.com/image.jpg"),
                100,
                100,
            ),
        )
        .isTrue()
    assertThat(
            ReactVitoSmartFetch.isEligible(
                "marketplace_home_feed_image_feed_product_image",
                SUPPORTED_ANALYTIC_TAGS,
                ImageCacheControl.DEFAULT,
                Uri.parse("https://example.com/image.jpg"),
                100,
                100,
            ),
        )
        .isFalse()
    assertThat(
            ReactVitoSmartFetch.isEligible(
                "unrelated_product",
                SUPPORTED_ANALYTIC_TAGS,
                ImageCacheControl.DEFAULT,
                Uri.parse("https://example.com/image.jpg"),
                100,
                100,
            ),
        )
        .isFalse()
    assertThat(
            ReactVitoSmartFetch.isEligible(
                HOME_SMART_FETCH_SURFACE,
                SUPPORTED_ANALYTIC_TAGS,
                ImageCacheControl.DEFAULT,
                Uri.parse("res://drawable/icon"),
                100,
                100,
            ),
        )
        .isFalse()
  }

  @Test
  fun testEligibilityRejectsNonDefaultCacheAndSubMinimumViewport() {
    assertThat(
            ReactVitoSmartFetch.isEligible(
                HOME_SMART_FETCH_SURFACE,
                SUPPORTED_ANALYTIC_TAGS,
                ImageCacheControl.RELOAD,
                Uri.parse("https://example.com/image.jpg"),
                100,
                100,
            ),
        )
        .isFalse()
    assertThat(
            ReactVitoSmartFetch.isEligible(
                HOME_SMART_FETCH_SURFACE,
                SUPPORTED_ANALYTIC_TAGS,
                ImageCacheControl.DEFAULT,
                Uri.parse("https://example.com/image.jpg"),
                9,
                100,
            ),
        )
        .isFalse()
  }

  @Test
  fun testSmartFetchBuildsNoFallbackRequestWithDefaultStrategy() {
    val finalRequest = mock<VitoImageRequest>()
    val imageOptions = mock<ImageOptions>()
    val viewport = Rect(0, 0, 100, 100)
    val callerContext = Any()
    whenever(
            imagePipeline.createImageRequest(
                eq(resources),
                any<SmartImageSource>(),
                eq(imageOptions),
                eq(false),
                eq(viewport),
                eq(callerContext),
                anyOrNull(),
                anyOrNull(),
            ),
        )
        .thenReturn(finalRequest)

    val request =
        ReactVitoSmartFetch.createImageRequest(
            resources,
            Uri.parse("https://example.com/image.jpg"),
            imageOptions,
            viewport,
            callerContext,
        )

    assertThat(request).isSameAs(finalRequest)
    verify(imagePipeline, never()).determineFetchStrategy(any(), anyOrNull(), anyOrNull())
    val sourceCaptor = argumentCaptor<SmartImageSource>()
    verify(imagePipeline)
        .createImageRequest(
            eq(resources),
            sourceCaptor.capture(),
            eq(imageOptions),
            eq(false),
            eq(viewport),
            eq(callerContext),
            anyOrNull(),
            eq(SmartFetchStrategy.DEFAULT),
        )
    assertThat(sourceCaptor.firstValue.smartFetchOptIn)
        .isEqualTo(SmartFetchOptIn.ENABLED_NO_FALLBACK)
  }

  @Test
  fun testSmartFetchFailurePropagatesToRenderFallback() {
    val imageOptions = mock<ImageOptions>()
    whenever(
            imagePipeline.createImageRequest(
                eq(resources),
                any<SmartImageSource>(),
                eq(imageOptions),
                eq(false),
                any(),
                anyOrNull(),
                anyOrNull(),
                eq(SmartFetchStrategy.DEFAULT),
            ),
        )
        .thenThrow(IllegalStateException("test"))

    assertThatThrownBy {
          ReactVitoSmartFetch.createImageRequest(
              resources,
              Uri.parse("https://example.com/image.jpg"),
              imageOptions,
              Rect(0, 0, 100, 100),
              null,
          )
        }
        .isInstanceOf(IllegalStateException::class.java)
  }

  private companion object {
    private const val HOME_SMART_FETCH_SURFACE = "marketplace_home_feed_image"
    private val SUPPORTED_ANALYTIC_TAGS = setOf(HOME_SMART_FETCH_SURFACE)
  }
}
