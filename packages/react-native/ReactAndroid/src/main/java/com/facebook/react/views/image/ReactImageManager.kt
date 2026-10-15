/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(UnstableReactNativeAPI::class)

package com.facebook.react.views.image

import android.graphics.Color
import android.graphics.PorterDuff
import com.facebook.common.logging.FLog
import com.facebook.drawee.backends.pipeline.Fresco
import com.facebook.drawee.controller.AbstractDraweeControllerBuilder
import com.facebook.react.bridge.Dynamic
import com.facebook.react.bridge.DynamicFromObject
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableType
import com.facebook.react.common.ReactConstants
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.module.annotations.ReactModule
import com.facebook.react.uimanager.BackgroundStyleApplicator
import com.facebook.react.uimanager.BinaryPropIds
import com.facebook.react.uimanager.BinaryPropIds.Image
import com.facebook.react.uimanager.BinaryPropIds.View as Id
import com.facebook.react.uimanager.BinaryProps
import com.facebook.react.uimanager.BinaryProps.forEachField
import com.facebook.react.uimanager.BinaryProps.putValue
import com.facebook.react.uimanager.BinaryProps.readArray
import com.facebook.react.uimanager.BinaryProps.readBoolean
import com.facebook.react.uimanager.BinaryProps.readBoxedInt
import com.facebook.react.uimanager.BinaryProps.readDynamic
import com.facebook.react.uimanager.BinaryProps.readEnum
import com.facebook.react.uimanager.BinaryProps.readFloat
import com.facebook.react.uimanager.BinaryProps.readInt
import com.facebook.react.uimanager.BinaryProps.readMap
import com.facebook.react.uimanager.BinaryProps.readString
import com.facebook.react.uimanager.BinaryProps.readStructArray
import com.facebook.react.uimanager.LengthPercentage
import com.facebook.react.uimanager.LengthPercentageType
import com.facebook.react.uimanager.SimpleViewManager
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.ViewProps
import com.facebook.react.uimanager.annotations.ReactProp
import com.facebook.react.uimanager.annotations.ReactPropGroup
import com.facebook.react.uimanager.applyBinaryProps
import com.facebook.react.uimanager.readEdgeInsets
import com.facebook.react.uimanager.readEnumOrValue
import com.facebook.react.uimanager.readStruct
import com.facebook.react.uimanager.setBaseViewPropFromBinary
import com.facebook.react.uimanager.style.BorderRadiusProp
import com.facebook.react.uimanager.style.LogicalEdge
import com.facebook.react.views.image.ImageLoadEvent.Companion.eventNameForType
import com.facebook.react.views.image.ImageResizeMode.toScaleType
import com.facebook.react.views.image.ImageResizeMode.toTileMode

@ReactModule(name = ReactImageManager.REACT_CLASS)
public class ReactImageManager
@JvmOverloads
public constructor(
    private val draweeControllerBuilder: AbstractDraweeControllerBuilder<*, *, *, *>? = null,
    private val globalImageLoadListener: GlobalImageLoadListener? = null,
    private val callerContextFactory: ReactCallerContextFactory? = null,
) : SimpleViewManager<ReactImageView>() {

  // This is kept for backward compatibility but should eventually be removed together with
  // the constructor.
  private var callerContext: Any? = null

  /**
   * Alternative constructor which allows to provide a callerContext as an [Object]
   *
   * @deprecated Use the constructor with ReactCallerContextFactory instead
   */
  @Deprecated(
      message = "Use the constructor with ReactCallerContextFactory instead",
      replaceWith =
          ReplaceWith(
              expression =
                  "ReactImageManager(draweeControllerBuilder, globalImageLoadListener, callerContextFactory)",
          ),
  )
  public constructor(
      draweeControllerBuilder: AbstractDraweeControllerBuilder<*, *, *, *>?,
      callerContext: Any?,
  ) : this(draweeControllerBuilder, null, null) {
    this.callerContext = callerContext
  }

  /**
   * Alternative constructor which allows to provide a callerContext as an [Object]
   *
   * @deprecated Use the constructor with ReactCallerContextFactory instead
   */
  @Deprecated(
      message = "Use the constructor with ReactCallerContextFactory instead",
      replaceWith =
          ReplaceWith(
              expression =
                  "ReactImageManager(draweeControllerBuilder, globalImageLoadListener, callerContextFactory)",
          ),
  )
  public constructor(
      draweeControllerBuilder: AbstractDraweeControllerBuilder<*, *, *, *>?,
      globalImageLoadListener: GlobalImageLoadListener?,
      callerContext: Any?,
  ) : this(draweeControllerBuilder, globalImageLoadListener, null) {
    this.callerContext = callerContext
  }

  public override fun createViewInstance(context: ThemedReactContext): ReactImageView {
    val callerContext =
        this.callerContext
            ?: callerContextFactory?.getOrCreateCallerContext(context.moduleName, null)
    return ReactImageView(
        context,
        draweeControllerBuilder ?: Fresco.newDraweeControllerBuilder(),
        globalImageLoadListener,
        callerContext,
    )
  }

  public override fun getName(): String = REACT_CLASS

  /** Subclasses may override [updateProperties], so only this class itself reads binary props. */
  @UnstableReactNativeAPI
  override fun experimental_supportsBinaryProps(): Boolean =
      javaClass == ReactImageManager::class.java

  /**
   * Applies the binary props records in [start, end) of [buffer] (see [BinaryProps]) through the
   * same `@ReactProp` setters and values as [updateProperties].
   */
  @UnstableReactNativeAPI
  override fun experimental_updatePropertiesFromBinary(
      view: ReactImageView,
      buffer: IntArray,
      start: Int,
      end: Int,
  ) {
    applyBinaryProps(view, buffer, start, end, BinaryPropIds.Image.NAMES, 512) { id, i ->
      setImagePropFromBinary(view, id, buffer, i)
    }
    onAfterUpdateTransaction(view)
  }

  private fun setImagePropFromBinary(view: ReactImageView, id: Int, buffer: IntArray, i: Int) {
    when (id) {
      Id.ACCESSIBLE -> setAccessible(view, readBoolean(buffer, i))
      Id.BORDER_COLOR -> setBorderColor(view, readBoxedInt(buffer, i))
      Id.BORDER_WIDTH -> setBorderWidth(view, readFloat(buffer, i))
      Id.BORDER_RADIUS,
      Id.BORDER_TOP_LEFT_RADIUS,
      Id.BORDER_TOP_RIGHT_RADIUS,
      Id.BORDER_BOTTOM_RIGHT_RADIUS,
      Id.BORDER_BOTTOM_LEFT_RADIUS ->
          setBorderRadius(view, id - Id.BORDER_RADIUS, readDynamic(buffer, i))
      Image.SOURCE -> setSource(view, readStructArray(buffer, i, ::readImageSource))
      Image.HEADERS -> setHeaders(view, readMap(buffer, i))
      Image.DEFAULT_SOURCE -> setDefaultSource(view, DynamicFromObject(readImageProp(buffer, i)))
      Image.LOADING_INDICATOR_SRC ->
          setLoadingIndicatorSource(view, DynamicFromObject(readImageProp(buffer, i)))
      Image.RESIZE_MODE -> setResizeMode(view, readEnum(buffer, i, Image.RESIZE_MODE_VALUES))
      Image.BLUR_RADIUS -> setBlurRadius(view, readFloat(buffer, i))
      Image.TINT_COLOR -> setTintColor(view, readBoxedInt(buffer, i))
      Image.INTERNAL_ANALYTIC_TAG -> setInternal_AnalyticsTag(view, readString(buffer, i))
      Image.RESIZE_METHOD -> setResizeMethod(view, readString(buffer, i))
      Image.RESIZE_MULTIPLIER -> setResizeMultiplier(view, readFloat(buffer, i))
      Image.SHOULD_NOTIFY_LOAD_EVENTS -> setLoadHandlersRegistered(view, readBoolean(buffer, i))
      Image.OVERLAY_COLOR -> setOverlayColor(view, readBoxedInt(buffer, i))
      Image.FADE_DURATION -> setFadeDuration(view, readInt(buffer, i, -1))
      Image.PROGRESSIVE_RENDERING_ENABLED ->
          setProgressiveRenderingEnabled(view, readBoolean(buffer, i))
      Image.ON_LOAD_START,
      Image.ON_PROGRESS,
      Image.ON_LOAD,
      Image.ON_LOAD_END,
      Image.ON_ERROR -> setLoadEventHandler(view, id - Image.ON_LOAD_START, readDynamic(buffer, i))
      else -> setBaseViewPropFromBinary(view, id, buffer, i)
    }
  }

  @ReactProp(name = "accessible")
  public fun setAccessible(view: ReactImageView, accessible: Boolean) {
    view.isFocusable = accessible
  }

  // In JS this is Image.props.source
  @ReactProp(name = "src")
  public fun setSrc(view: ReactImageView, sources: ReadableArray?) {
    setSource(view, sources)
  }

  @ReactProp(name = "source")
  public fun setSource(view: ReactImageView, sources: ReadableArray?) {
    view.setSource(sources)
  }

  @ReactProp(name = "blurRadius")
  public fun setBlurRadius(view: ReactImageView, blurRadius: Float) {
    view.setBlurRadius(blurRadius)
  }

  @Suppress("FunctionName")
  @ReactProp(name = "internal_analyticTag")
  public fun setInternal_AnalyticsTag(view: ReactImageView, analyticTag: String?) {
    if (callerContextFactory != null) {
      view.updateCallerContext(
          callerContextFactory.getOrCreateCallerContext(
              (view.context as ThemedReactContext).moduleName,
              analyticTag,
          ),
      )
    }
  }

  @ReactProp(name = "defaultSource")
  public fun setDefaultSource(view: ReactImageView, source: Dynamic) {
    view.setDefaultSource(imageSourceUri(source))
  }

  @Deprecated(
      "Retained only for binary/source compatibility; the defaultSource prop is now delivered " +
          "through the Dynamic overload.",
  )
  public fun setDefaultSource(view: ReactImageView, source: String?) {
    view.setDefaultSource(source)
  }

  // In JS this is Image.props.loadingIndicatorSource.uri
  @ReactProp(name = "loadingIndicatorSrc")
  public fun setLoadingIndicatorSource(view: ReactImageView, source: Dynamic) {
    view.setLoadingIndicatorSource(imageSourceUri(source))
  }

  @Deprecated(
      "Retained only for binary/source compatibility; the loadingIndicatorSrc prop is now " +
          "delivered through the Dynamic overload.",
  )
  public fun setLoadingIndicatorSource(view: ReactImageView, source: String?) {
    view.setLoadingIndicatorSource(source)
  }

  /**
   * The legacy raw-props path delivers these props as a plain uri string, but the Props 2.0 diffing
   * path (`ImageProps::getDiffProps`) serializes the full ImageSource object. Accept both formats
   * so either pipeline (and either side of a JS/native version skew) keeps working.
   */
  private fun imageSourceUri(source: Dynamic): String? =
      when (source.type) {
        ReadableType.String -> source.asString()
        ReadableType.Map -> source.asMap()?.getString("uri")
        else -> null
      }

  @ReactProp(name = "borderColor", customType = "Color")
  public fun setBorderColor(view: ReactImageView, borderColor: Int?) {
    BackgroundStyleApplicator.setBorderColor(view, LogicalEdge.ALL, borderColor)
  }

  @ReactProp(name = "overlayColor", customType = "Color")
  public fun setOverlayColor(view: ReactImageView, overlayColor: Int?) {
    if (overlayColor == null) {
      view.setOverlayColor(Color.TRANSPARENT)
    } else {
      view.setOverlayColor(overlayColor)
    }
  }

  @ReactProp(name = "borderWidth")
  public fun setBorderWidth(view: ReactImageView, borderWidth: Float) {
    BackgroundStyleApplicator.setBorderWidth(view, LogicalEdge.ALL, borderWidth)
  }

  @ReactPropGroup(
      names =
          [
              ViewProps.BORDER_RADIUS,
              ViewProps.BORDER_TOP_LEFT_RADIUS,
              ViewProps.BORDER_TOP_RIGHT_RADIUS,
              ViewProps.BORDER_BOTTOM_RIGHT_RADIUS,
              ViewProps.BORDER_BOTTOM_LEFT_RADIUS,
          ],
  )
  public fun setBorderRadius(view: ReactImageView, index: Int, rawBorderRadius: Dynamic) {
    val borderRadius = LengthPercentage.setFromDynamic(rawBorderRadius)
    BackgroundStyleApplicator.setBorderRadius(view, BorderRadiusProp.values()[index], borderRadius)
  }

  @Deprecated(
      "Don't use setBorderRadius(view, index, Float) as it was deprecated in React Native 0.88.0.",
  )
  public fun setBorderRadius(view: ReactImageView, index: Int, borderRadius: Float) {
    // Keep a direct body rather than routing a Float through DynamicFromObject:
    // DynamicFromObject(Float).asDouble() throws (boxed Float cannot cast to
    // Double), and setFromDynamic would not map NaN back to null the way the
    // original Float path did.
    val radius =
        if (borderRadius.isNaN()) null
        else LengthPercentage(borderRadius, LengthPercentageType.POINT)
    BackgroundStyleApplicator.setBorderRadius(view, BorderRadiusProp.values()[index], radius)
  }

  @ReactProp(name = ViewProps.RESIZE_MODE)
  public fun setResizeMode(view: ReactImageView, resizeMode: String?) {
    view.setScaleType(toScaleType(resizeMode))
    view.setTileMode(toTileMode(resizeMode))
  }

  @ReactProp(name = ViewProps.RESIZE_METHOD)
  public fun setResizeMethod(view: ReactImageView, resizeMethod: String?) {
    view.setResizeMethod(ImageResizeMethod.parse(resizeMethod))
  }

  @ReactProp(name = "resizeMultiplier")
  public fun setResizeMultiplier(view: ReactImageView, resizeMultiplier: Float) {
    if (resizeMultiplier < 0.01f) {
      FLog.w(ReactConstants.TAG, "Invalid resize multiplier: '$resizeMultiplier'")
    }
    view.setResizeMultiplier(resizeMultiplier)
  }

  @ReactProp(name = "tintColor", customType = "Color")
  public fun setTintColor(view: ReactImageView, tintColor: Int?) {
    if (tintColor == null) {
      view.clearColorFilter()
    } else {
      view.setColorFilter(tintColor, PorterDuff.Mode.SRC_IN)
    }
  }

  @ReactProp(name = "progressiveRenderingEnabled")
  public fun setProgressiveRenderingEnabled(view: ReactImageView, enabled: Boolean) {
    view.setProgressiveRenderingEnabled(enabled)
  }

  @ReactProp(name = "fadeDuration", defaultInt = -1)
  public fun setFadeDuration(view: ReactImageView, durationMs: Int) {
    view.setFadeDuration(durationMs)
  }

  @ReactProp(name = "shouldNotifyLoadEvents")
  public fun setLoadHandlersRegistered(view: ReactImageView, shouldNotifyLoadEvents: Boolean) {
    view.setShouldNotifyLoadEvents(shouldNotifyLoadEvents)
  }

  /**
   * Which load event handlers JS has. With `skipUnhandledImageLoadEventsAndroid` on, the image
   * sends only those load events once any of these props is set; until then it sends all of them.
   */
  @ReactPropGroup(names = ["onLoadStart", "onProgress", "onLoad", "onLoadEnd", "onError"])
  public fun setLoadEventHandler(view: ReactImageView, index: Int, hasHandler: Dynamic) {
    view.setHasLoadEventHandler(
        LOAD_EVENT_TYPES[index],
        hasHandler.type == ReadableType.Boolean && hasHandler.asBoolean(),
    )
  }

  @ReactProp(name = "headers")
  public fun setHeaders(view: ReactImageView, headers: ReadableMap?) {
    if (headers != null) {
      view.setHeaders(headers)
    }
  }

  public override fun getExportedCustomDirectEventTypeConstants(): MutableMap<String, Any> =
      (super.getExportedCustomDirectEventTypeConstants() ?: mutableMapOf<String, Any>()).apply {
        put(
            eventNameForType(ImageLoadEvent.ON_LOAD_START),
            mapOf(REGISTRATION_NAME to ON_LOAD_START),
        )
        put(eventNameForType(ImageLoadEvent.ON_PROGRESS), mapOf(REGISTRATION_NAME to ON_PROGRESS))
        put(eventNameForType(ImageLoadEvent.ON_LOAD), mapOf(REGISTRATION_NAME to ON_LOAD))
        put(eventNameForType(ImageLoadEvent.ON_ERROR), mapOf(REGISTRATION_NAME to ON_ERROR))
        put(eventNameForType(ImageLoadEvent.ON_LOAD_END), mapOf(REGISTRATION_NAME to ON_LOAD_END))
      }

  protected override fun onAfterUpdateTransaction(view: ReactImageView) {
    super.onAfterUpdateTransaction(view)
    view.maybeUpdateView()
  }

  public companion object {
    private val LOAD_EVENT_TYPES =
        intArrayOf(
            ImageLoadEvent.ON_LOAD_START,
            ImageLoadEvent.ON_PROGRESS,
            ImageLoadEvent.ON_LOAD,
            ImageLoadEvent.ON_LOAD_END,
            ImageLoadEvent.ON_ERROR,
        )

    public const val REACT_CLASS: String = "RCTImageView"

    private const val REGISTRATION_NAME: String = "registrationName"
    private const val ON_LOAD_START: String = "onLoadStart"
    private const val ON_PROGRESS: String = "onProgress"
    private const val ON_LOAD: String = "onLoad"
    private const val ON_ERROR: String = "onError"
    private const val ON_LOAD_END: String = "onLoadEnd"
  }
}

/** The value of the Image record at [i] as the map path holds it. */
internal fun readImageProp(buffer: IntArray, i: Int): Any? =
    when (val id = BinaryProps.propId(buffer, i)) {
      Image.SOURCE -> readStructArray(buffer, i, ::readImageSource)
      Image.DEFAULT_SOURCE,
      Image.LOADING_INDICATOR_SRC ->
          if (BinaryProps.tag(buffer, i) == BinaryProps.STRUCT) readImageSource(buffer, i)
          else BinaryProps.readValueCopy(buffer, i)
      Image.CAP_INSETS -> readStruct(buffer, i, ::readEdgeInsets)
      else -> readEnumOrValue(buffer, i, Image.enumValues(id))
    }

private val IMAGE_SOURCE_TYPE_VALUES = arrayOf("invalid", "remote", "local")
private val IMAGE_SOURCE_CACHE_VALUES =
    arrayOf("default", "reload", "force-cache", "only-if-cached")

private fun readImageSource(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> map.putString("type", IMAGE_SOURCE_TYPE_VALUES[buffer[i + 1]])
      1 -> putValue(map, "uri", buffer, i)
      2 -> putValue(map, "bundle", buffer, i)
      3 -> putValue(map, "scale", buffer, i)
      4 -> putValue(map, "width", buffer, i)
      5 -> putValue(map, "height", buffer, i)
      6 -> putValue(map, "body", buffer, i)
      7 -> putValue(map, "method", buffer, i)
      8 -> map.putString("cache", IMAGE_SOURCE_CACHE_VALUES[buffer[i + 1]])
      9 -> putValue(map, "headers", buffer, i)
    }
  }
  return map
}
