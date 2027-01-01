/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import android.content.Context
import android.util.DisplayMetrics
import android.view.View
import com.facebook.common.internal.Supplier
import com.facebook.fresco.vito.core.ImagePipelineUtils
import com.facebook.fresco.vito.core.VitoImagePipeline
import com.facebook.fresco.vito.core.VitoImageRequest
import com.facebook.fresco.vito.core.impl.source.ImagePipelineImageSource
import com.facebook.fresco.vito.listener.ImageListener
import com.facebook.fresco.vito.options.ImageOptions
import com.facebook.fresco.vito.provider.FrescoVitoProvider
import com.facebook.fresco.vito.source.ImageSource
import com.facebook.fresco.vito.source.SmartImageSource
import com.facebook.fresco.vito.view.VitoView
import com.facebook.fresco.vito.view.impl.VitoViewImpl2
import com.facebook.imagepipeline.common.ResizeOptions
import com.facebook.imagepipeline.core.DownsampleMode
import com.facebook.imagepipeline.core.ImagePipeline
import com.facebook.imagepipeline.core.ImagePipelineFactory
import com.facebook.imagepipeline.request.ImageRequest
import com.facebook.imagepipeline.request.ImageRequestBuilder
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.WritableMap
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.modules.fresco.ReactNetworkImageRequest
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.views.image.ImageResizeMethod
import com.facebook.testutils.shadows.ShadowArguments
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.ArgumentCaptor
import org.mockito.MockedStatic
import org.mockito.Mockito.mockStatic
import org.mockito.kotlin.any
import org.mockito.kotlin.anyOrNull
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.atLeastOnce
import org.mockito.kotlin.clearInvocations
import org.mockito.kotlin.isNull
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import org.robolectric.util.ReflectionHelpers

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowArguments::class])
class ReactVitoImageViewTest {

  private lateinit var context: Context
  private lateinit var imageView: ReactVitoImageView
  private lateinit var imageOptions: ImageOptions
  private lateinit var imageOptionsBuilder: ImageOptions.Builder
  private lateinit var vitoImagePipeline: VitoImagePipeline
  private lateinit var vitoViewMockedStatic: MockedStatic<VitoView>
  private lateinit var vitoViewImplMockedStatic: MockedStatic<VitoViewImpl2>
  private lateinit var frescoVitoProviderMockedStatic: MockedStatic<FrescoVitoProvider>
  private lateinit var imagePipelineFactoryMockedStatic: MockedStatic<ImagePipelineFactory>
  private lateinit var displayMetricsHolder: MockedStatic<DisplayMetricsHolder>

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    context = RuntimeEnvironment.getApplication()

    displayMetricsHolder = mockStatic(DisplayMetricsHolder::class.java)
    displayMetricsHolder
        .`when`<DisplayMetrics> { DisplayMetricsHolder.getScreenDisplayMetrics() }
        .thenAnswer { DisplayMetrics().apply { density = 1f } }

    imageOptionsBuilder = mock<ImageOptions.Builder>()
    imageOptions = mock<ImageOptions>()
    whenever(imageOptions.extend()).thenReturn(imageOptionsBuilder)
    whenever(imageOptionsBuilder.build()).thenReturn(imageOptions)

    val imagePipeline = mock<ImagePipeline>()
    whenever(imagePipeline.isInBitmapMemoryCache(any<android.net.Uri>())).thenReturn(false)
    whenever(imagePipeline.isInDiskCacheSync(any<android.net.Uri>())).thenReturn(false)
    imagePipelineFactoryMockedStatic = mockStatic(ImagePipelineFactory::class.java)
    imagePipelineFactoryMockedStatic
        .`when`<ImagePipeline?> { ImagePipelineFactory.getImagePipelineOrNull() }
        .thenReturn(imagePipeline)

    vitoImagePipeline = mock()
    frescoVitoProviderMockedStatic = mockStatic(FrescoVitoProvider::class.java)
    frescoVitoProviderMockedStatic
        .`when`<VitoImagePipeline> { FrescoVitoProvider.getImagePipeline() }
        .thenReturn(vitoImagePipeline)

    // Stub out Vito so its show calls no-op
    vitoViewMockedStatic = mockStatic(VitoView::class.java)
    vitoViewImplMockedStatic = mockStatic(VitoViewImpl2::class.java)
    vitoViewMockedStatic
        .`when`<Unit> {
          VitoView.show(
              any<ImageSource>(),
              any<ImageOptions>(),
              anyOrNull(),
              anyOrNull<ReactImageDownloadListener>(),
              any<View>(),
              anyOrNull(),
              anyOrNull(),
          )
        }
        .thenAnswer { Unit }
    vitoViewImplMockedStatic
        .`when`<Unit> {
          VitoViewImpl2.show(
              any<VitoImageRequest>(),
              anyOrNull(),
              anyOrNull<ReactImageDownloadListener>(),
              anyOrNull(),
              any<View>(),
              anyOrNull(),
              any(),
          )
        }
        .thenAnswer { Unit }

    // Create a view with a size of 100x100
    imageView = ReactVitoImageView(context, null, null, imageOptions)
    imageView.measure(
        View.MeasureSpec.makeMeasureSpec(100, View.MeasureSpec.EXACTLY),
        View.MeasureSpec.makeMeasureSpec(100, View.MeasureSpec.EXACTLY),
    )
    imageView.layout(0, 0, 100, 100)
    clearInvocations(imageOptionsBuilder)
    vitoViewMockedStatic.clearInvocations()
  }

  @After
  fun tearDown() {
    vitoViewImplMockedStatic.close()
    vitoViewMockedStatic.close()
    frescoVitoProviderMockedStatic.close()
    imagePipelineFactoryMockedStatic.close()
    displayMetricsHolder.close()
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun testNeverDirtiedImageOptionsNeverBuilt() {
    // WHEN
    imageView.maybeUpdateView()

    // THEN
    verify(imageOptionsBuilder, never()).build()
  }

  @Test
  fun testNoSourceImageOptionsNeverBuilt() {
    // GIVEN
    imageView.setResizeMethod(ImageResizeMethod.AUTO)

    // WHEN
    imageView.maybeUpdateView()

    // THEN
    verify(imageOptionsBuilder, never()).resize(any())
    verify(imageOptionsBuilder, never()).build()
  }

  @Test
  fun testEmptySourceImageOptionsNeverBuilt() {
    // GIVEN
    val source = Arguments.createArray()
    imageView.setResizeMethod(ImageResizeMethod.AUTO)
    imageView.setSource(source)

    // WHEN
    imageView.maybeUpdateView()

    // THEN
    verify(imageOptionsBuilder, never()).resize(any())
    verify(imageOptionsBuilder, never()).build()
  }

  @Test
  fun testLocalImageProvidesResizeOptions() {
    // GIVEN
    val source = Arguments.createArray().apply { pushMap(buildLocalImage()) }
    imageView.setResizeMethod(ImageResizeMethod.AUTO)
    imageView.setSource(source)

    // WHEN
    imageView.maybeUpdateView()

    // THEN
    verify(imageOptionsBuilder).resize(ResizeOptions(100, 100))
    verify(imageOptionsBuilder).build()
  }

  @Test
  fun testLocalImageProvidesResizeOptionsWithExplicitResizeMethod() {
    // GIVEN
    val source = Arguments.createArray().apply { pushMap(buildLocalImage()) }
    imageView.setResizeMethod(ImageResizeMethod.RESIZE)
    imageView.setSource(source)

    // WHEN
    imageView.maybeUpdateView()

    // THEN
    verify(imageOptionsBuilder).resize(ResizeOptions(100, 100))
    verify(imageOptionsBuilder).build()
  }

  @Test
  fun testNetworkImageProvidesNoResizeOptions() {
    // GIVEN
    val source = Arguments.createArray().apply { pushMap(buildNetworkImage()) }
    imageView.setResizeMethod(ImageResizeMethod.AUTO)
    imageView.setSource(source)

    // WHEN
    imageView.maybeUpdateView()

    // THEN
    verify(imageOptionsBuilder, never()).resize(any())
    verify(imageOptionsBuilder).build()
  }

  @Test
  fun testEligibleNetworkImageUsesSmartFetchRenderRequest() {
    val smartRequest = mock<VitoImageRequest>()
    whenever(
            vitoImagePipeline.createImageRequest(
                any(),
                any<SmartImageSource>(),
                any(),
                any(),
                any(),
                anyOrNull(),
                anyOrNull(),
                anyOrNull(),
            ),
        )
        .thenReturn(smartRequest)
    val view =
        ReactVitoImageView(
            context,
            null,
            null,
            imageOptions,
            smartFetchEnabled = Supplier { true },
            smartFetchAnalyticTags = setOf(HOME_SMART_FETCH_SURFACE),
        )
    view.measure(
        View.MeasureSpec.makeMeasureSpec(100, View.MeasureSpec.EXACTLY),
        View.MeasureSpec.makeMeasureSpec(100, View.MeasureSpec.EXACTLY),
    )
    view.layout(0, 0, 100, 100)
    view.setCallerContext(null, HOME_SMART_FETCH_SURFACE)
    view.setSource(Arguments.createArray().apply { pushMap(buildNetworkImage()) })

    view.maybeUpdateView()

    vitoViewImplMockedStatic.verify {
      VitoViewImpl2.show(
          smartRequest,
          null,
          null,
          null,
          view,
          null,
          "reactnative",
      )
    }
  }

  @Test
  fun testEligibleNetworkImageUsesClassicRenderWhenSmartFetchFails() {
    whenever(
            vitoImagePipeline.createImageRequest(
                any(),
                any<SmartImageSource>(),
                any(),
                any(),
                any(),
                anyOrNull(),
                anyOrNull(),
                anyOrNull(),
            ),
        )
        .thenThrow(IllegalStateException("test"))
    val view =
        ReactVitoImageView(
            context,
            null,
            null,
            imageOptions,
            smartFetchEnabled = Supplier { true },
            smartFetchAnalyticTags = setOf(HOME_SMART_FETCH_SURFACE),
        )
    view.measure(
        View.MeasureSpec.makeMeasureSpec(100, View.MeasureSpec.EXACTLY),
        View.MeasureSpec.makeMeasureSpec(100, View.MeasureSpec.EXACTLY),
    )
    view.layout(0, 0, 100, 100)
    view.setCallerContext(null, HOME_SMART_FETCH_SURFACE)
    view.setSource(Arguments.createArray().apply { pushMap(buildNetworkImage()) })

    view.maybeUpdateView()

    vitoViewImplMockedStatic.verifyNoInteractions()
    vitoViewMockedStatic.verify(
        {
          VitoView.show(
              any<ImageSource>(),
              any<ImageOptions>(),
              anyOrNull(),
              anyOrNull<ReactImageDownloadListener>(),
              any<View>(),
              anyOrNull(),
              anyOrNull(),
          )
        },
        atLeastOnce(),
    )
  }

  @Test
  fun testEligibleSmartFetchImageWaitsForLayoutOnAttach() {
    val view =
        ReactVitoImageView(
            context,
            null,
            null,
            imageOptions,
            smartFetchEnabled = Supplier { true },
            smartFetchAnalyticTags = setOf(HOME_SMART_FETCH_SURFACE),
        )
    view.setCallerContext(null, HOME_SMART_FETCH_SURFACE)
    view.setSource(Arguments.createArray().apply { pushMap(buildNetworkImage()) })

    ReflectionHelpers.callInstanceMethod<Unit>(view, "onAttachedToWindow")

    verify(imageOptionsBuilder, never()).build()
    vitoViewMockedStatic.verifyNoInteractions()
    vitoViewImplMockedStatic.verifyNoInteractions()
  }

  @Test
  fun testNetworkImageProvidesResizeOptionsWithExplicitResizeMethod() {
    // GIVEN
    val source = Arguments.createArray().apply { pushMap(buildNetworkImage()) }
    imageView.setResizeMethod(ImageResizeMethod.RESIZE)
    imageView.setSource(source)

    // WHEN
    imageView.maybeUpdateView()

    // THEN
    verify(imageOptionsBuilder).resize(ResizeOptions(100, 100))
    verify(imageOptionsBuilder).build()
  }

  @Test
  fun testNoneResizeMethodProvidesNoResizeOptions() {
    // GIVEN
    val source = Arguments.createArray().apply { pushMap(buildLocalImage()) }
    imageView.setResizeMethod(ImageResizeMethod.NONE)
    imageView.setSource(source)

    // WHEN
    imageView.maybeUpdateView()

    // THEN
    verify(imageOptionsBuilder, never()).resize(any())
    verify(imageOptionsBuilder).downsampleOverride(DownsampleMode.NEVER)
    verify(imageOptionsBuilder).build()
  }

  @Test
  fun testZeroHeightAndWidthImageOptionsNeverBuilt() {
    // GIVEN
    imageView.measure(
        View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.EXACTLY),
        View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.EXACTLY),
    )
    imageView.layout(0, 0, 0, 0)
    val source = Arguments.createArray().apply { pushMap(buildLocalImage()) }
    imageView.setResizeMethod(ImageResizeMethod.AUTO)
    imageView.setSource(source)

    // WHEN
    imageView.maybeUpdateView()

    // THEN
    verify(imageOptionsBuilder, never()).build()
  }

  @Test
  fun testForceCacheWithoutHeadersBuildsNetworkImageRequest() {
    val source = Arguments.createArray().apply { pushMap(buildNetworkImage(cache = "force-cache")) }
    imageView.setSource(source)

    imageView.maybeUpdateView()

    val imageSourceCaptor = argumentCaptor<ImageSource>()
    vitoViewMockedStatic.verify {
      VitoView.show(
          imageSourceCaptor.capture(),
          any<ImageOptions>(),
          anyOrNull(),
          anyOrNull<ReactImageDownloadListener>(),
          any<View>(),
          anyOrNull(),
          anyOrNull(),
      )
    }
    val networkImageSource = imageSourceCaptor.firstValue as ImagePipelineImageSource
    val imagePipelineUtils = mock<ImagePipelineUtils>()
    val imageOptions = mock<ImageOptions>()
    whenever(imagePipelineUtils.buildImageRequest(networkImageSource.imageUri, imageOptions))
        .thenReturn(
            ImageRequestBuilder.newBuilderWithSource(networkImageSource.imageUri).build(),
        )

    val imageRequest =
        networkImageSource.maybeExtractFinalImageRequest(imagePipelineUtils, imageOptions)

    assertThat(imageRequest).isInstanceOf(ReactNetworkImageRequest::class.java)
  }

  @Test
  fun testOnlyIfCachedPreservesOptionsWithoutNetworkRequest() {
    val source =
        Arguments.createArray().apply { pushMap(buildNetworkImage(cache = "only-if-cached")) }
    imageView.setSource(source)

    imageView.maybeUpdateView()

    val imageSourceCaptor = argumentCaptor<ImageSource>()
    vitoViewMockedStatic.verify {
      VitoView.show(
          imageSourceCaptor.capture(),
          any<ImageOptions>(),
          anyOrNull(),
          anyOrNull<ReactImageDownloadListener>(),
          any<View>(),
          anyOrNull(),
          anyOrNull(),
      )
    }
    val cacheOnlyImageSource = imageSourceCaptor.firstValue as ImagePipelineImageSource
    val imagePipelineUtils = mock<ImagePipelineUtils>()
    val imageOptions = mock<ImageOptions>()
    whenever(imagePipelineUtils.buildImageRequest(cacheOnlyImageSource.imageUri, imageOptions))
        .thenReturn(
            ImageRequestBuilder.newBuilderWithSource(cacheOnlyImageSource.imageUri)
                .setCacheChoice(ImageRequest.CacheChoice.SMALL)
                .setDiskCacheId("test-cache")
                .build(),
        )

    val imageRequest =
        cacheOnlyImageSource.maybeExtractFinalImageRequest(imagePipelineUtils, imageOptions)

    assertThat(imageRequest).isNotInstanceOf(ReactNetworkImageRequest::class.java)
    assertThat(imageRequest?.cacheChoice).isEqualTo(ImageRequest.CacheChoice.SMALL)
    assertThat(imageRequest?.diskCacheId).isEqualTo("test-cache")
    assertThat(imageRequest?.lowestPermittedRequestLevel)
        .isEqualTo(ImageRequest.RequestLevel.DISK_CACHE)
  }

  @Test
  fun testSizeChangeUpdatesMultiSourceImage() {
    // GIVEN
    val source =
        Arguments.createArray().apply {
          pushMap(buildNetworkImage(50))
          pushMap(buildNetworkImage(200))
        }
    imageView.setSource(source)
    imageView.maybeUpdateView()
    clearInvocations(imageOptionsBuilder)

    // WHEN
    imageView.layout(0, 0, 80, 80)

    // THEN
    verify(imageOptionsBuilder).build()
  }

  @Test
  fun testAdditionalImageListenerReceivesFetchFailure() {
    val additionalListener = mock<ImageListener>()
    imageView.additionalImageListener = additionalListener
    imageView.setShouldNotifyLoadEvents(false)
    val source = Arguments.createArray()
    source.pushMap(buildLocalImage())
    imageView.setSource(source)
    vitoViewMockedStatic.clearInvocations()

    imageView.maybeUpdateView()

    val fetchListener = ArgumentCaptor.forClass(ImageListener::class.java)
    vitoViewMockedStatic.verify {
      VitoView.show(
          any<ImageSource>(),
          any<ImageOptions>(),
          anyOrNull(),
          fetchListener.capture(),
          any<View>(),
          anyOrNull(),
          anyOrNull(),
      )
    }
    val failure = RuntimeException("ENOENT")
    checkNotNull(fetchListener.value).onFailure(1L, null, failure)
    verify(additionalListener).onFailure(1L, null, failure)
  }

  @Test
  fun testReloadEvictsUsingGetImagePipelineOrNull() {
    val overridePipeline = mock<ImagePipeline>()
    imagePipelineFactoryMockedStatic
        .`when`<ImagePipeline?> { ImagePipelineFactory.getImagePipelineOrNull() }
        .thenReturn(overridePipeline)

    val source = Arguments.createArray().apply { pushMap(buildNetworkImage(cache = "reload")) }
    imageView.setSource(source)
    imageView.maybeUpdateView()

    verify(overridePipeline).evictFromCache(android.net.Uri.parse("http://test"))
  }

  @Test
  fun testNoAdditionalImageListenerKeepsFetchListenerNull() {
    imageView.setShouldNotifyLoadEvents(false)
    val source = Arguments.createArray()
    source.pushMap(buildLocalImage())
    imageView.setSource(source)
    vitoViewMockedStatic.clearInvocations()

    imageView.maybeUpdateView()

    vitoViewMockedStatic.verify {
      VitoView.show(
          any<ImageSource>(),
          any<ImageOptions>(),
          anyOrNull(),
          isNull(),
          any<View>(),
          anyOrNull(),
          anyOrNull(),
      )
    }
  }

  companion object {
    private const val HOME_SMART_FETCH_SURFACE = "marketplace_home_feed_image"

    private fun buildLocalImage(): WritableMap {
      return Arguments.createMap().apply {
        putString("uri", "file://test")
        putString("width", "100")
        putString("height", "100")
      }
    }

    private fun buildNetworkImage(size: Int = 100, cache: String? = null): WritableMap {
      return Arguments.createMap().apply {
        putString("uri", "http://test")
        putDouble("width", size.toDouble())
        putDouble("height", size.toDouble())
        cache?.let { putString("cache", it) }
      }
    }
  }
}
