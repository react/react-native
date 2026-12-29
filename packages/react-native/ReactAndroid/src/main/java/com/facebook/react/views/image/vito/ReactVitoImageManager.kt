/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import com.facebook.common.internal.Supplier
import com.facebook.common.internal.Suppliers
import com.facebook.common.logging.FLog
import com.facebook.fresco.vito.view.VitoView
import com.facebook.react.bridge.JSApplicationIllegalArgumentException
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.common.ReactConstants
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.mapbuffer.MapBuffer
import com.facebook.react.module.annotations.ReactModule
import com.facebook.react.uimanager.PointerEvents
import com.facebook.react.uimanager.SimpleViewManager
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.ViewProps
import com.facebook.react.uimanager.annotations.ReactProp
import com.facebook.react.uimanager.annotations.ReactPropGroup
import com.facebook.react.views.image.GlobalImageLoadListener
import com.facebook.react.views.image.ImageLoadEvent
import com.facebook.react.views.image.ImageResizeMethod
import com.facebook.react.views.image.ImageResizeMode
import com.facebook.react.views.image.ReactCallerContextFactory

/** ViewManager for [ReactVitoImageView], the Fresco Vito-backed React Native image view. */
@ReactModule(name = ReactVitoImageManager.REACT_CLASS)
@OptIn(UnstableReactNativeAPI::class)
public class ReactVitoImageManager
@JvmOverloads
public constructor(
    private val globalImageLoadListener: GlobalImageLoadListener? = null,
    callerContextFactory: ReactCallerContextFactory? = null,
) : SimpleViewManager<ReactVitoImageView>() {

  private val callerContextFactory: ReactCallerContextFactory =
      callerContextFactory ?: FALLBACK_CALLER_CONTEXT_FACTORY
  private var useVisibilityCallbacksForLogging = Suppliers.BOOLEAN_FALSE

  private var smartFetchEnabled: Supplier<Boolean> = Suppliers.BOOLEAN_FALSE
  private var smartFetchAnalyticTags: Set<String> = emptySet()

  private val imagePrefetcher: ImagePrefetcher? =
      if (experimental_isPrefetchingEnabled()) ImagePrefetcher(this.callerContextFactory) else null
  /** When true, skips triggering an image load during [ReactVitoImageView.onAttachedToWindow]. */
  public var doNotLoadOnAttachedToWindow: Boolean = false

  /** Configures whether `setIsVisible_EXPERIMENTAL` commands are forwarded to Vito drawables. */
  public fun setUseVisibilityCallbacksForLogging(
      useVisibilityCallbacksForLogging: Supplier<Boolean>,
  ) {
    this.useVisibilityCallbacksForLogging = useVisibilityCallbacksForLogging
  }

  /** Configures a dynamic gate controlling whether eligible network images use Vito Smart Fetch. */
  public fun setSmartFetchEnabled(smartFetchEnabled: Supplier<Boolean>) {
    this.smartFetchEnabled = smartFetchEnabled
  }

  /** Sets the allowlist of `internal_analyticTag` values eligible for Vito Smart Fetch. */
  public fun setSmartFetchAnalyticTags(smartFetchAnalyticTags: Set<String>) {
    this.smartFetchAnalyticTags = smartFetchAnalyticTags
  }

  public override fun createViewInstance(
      context: ThemedReactContext,
  ): ReactVitoImageView =
      ReactVitoImageView(
          context,
          globalImageLoadListener,
          callerContextFactory.getOrCreateCallerContext(context.moduleName, null),
          imagePrefetcher = imagePrefetcher,
          doNotLoadOnAttachedToWindow = doNotLoadOnAttachedToWindow,
          smartFetchEnabled = Supplier { smartFetchEnabled.get() },
          smartFetchAnalyticTags = smartFetchAnalyticTags,
      )

  public override fun getName(): String = REACT_CLASS

  @ReactProp(name = "accessible")
  public fun setAccessible(view: ReactVitoImageView, accessible: Boolean) {
    view.isFocusable = accessible
  }

  @ReactProp(name = ViewProps.POINTER_EVENTS)
  public fun setPointerEvents(view: ReactVitoImageView, pointerEvents: String?) {
    view.pointerEvents = PointerEvents.parsePointerEvents(pointerEvents)
  }

  // In JS this is Image.props.source
  @ReactProp(name = "src")
  public fun setSrc(view: ReactVitoImageView, sources: ReadableArray?) {
    view.setSource(sources)
  }

  @ReactProp(name = "source")
  public fun setSource(view: ReactVitoImageView, sources: ReadableArray?) {
    view.setSource(sources)
  }

  @ReactProp(name = "blurRadius")
  public fun setBlurRadius(view: ReactVitoImageView, blurRadius: Float) {
    view.setBlurRadius(blurRadius)
  }

  @ReactProp(name = "internal_analyticTag")
  public fun setInternalAnalyticsTag(view: ReactVitoImageView, analyticTag: String?) {
    view.setCallerContext(
        callerContextFactory.getOrCreateCallerContext(
            (view.context as ThemedReactContext).moduleName,
            analyticTag,
        ),
        analyticTag,
    )
  }

  @ReactProp(name = "defaultSource")
  public fun setDefaultSource(view: ReactVitoImageView, source: String?) {
    view.setDefaultSource(source)
  }

  @ReactProp(name = "loadingIndicatorSrc")
  public fun setLoadingIndicatorSource(view: ReactVitoImageView, source: String?) {
    view.setLoadingIndicatorSource(source)
  }

  @ReactProp(name = "borderColor", customType = "Color")
  public fun setBorderColor(view: ReactVitoImageView, borderColor: Int?) {
    view.setBorderColor(borderColor)
  }

  @ReactProp(name = "overlayColor", customType = "Color")
  public fun setOverlayColor(view: ReactVitoImageView, overlayColor: Int?) {
    view.setOverlayColor(overlayColor)
  }

  @ReactProp(name = "borderWidth")
  public fun setBorderWidth(view: ReactVitoImageView, borderWidth: Float) {
    view.setBorderWidth(borderWidth)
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
      defaultFloat = Float.NaN,
  )
  public fun setBorderRadius(view: ReactVitoImageView, index: Int, borderRadius: Float) {
    view.setBorderRadius(borderRadius, index)
  }

  @ReactProp(name = ViewProps.RESIZE_MODE)
  public fun setResizeMode(view: ReactVitoImageView, resizeMode: String?) {
    view.setScaleType(ImageResizeMode.toScaleType(resizeMode))
    view.setTileMode(ImageResizeMode.toTileMode(resizeMode))
  }

  @ReactProp(name = ViewProps.RESIZE_METHOD)
  public fun setResizeMethod(view: ReactVitoImageView, resizeMethod: String?) {
    view.setResizeMethod(ImageResizeMethod.parse(resizeMethod))
  }

  @ReactProp(name = "resizeMultiplier")
  public fun setResizeMultiplier(view: ReactVitoImageView, resizeMultiplier: Float) {
    if (resizeMultiplier < 0.01f) {
      FLog.w(ReactConstants.TAG, "Invalid resize multiplier: '$resizeMultiplier'")
    }
    view.setResizeMultiplier(resizeMultiplier)
  }

  @ReactProp(name = "tintColor", customType = "Color")
  public fun setTintColor(view: ReactVitoImageView, tintColor: Int?) {
    view.setTintColor(tintColor)
  }

  @ReactProp(name = "progressiveRenderingEnabled")
  public fun setProgressiveRenderingEnabled(view: ReactVitoImageView, enabled: Boolean?) {
    view.setProgressiveRenderingEnabled(enabled)
  }

  @ReactProp(name = "fadeDuration")
  public fun setFadeDuration(view: ReactVitoImageView, durationMs: Int) {
    view.setFadeDuration(durationMs)
  }

  @ReactProp(name = "shouldNotifyLoadEvents")
  public fun setLoadHandlersRegistered(view: ReactVitoImageView, shouldNotifyLoadEvents: Boolean) {
    view.setShouldNotifyLoadEvents(shouldNotifyLoadEvents)
  }

  @ReactProp(name = "headers")
  public fun setHeaders(view: ReactVitoImageView, headers: ReadableMap?) {
    view.setHeaders(headers)
  }

  public override fun getCommandsMap(): Map<String, Int> = COMMANDS_MAP

  @Deprecated("Deprecated in Java")
  public override fun receiveCommand(
      view: ReactVitoImageView,
      commandId: Int,
      args: ReadableArray?,
  ) {
    if (commandId == CMD_SET_IS_VISIBLE_EXPERIMENTAL) {
      handleSetIsVisibleCommand(view, args)
    }
  }

  public override fun receiveCommand(
      view: ReactVitoImageView,
      commandId: String,
      args: ReadableArray?,
  ) {
    if (commandId == SET_IS_VISIBLE_EXPERIMENTAL_KEY) {
      handleSetIsVisibleCommand(view, args)
    }
  }

  private fun handleSetIsVisibleCommand(view: ReactVitoImageView, args: ReadableArray?) {
    if (!useVisibilityCallbacksForLogging.get()) {
      return
    }

    if (args == null || args.size() == 0) {
      throw JSApplicationIllegalArgumentException(
          "Illegal number of arguments for '$SET_IS_VISIBLE_EXPERIMENTAL_KEY' command",
      )
    }

    val visible = args.getBoolean(0)
    val timestampMs = if (args.size() > 1) args.getDouble(1) else null
    handleViewVisibilityUpdate(view, visible, timestampMs)
  }

  @Suppress("UNUSED_PARAMETER") // Remove when timestamp is used
  private fun handleViewVisibilityUpdate(
      view: ReactVitoImageView,
      visible: Boolean,
      timestampMs: Double?,
  ) {
    val drawable = VitoView.getDrawable(view) ?: return
    drawable.reportVisible(visible)
  }

  public override fun getExportedCustomDirectEventTypeConstants(): Map<String, Any> {
    val baseEventTypeConstants: MutableMap<String, Any>? =
        super.exportedCustomDirectEventTypeConstants

    val eventTypeConstants = baseEventTypeConstants ?: mutableMapOf()
    eventTypeConstants.putAll(CUSTOM_EVENT_MAPPING)

    return eventTypeConstants
  }

  protected override fun onAfterUpdateTransaction(view: ReactVitoImageView) {
    super.onAfterUpdateTransaction(view)
    view.maybeUpdateView()
  }

  public override fun onDropViewInstance(view: ReactVitoImageView) {
    super.onDropViewInstance(view)
    imagePrefetcher?.discardPrefetchedResource(UIManagerHelper.getSurfaceId(view), view.id)
    view.release()
  }

  public override fun experimental_prefetchResources(
      surfaceId: Int,
      reactContext: ThemedReactContext,
      params: MapBuffer,
  ) {
    imagePrefetcher?.prefetchResources(surfaceId, reactContext, params)
  }

  public companion object {
    public const val REACT_CLASS: String = "RCTImageView"
    private const val CMD_SET_IS_VISIBLE_EXPERIMENTAL = 1
    private const val SET_IS_VISIBLE_EXPERIMENTAL_KEY = "setIsVisible_EXPERIMENTAL"

    private val FALLBACK_CALLER_CONTEXT_FACTORY =
        ReactCallerContextFactory { surfaceName: String?, analyticTag: String? ->
          "ReactNativeVito:${surfaceName.orEmpty()}:${analyticTag.orEmpty()}"
        }
    private val COMMANDS_MAP: Map<String, Int> =
        mapOf(SET_IS_VISIBLE_EXPERIMENTAL_KEY to CMD_SET_IS_VISIBLE_EXPERIMENTAL)
    private val CUSTOM_EVENT_MAPPING: Map<String, Map<String, String>> =
        mapOf(
            ImageLoadEvent.eventNameForType(ImageLoadEvent.ON_LOAD_START) to
                mapOf("registrationName" to "onLoadStart"),
            ImageLoadEvent.eventNameForType(ImageLoadEvent.ON_PROGRESS) to
                mapOf("registrationName" to "onProgress"),
            ImageLoadEvent.eventNameForType(ImageLoadEvent.ON_LOAD) to
                mapOf("registrationName" to "onLoad"),
            ImageLoadEvent.eventNameForType(ImageLoadEvent.ON_ERROR) to
                mapOf("registrationName" to "onError"),
            ImageLoadEvent.eventNameForType(ImageLoadEvent.ON_LOAD_END) to
                mapOf("registrationName" to "onLoadEnd"),
        )
  }
}
