/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image

import android.graphics.Color
import android.graphics.drawable.Drawable
import android.util.DisplayMetrics
import android.view.View
import android.widget.FrameLayout
import com.facebook.common.logging.FLog
import com.facebook.drawee.backends.pipeline.Fresco
import com.facebook.drawee.backends.pipeline.PipelineDraweeControllerBuilder
import com.facebook.drawee.controller.ControllerListener
import com.facebook.drawee.drawable.ScalingUtils
import com.facebook.drawee.generic.RoundingParams
import com.facebook.imagepipeline.image.ImageInfo
import com.facebook.imagepipeline.request.ImageRequest
import com.facebook.react.R
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.common.ReactConstants
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.modules.fresco.ReactNetworkImageRequest
import com.facebook.react.uimanager.BackgroundStyleApplicator
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.LengthPercentage
import com.facebook.react.uimanager.LengthPercentageType
import com.facebook.react.uimanager.ReactStylesDiffMap
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.TouchTargetHelper
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.events.Event
import com.facebook.react.uimanager.events.EventDispatcher
import com.facebook.react.uimanager.style.BorderRadiusProp
import com.facebook.react.util.RNLog
import com.facebook.react.views.imagehelper.ImageSource
import com.facebook.soloader.SoLoader
import com.facebook.testutils.shadows.ShadowArguments
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.MockedStatic
import org.mockito.Mockito.RETURNS_SELF
import org.mockito.Mockito.anyString
import org.mockito.Mockito.mockStatic
import org.mockito.kotlin.any
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.atLeast
import org.mockito.kotlin.eq
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.reset
import org.mockito.kotlin.times
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/**
 * Verify that [com.facebook.drawee.drawable.ScalingUtils] properties are being applied correctly by
 * [ReactImageManager].
 */
@Config(shadows = [ShadowArguments::class, ShadowSoLoader::class])
@RunWith(RobolectricTestRunner::class)
class ReactImagePropertyTest {

  private lateinit var context: ReactApplicationContext
  private lateinit var themeContext: ThemedReactContext
  private lateinit var rnLog: MockedStatic<RNLog>
  private lateinit var flogMock: MockedStatic<FLog>

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()

    rnLog = mockStatic(RNLog::class.java)
    rnLog.`when`<Boolean> { RNLog.w(any(), anyString()) }.thenAnswer {}

    flogMock = mockStatic(FLog::class.java)

    SoLoader.setInTestMode()
    context = createTestReactApplicationContext()
    themeContext = ThemedReactContext(context, context, null, -1)
    Fresco.initialize(context)
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics())
  }

  @After
  fun teardown() {
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
    rnLog.close()
    flogMock.close()
  }

  private fun buildStyles(vararg keysAndValues: Any?): ReactStylesDiffMap {
    return ReactStylesDiffMap(JavaOnlyMap.of(*keysAndValues))
  }

  @Test
  fun pointerEvents_decidesWhichViewGetsTouches() {
    val root = FrameLayout(themeContext).apply { id = 1 }
    val button = View(themeContext).apply { id = 2 }
    val image = ReactImageManager().createViewInstance(themeContext).apply { id = 3 }
    root.layout(0, 0, 100, 100)
    root.addView(button)
    button.layout(0, 0, 100, 100)
    root.addView(image)
    image.layout(50, 0, 100, 100)
    fun targetAfter(pointerEvents: String?): Int {
      ReactImageManager()
          .updateProperties(
              image,
              ReactStylesDiffMap(JavaOnlyMap.of("pointerEvents", pointerEvents)),
          )
      return TouchTargetHelper.findTargetTagForTouch(75f, 50f, root)
    }

    assertThat(TouchTargetHelper.findTargetTagForTouch(75f, 50f, root)).isEqualTo(3)
    assertThat(targetAfter("none")).isEqualTo(2)
    assertThat(targetAfter("box-none")).isEqualTo(2)
    assertThat(targetAfter("box-only")).isEqualTo(3)
    assertThat(targetAfter("none")).isEqualTo(2)
    assertThat(targetAfter(null)).isEqualTo(3)
  }

  @Test
  fun importantForInteraction_followsPointerEvents() {
    ReactNativeFeatureFlags.dangerouslyReset()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun syncAndroidClipBoundsWithOverflow(): Boolean = true
        },
    )
    val image = ReactImageManager().createViewInstance(themeContext)
    fun tagAfter(pointerEvents: String?): Any? {
      ReactImageManager()
          .updateProperties(
              image,
              ReactStylesDiffMap(JavaOnlyMap.of("pointerEvents", pointerEvents)),
          )
      return image.getTag(R.id.important_for_interaction)
    }

    assertThat(image.getTag(R.id.important_for_interaction)).isEqualTo(INTERACTION_AUTO)
    assertThat(tagAfter("none")).isEqualTo(INTERACTION_NONE)
    assertThat(tagAfter(null)).isEqualTo(INTERACTION_AUTO)
  }

  @Test
  fun testAccessibilityFocus() {
    val viewManager = ReactImageManager()
    val view = viewManager.createViewInstance(themeContext)
    viewManager.setAccessible(view, true)
    assertThat(view.isFocusable).isTrue()
  }

  @Test
  fun testOverlayColor() {
    val viewManager = ReactImageManager()
    val mockView = mock<ReactImageView>()

    viewManager.setOverlayColor(mockView, null)
    verify(mockView).setOverlayColor(Color.TRANSPARENT)
    reset(mockView)

    viewManager.setOverlayColor(mockView, Color.argb(50, 0, 0, 255))
    verify(mockView).setOverlayColor(Color.argb(50, 0, 0, 255))
    reset(mockView)
  }

  private fun otherSources() =
      Arguments.createArray().apply {
        pushMap(JavaOnlyMap.of("uri", "https://example.com/other.png"))
      }

  @Test
  fun testNewViewHasNoRoundingParams() {
    val view = ReactImageManager().createViewInstance(themeContext)

    assertThat(view.hierarchy.roundingParams).isNull()
  }

  @Test
  fun testOverlayColorAddsAndRemovesRoundingParams() {
    val controllerBuilder = mock<PipelineDraweeControllerBuilder>(defaultAnswer = RETURNS_SELF)
    val viewManager = ReactImageManager(controllerBuilder)
    val view = viewManager.createViewInstance(themeContext)
    val sources = Arguments.createArray()
    sources.pushMap(JavaOnlyMap.of("uri", "https://example.com/image.png"))
    viewManager.setSource(view, sources)
    view.maybeUpdateView()
    assertThat(view.hierarchy.roundingParams).isNull()

    viewManager.setOverlayColor(view, Color.argb(50, 0, 0, 255))
    view.maybeUpdateView()
    val roundingParams = view.hierarchy.roundingParams
    assertThat(roundingParams?.roundingMethod)
        .isEqualTo(RoundingParams.RoundingMethod.OVERLAY_COLOR)
    assertThat(roundingParams?.overlayColor).isEqualTo(Color.argb(50, 0, 0, 255))

    // The same overlay keeps the rounding params, so Fresco doesn't wrap the layers again.
    viewManager.setSource(view, otherSources())
    view.maybeUpdateView()
    assertThat(view.hierarchy.roundingParams).isSameAs(roundingParams)

    viewManager.setOverlayColor(view, Color.argb(50, 255, 0, 0))
    view.maybeUpdateView()
    assertThat(view.hierarchy.roundingParams?.overlayColor).isEqualTo(Color.argb(50, 255, 0, 0))

    viewManager.setOverlayColor(view, null)
    view.maybeUpdateView()
    assertThat(view.hierarchy.roundingParams).isNull()
  }

  @Test
  fun testLoadEventsDoNotMakeFrescoRoundTheProgressBar() {
    val controllerBuilder = mock<PipelineDraweeControllerBuilder>(defaultAnswer = RETURNS_SELF)
    val viewManager = ReactImageManager(controllerBuilder)
    val view = viewManager.createViewInstance(themeContext)
    view.setShouldNotifyLoadEvents(true)
    val sources = Arguments.createArray()
    sources.pushMap(JavaOnlyMap.of("uri", "https://example.com/image.png"))
    viewManager.setSource(view, sources)
    view.maybeUpdateView()
    viewManager.setSource(view, otherSources())
    view.maybeUpdateView()

    // Fresco's WrappingUtils logs this when it applies rounding to a drawable it can't round, such
    // as the progress bar drawable that load events install.
    flogMock.verify(
        { FLog.w(anyString(), eq("Don't know how to round that drawable: %s"), any<Any>()) },
        never(),
    )
  }

  @Test
  fun testTintColor() {
    val viewManager = ReactImageManager()
    val view = viewManager.createViewInstance(themeContext)
    assertThat(view.colorFilter).isNull()
    viewManager.updateProperties(view, buildStyles("tintColor", Color.argb(50, 0, 0, 255)))
    // Can't actually assert the specific color so this is the next best thing.
    // Does the color filter now exist?
    assertThat(view.colorFilter).isNotNull()
    viewManager.updateProperties(view, buildStyles("tintColor", null))
    assertThat(view.colorFilter).isNull()
  }

  @Test
  fun testNullSrcs() {
    val viewManager = ReactImageManager()
    val view = viewManager.createViewInstance(themeContext)
    val sources = Arguments.createArray()
    val srcObj = Arguments.createMap()
    srcObj.putNull("uri")
    srcObj.putNull("width")
    srcObj.putNull("height")
    sources.pushMap(srcObj)
    viewManager.setSource(view, sources)
    view.maybeUpdateView()
    assertThat(ImageSource.getTransparentBitmapImageSource(view.context))
        .isEqualTo(view.imageSource)
  }

  @Test
  fun testBorderRadius() {
    val viewManager = ReactImageManager()
    val view = viewManager.createViewInstance(themeContext)

    // Percentage border radii arrive as strings and must not crash the property updater
    viewManager.updateProperties(view, buildStyles("borderRadius", "50%"))
    assertThat(BackgroundStyleApplicator.getBorderRadius(view, BorderRadiusProp.BORDER_RADIUS))
        .isEqualTo(LengthPercentage(50f, LengthPercentageType.PERCENT))

    viewManager.updateProperties(view, buildStyles("borderRadius", 10.0))
    assertThat(BackgroundStyleApplicator.getBorderRadius(view, BorderRadiusProp.BORDER_RADIUS))
        .isEqualTo(LengthPercentage(10f, LengthPercentageType.POINT))

    viewManager.updateProperties(view, buildStyles("borderTopLeftRadius", "25%"))
    assertThat(
            BackgroundStyleApplicator.getBorderRadius(
                view,
                BorderRadiusProp.BORDER_TOP_LEFT_RADIUS,
            ),
        )
        .isEqualTo(LengthPercentage(25f, LengthPercentageType.PERCENT))

    viewManager.updateProperties(view, buildStyles("borderRadius", null))
    assertThat(BackgroundStyleApplicator.getBorderRadius(view, BorderRadiusProp.BORDER_RADIUS))
        .isNull()
  }

  @Suppress("DEPRECATION")
  @Test
  fun testDeprecatedFloatBorderRadius() {
    val viewManager = ReactImageManager()
    val view = viewManager.createViewInstance(themeContext)

    // The deprecated Float overload must not crash and applies the radius as points.
    viewManager.setBorderRadius(view, 0, 8f)
    assertThat(BackgroundStyleApplicator.getBorderRadius(view, BorderRadiusProp.BORDER_RADIUS))
        .isEqualTo(LengthPercentage(8f, LengthPercentageType.POINT))

    // NaN clears the radius, matching the pre-Dynamic Float behavior.
    viewManager.setBorderRadius(view, 0, Float.NaN)
    assertThat(BackgroundStyleApplicator.getBorderRadius(view, BorderRadiusProp.BORDER_RADIUS))
        .isNull()
  }

  @Test
  fun testResizeMode() {
    val viewManager = ReactImageManager()
    val mockView = mock<ReactImageView>()

    viewManager.setResizeMode(mockView, null)
    verify(mockView).setScaleType(ScalingUtils.ScaleType.CENTER_CROP)
    reset(mockView)

    viewManager.setResizeMode(mockView, "cover")
    verify(mockView).setScaleType(ScalingUtils.ScaleType.CENTER_CROP)
    reset(mockView)

    viewManager.setResizeMode(mockView, "contain")
    verify(mockView).setScaleType(ScalingUtils.ScaleType.FIT_CENTER)
    reset(mockView)

    viewManager.setResizeMode(mockView, "stretch")
    verify(mockView).setScaleType(ScalingUtils.ScaleType.FIT_XY)
    reset(mockView)

    viewManager.setResizeMode(mockView, "repeat")
    verify(mockView).setScaleType(ScaleTypeStartInside.INSTANCE)
    reset(mockView)

    viewManager.setResizeMode(mockView, "center")
    verify(mockView).setScaleType(ScalingUtils.ScaleType.CENTER_INSIDE)
    reset(mockView)

    viewManager.setResizeMode(mockView, "invalid")
    verify(mockView).setScaleType(ScalingUtils.ScaleType.CENTER_CROP)
  }

  @Test
  fun testResizeMethod() {
    val viewManager = ReactImageManager()
    val mockView = mock<ReactImageView>()

    viewManager.setResizeMethod(mockView, null)
    verify(mockView).setResizeMethod(ImageResizeMethod.AUTO)
    reset(mockView)

    viewManager.setResizeMethod(mockView, "auto")
    verify(mockView).setResizeMethod(ImageResizeMethod.AUTO)
    reset(mockView)

    viewManager.setResizeMethod(mockView, "resize")
    verify(mockView).setResizeMethod(ImageResizeMethod.RESIZE)
    reset(mockView)

    viewManager.setResizeMethod(mockView, "scale")
    verify(mockView).setResizeMethod(ImageResizeMethod.SCALE)
    reset(mockView)

    viewManager.setResizeMethod(mockView, "none")
    verify(mockView).setResizeMethod(ImageResizeMethod.NONE)
    reset(mockView)

    viewManager.setResizeMethod(mockView, "invalid")
    verify(mockView).setResizeMethod(ImageResizeMethod.AUTO)
    flogMock.verify { FLog.w(ReactConstants.TAG, "Invalid resize method: 'invalid'") }
  }

  @Test
  fun testResizeMultiplier() {
    val viewManager = ReactImageManager()
    val mockView = mock<ReactImageView>()

    viewManager.setResizeMultiplier(mockView, 0.01f)
    verify(mockView).setResizeMultiplier(0.01f)
    reset(mockView)

    viewManager.setResizeMultiplier(mockView, 0.009f)
    verify(mockView).setResizeMultiplier(0.009f)
    flogMock.verify { FLog.w(ReactConstants.TAG, "Invalid resize multiplier: '0.009'") }
  }

  @Test
  fun testHeaders() {
    val viewManager = ReactImageManager()
    val mockView = mock<ReactImageView>()

    viewManager.setHeaders(mockView, null)
    verify(mockView, never()).setHeaders(any())

    val headers = JavaOnlyMap()
    headers.putString("key", "value")
    viewManager.setHeaders(mockView, headers)
    verify(mockView).setHeaders(headers)
  }

  @Test
  fun testHeadersChangeRebuildsImageRequest() {
    val controllerBuilder = mock<PipelineDraweeControllerBuilder>(defaultAnswer = RETURNS_SELF)
    val viewManager = ReactImageManager(controllerBuilder)
    val view = viewManager.createViewInstance(themeContext)
    val sources = Arguments.createArray()
    sources.pushMap(JavaOnlyMap.of("uri", "https://example.com/image.png"))
    viewManager.setSource(view, sources)
    viewManager.setHeaders(view, JavaOnlyMap.of("Authorization", "token-1"))
    view.maybeUpdateView()

    viewManager.setHeaders(view, JavaOnlyMap.of("Authorization", "token-2"))
    view.maybeUpdateView()
    viewManager.setHeaders(view, JavaOnlyMap.of("Authorization", "token-2"))
    view.maybeUpdateView()

    val requests = argumentCaptor<ImageRequest>()
    verify(controllerBuilder, times(2)).setImageRequest(requests.capture())
    assertThat(requests.firstValue.sourceUri).isEqualTo(requests.secondValue.sourceUri)
    assertThat((requests.secondValue as ReactNetworkImageRequest).headers)
        .isEqualTo(JavaOnlyMap.of("Authorization", "token-2"))
  }

  @Test
  fun testOnlyLoadEventsWithHandlersAreSent() {
    enableSkipUnhandledImageLoadEvents()
    assertThat(loadEvents(handlers = listOf("onLoad"))).containsExactly("topLoad")
    assertThat(loadEvents(handlers = listOf("onLoadStart", "onLoadEnd")))
        .containsExactly("topLoadStart", "topLoadEnd")
    assertThat(loadEvents(handlers = listOf("onProgress", "onError")))
        .containsExactly("topProgress", "topError")
  }

  @Test
  fun testAllLoadEventsAreSentWithoutHandlerProps() {
    enableSkipUnhandledImageLoadEvents()
    assertThat(loadEvents(handlers = emptyList()))
        .containsExactly("topLoadStart", "topProgress", "topLoad", "topLoadEnd", "topError")
  }

  @Test
  fun testAllLoadEventsAreSentWhenTheFlagIsOff() {
    assertThat(loadEvents(handlers = listOf("onLoad")))
        .containsExactly("topLoadStart", "topProgress", "topLoad", "topLoadEnd", "topError")
  }

  @Test
  fun testRemovedLoadEventHandlerStopsItsEvent() {
    enableSkipUnhandledImageLoadEvents()
    // The raw props path removes a handler with null, and the Props 2.0 diff with false.
    for (removed in listOf(null, false)) {
      assertThat(
              loadEvents(
                  handlers = listOf("onLoad", "onLoadEnd"),
                  removedHandlers = listOf("onLoadEnd"),
                  removedValue = removed,
              ),
          )
          .containsExactly("topLoad")
    }
  }

  @Test
  fun testRemovingEveryLoadEventHandlerSendsNoEvents() {
    enableSkipUnhandledImageLoadEvents()
    assertThat(loadEvents(handlers = listOf("onLoad"), removedHandlers = listOf("onLoad")))
        .isEmpty()
  }

  private fun enableSkipUnhandledImageLoadEvents() {
    // setup() already read flags, which locks them; start from a fresh accessor.
    ReactNativeFeatureFlagsForTests.setUp()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun skipUnhandledImageLoadEventsAndroid(): Boolean = true
        },
    )
  }

  /**
   * Mounts an image with [handlers] (then sets [removedHandlers] to [removedValue]), runs a load
   * that reports progress, finishes and then fails, and returns the names of the events sent.
   */
  private fun loadEvents(
      handlers: List<String>,
      removedHandlers: List<String> = emptyList(),
      removedValue: Boolean? = null,
  ): List<String> {
    val eventDispatcher = mock<EventDispatcher>()
    mockStatic(UIManagerHelper::class.java).use { uiManagerHelper ->
      uiManagerHelper
          .`when`<EventDispatcher?> { UIManagerHelper.getEventDispatcher(any()) }
          .thenReturn(eventDispatcher)
      val controllerBuilder = mock<PipelineDraweeControllerBuilder>(defaultAnswer = RETURNS_SELF)
      val viewManager = ReactImageManager(controllerBuilder)
      val view = viewManager.createViewInstance(themeContext)
      // Through the prop setters, as JS sets them.
      for (handler in handlers) {
        viewManager.updateProperties(view, buildStyles(handler, true))
      }
      for (handler in removedHandlers) {
        viewManager.updateProperties(view, buildStyles(handler, removedValue))
      }
      viewManager.setLoadHandlersRegistered(view, true)
      val sources = Arguments.createArray()
      sources.pushMap(JavaOnlyMap.of("uri", "https://example.com/image.png"))
      viewManager.setSource(view, sources)
      view.maybeUpdateView()

      val listener = argumentCaptor<ControllerListener<ImageInfo>>()
      verify(controllerBuilder).setControllerListener(listener.capture())
      val imageInfo = mock<ImageInfo>()
      whenever(imageInfo.width).thenReturn(10)
      whenever(imageInfo.height).thenReturn(10)
      listener.firstValue.onSubmit("id", null)
      (listener.firstValue as Drawable).level = 5000
      listener.firstValue.onFinalImageSet("id", imageInfo, null)
      listener.firstValue.onFailure("id", RuntimeException("failed"))

      val events = argumentCaptor<Event<*>>()
      verify(eventDispatcher, atLeast(0)).dispatchEvent(events.capture())
      return events.allValues.map { it.eventName }
    }
  }

  private companion object {
    // ImportantForInteractionHelper's values for an image with pointerEvents auto and none.
    const val INTERACTION_AUTO = 0x8
    const val INTERACTION_NONE = 0x2 or 0x4 or 0x80
  }
}
