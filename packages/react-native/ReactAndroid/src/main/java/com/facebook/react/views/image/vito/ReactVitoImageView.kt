/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Shader
import android.graphics.drawable.Drawable
import android.net.Uri
import android.widget.ImageView
import com.facebook.common.internal.Supplier
import com.facebook.common.internal.Suppliers
import com.facebook.common.logging.FLog
import com.facebook.drawee.drawable.AutoRotateDrawable
import com.facebook.drawee.drawable.ScalingUtils
import com.facebook.fresco.vito.core.ImagePipelineUtils
import com.facebook.fresco.vito.core.VitoImageRequest
import com.facebook.fresco.vito.core.impl.source.ImagePipelineImageSource
import com.facebook.fresco.vito.listener.ForwardingImageListener
import com.facebook.fresco.vito.listener.ImageListener
import com.facebook.fresco.vito.options.ImageOptions
import com.facebook.fresco.vito.source.ImageSource as VitoImageSource
import com.facebook.fresco.vito.source.ImageSourceProvider
import com.facebook.fresco.vito.view.VitoView
import com.facebook.fresco.vito.view.impl.VitoViewImpl2
import com.facebook.imagepipeline.core.ImagePipelineFactory
import com.facebook.imagepipeline.request.ImageRequest
import com.facebook.imagepipeline.request.ImageRequestBuilder
import com.facebook.react.bridge.ReactContext
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.build.ReactBuildConfig
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.modules.fresco.ImageCacheControl
import com.facebook.react.modules.fresco.ReactNetworkImageRequest
import com.facebook.react.uimanager.BackgroundStyleApplicator
import com.facebook.react.uimanager.ImportantForInteractionHelper
import com.facebook.react.uimanager.LengthPercentage
import com.facebook.react.uimanager.LengthPercentageType
import com.facebook.react.uimanager.PointerEvents
import com.facebook.react.uimanager.ReactPointerEventsView
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.style.BorderRadiusProp
import com.facebook.react.uimanager.style.LogicalEdge
import com.facebook.react.util.RNLog
import com.facebook.react.views.image.GlobalImageLoadListener
import com.facebook.react.views.image.ImageLoadEvent
import com.facebook.react.views.image.ImageResizeMethod
import com.facebook.react.views.image.ImageResizeMode
import com.facebook.react.views.imagehelper.ImageSource
import com.facebook.react.views.imagehelper.MultiSourceHelper
import com.facebook.react.views.imagehelper.ResourceDrawableIdHelper
import java.util.LinkedList
import kotlin.math.absoluteValue

private const val TAG = "ReactVitoImageView"
private const val UI_FRAMEWORK = "reactnative"

/**
 * Fresco Vito-backed React Native image view, providing a modern replacement for
 * [com.facebook.react.views.image.ReactImageView].
 */
@SuppressLint("ViewConstructor", "AppCompatCustomView")
@OptIn(UnstableReactNativeAPI::class)
public class ReactVitoImageView(
    context: Context,
    private val globalImageLoadListener: GlobalImageLoadListener?,
    private var callerContext: Any?,
    private val defaultImageOptions: ImageOptions = ImageOptions.create().build(),
    private val imagePrefetcher: PrefetchedResourceProvider<VitoImageRequest>? = null,
    private val doNotLoadOnAttachedToWindow: Boolean = false,
    private val smartFetchEnabled: Supplier<Boolean> = Suppliers.BOOLEAN_FALSE,
    private val smartFetchAnalyticTags: Set<String> = emptySet(),
) : ImageView(context), ReactPointerEventsView {

  private val sources: MutableList<ImageSource> = LinkedList()

  private var isDirty: Boolean = true
  private var defaultImageResId: Int = 0
  private var blurRadius: Float = 0f
  private var overlayColor: Int? = null
  private var loadingImageDrawableResourceName: String? = null
  private var loadingImageDrawable: Drawable? = null
  private var scaleType = ImageResizeMode.defaultValue()
  private var tileMode = ImageResizeMode.defaultTileMode()
  private var resizeMethod = ImageResizeMethod.AUTO
  private var resizeMultiplier = 1f

  private var headers: ReadableMap? = null
  private var analyticTag: String? = null
  private var downloadListenerImageSource: ImageSource? = null
  private var downloadListener: ReactImageDownloadListener? = null
  private var progressiveRenderingEnabled: Boolean? = null
  private var tintColor: Int? = null
  private var fadeDurationMs = 0

  /** Whether the image can be the target of touches. */
  public override var pointerEvents: PointerEvents = PointerEvents.AUTO
    internal set(value) {
      field = value
      ImportantForInteractionHelper.setImageImportantForInteraction(this, value)
    }

  init {
    ImportantForInteractionHelper.setImageImportantForInteraction(this, pointerEvents)
  }

  /** Optional extra [ImageListener] forwarded alongside the view's load event listener. */
  public var additionalImageListener: ImageListener? = null

  private fun fetchListener(primary: ImageListener?): ImageListener? =
      additionalImageListener?.let { ForwardingImageListener(primary, it) } ?: primary

  private fun showPrefetchedImage(): Boolean {
    if (imagePrefetcher == null) {
      return false
    }

    // RELOAD means the caller wants a fresh network fetch - discard any prefetched
    // result and fall through to downloadAndShowImage() which will evict caches.
    val currentSource = sources.firstOrNull()
    if (currentSource?.cacheControl == ImageCacheControl.RELOAD) {
      return false
    }

    val surfaceId = UIManagerHelper.getSurfaceId(this)
    val imageRequest = imagePrefetcher.getPrefetchedResource(surfaceId, id)
    if (imageRequest != null) {
      val downloadListener =
          imageRequest.imageOptions.progressDrawable as? ReactImageDownloadListener
      VitoView.show(imageRequest, callerContext, fetchListener(downloadListener), this)
      return true
    }
    return false
  }

  private fun shouldWaitForSmartFetchLayout(): Boolean {
    if (width > 0 && height > 0 || headers != null || sources.size != 1) {
      return false
    }
    val imageSource = sources.first()
    return ReactVitoSmartFetch.isEligibleSource(
        analyticTag,
        smartFetchAnalyticTags,
        imageSource.cacheControl,
        imageSource.uri,
    ) && smartFetchEnabled.get()
  }

  protected override fun onAttachedToWindow() {
    super.onAttachedToWindow()
    if (!doNotLoadOnAttachedToWindow && !showPrefetchedImage()) {
      if (shouldWaitForSmartFetchLayout()) {
        isDirty = true
      } else {
        downloadAndShowImage() // re-download image if previously cached image was evicted
      }
    }
  }

  /**
   * Updates the Fresco caller context and optional analytics tag used for image attribution and
   * marks the view dirty so the next [maybeUpdateView] call re-fetches with the new context.
   */
  public fun setCallerContext(callerContext: Any?, analyticTag: String? = null) {
    this.callerContext = callerContext
    this.analyticTag = analyticTag
    isDirty = true
  }

  private fun createImageSource(source: ReadableMap?, withDimensions: Boolean): ImageSource? {
    if (source == null) {
      warnImageSource(null)
      return null
    }
    val maybeUri = source.getString("uri")
    if (maybeUri.isNullOrEmpty()) {
      warnImageSource(maybeUri)
      return null
    }
    val cacheControl = imageCacheControlFromString(source.getString("cache"))
    val imageSource =
        if (withDimensions) {
          ImageSource(
              context,
              maybeUri,
              source.getDouble("width"),
              source.getDouble("height"),
              cacheControl,
          )
        } else {
          ImageSource(context, maybeUri, cacheControl = cacheControl)
        }
    if (Uri.EMPTY == imageSource.uri) {
      warnImageSource(maybeUri)
      return null
    }
    return imageSource
  }

  /**
   * Sets the candidate image sources from JS (single or multi-source array), falling back to a
   * transparent placeholder source when empty, and marks the view dirty if the sources changed.
   */
  public fun setSource(sources: ReadableArray?) {
    val tmpSources: MutableList<ImageSource> = LinkedList()
    if (sources != null) {
      val size = sources.size()

      // Optimize for the case where we have just one uri, case in which we don't need the sizes
      val includeDimensions = size > 1
      for (i in 0 until size) {
        val source = sources.getMap(i)
        val imageSource = createImageSource(source, includeDimensions)
        if (imageSource != null) {
          tmpSources.add(imageSource)
        }
      }
    }
    if (tmpSources.isEmpty()) {
      tmpSources.add(ImageSource.getTransparentBitmapImageSource(context))
    }

    // Don't reset sources and dirty node if sources haven't changed
    if (this.sources != tmpSources) {
      this.sources.clear()
      this.sources.addAll(tmpSources)
      isDirty = true
    }
  }

  public fun setDefaultSource(name: String?) {
    val newDefaultRes = ResourceDrawableIdHelper.getResourceDrawableId(context, name)
    if (defaultImageResId != newDefaultRes) {
      defaultImageResId = newDefaultRes
      isDirty = true
    }
  }

  private fun warnImageSource(uri: String?) {
    if (ReactBuildConfig.DEBUG) {
      RNLog.w(context as ReactContext, "ReactVitoImageView: Image source \"$uri\" doesn't exist")
    }
  }

  private fun getSourceImages(): Triple<ImageSource?, ImageSource?, List<ImageSource>> {
    var cachedImageSource: ImageSource? = null
    var diskCacheProbeCandidates: List<ImageSource> = emptyList()
    val imageSource =
        when {
          sources.isEmpty() -> {
            val transparentSource = ImageSource.getTransparentBitmapImageSource(context)
            sources.add(transparentSource)
            transparentSource
          }
          hasMultipleSources() -> {
            val asyncDiskCacheCheckEnabled =
                ReactNativeFeatureFlags.enableAsyncDiskCacheCheckInMultiSourceImageAndroid()
            val multiSource =
                MultiSourceHelper.getBestSourceForSize(
                    width,
                    height,
                    sources,
                    1.0,
                    checkDiskCache = !asyncDiskCacheCheckEnabled,
                )
            cachedImageSource = multiSource.bestResultInCache
            diskCacheProbeCandidates = multiSource.diskCacheProbeCandidates
            multiSource.bestResult
          }
          else -> sources[0]
        }
    return Triple(imageSource, cachedImageSource, diskCacheProbeCandidates)
  }

  private fun hasMultipleSources(): Boolean = sources.size > 1

  public fun setBorderWidth(borderWidth: Float) {
    BackgroundStyleApplicator.setBorderWidth(this, LogicalEdge.ALL, borderWidth)
  }

  public fun setBlurRadius(blurRadius: Float) {
    if (this.blurRadius != blurRadius) {
      this.blurRadius = blurRadius
      isDirty = true
    }
  }

  private fun waitForUpdate(imageSource: ImageSource?): Boolean {
    val shouldResize = ImageOptionsBuilder.shouldResize(imageSource, resizeMethod)
    // If need a resize and the size is not yet set, wait until the layout pass provides one
    return shouldResize && (width <= 0 || height <= 0)
  }

  /**
   * Flushes pending dirty image properties by showing a prefetched resource if available or issuing
   * a Fresco Vito image request once the view has non-zero layout dimensions.
   */
  public fun maybeUpdateView() {
    if (!isDirty) {
      return
    }

    if (width <= 0 || height <= 0) {
      return
    }

    if (isAttachedToWindow && showPrefetchedImage()) {
      return
    }

    val (imageSource) = getSourceImages()

    if (waitForUpdate(imageSource)) {
      return
    }

    downloadAndShowImage()
    isDirty = false
  }

  private fun downloadAndShowImage() {
    val (imageSource, cachedImageSource, diskCacheProbeCandidates) = getSourceImages()
    val cacheControl = imageSource?.cacheControl ?: ImageCacheControl.DEFAULT

    // Evict from all Fresco caches on reload, matching OSS ReactImageView behavior
    if (cacheControl == ImageCacheControl.RELOAD) {
      imageSource?.uri?.let { uri ->
        ImagePipelineFactory.getImagePipelineOrNull()?.evictFromCache(uri)
      }
    }

    val imageOptions =
        ImageOptionsBuilder.create(
                defaultImageOptions,
                imageSource,
                globalImageLoadListener,
                defaultImageResId,
                scaleType,
                loadingImageDrawable,
                width,
                height,
                resizeMultiplier,
                resizeMethod,
                blurRadius,
                tileMode,
                downloadListener,
                overlayColor,
                tintColor,
                progressiveRenderingEnabled,
                fadeDurationMs,
            )
            .build()
    val useSmartFetch =
        imageSource != null &&
            headers == null &&
            sources.size == 1 &&
            ReactVitoSmartFetch.isEligible(
                analyticTag,
                smartFetchAnalyticTags,
                cacheControl,
                imageSource.uri,
                width,
                height,
            ) &&
            smartFetchEnabled.get()

    downloadListenerImageSource = imageSource

    if (useSmartFetch) {
      try {
        val viewport = android.graphics.Rect(0, 0, width, height)
        val imageRequest =
            ReactVitoSmartFetch.createImageRequest(
                resources,
                imageSource.uri,
                imageOptions,
                viewport,
                callerContext,
            )
        VitoViewImpl2.show(
            imageRequest,
            callerContext,
            fetchListener(downloadListener),
            null,
            this,
            uiFramework = UI_FRAMEWORK,
        )
        return
      } catch (exception: Exception) {
        FLog.w(TAG, "SmartFetch render failed; using classic Vito", exception)
      }
    }

    val higherResSource =
        imageSource?.uri?.let { imageSourceUri ->
          if (cacheControl == ImageCacheControl.ONLY_IF_CACHED) {
            buildOnlyIfCachedSource(imageSourceUri)
          } else {
            buildUriSource(imageSourceUri, cacheControl)
          }
        }
    val memoryCacheSource = cachedImageSource?.uri?.let { uri -> ImageSourceProvider.forUri(uri) }
    val diskCacheSource =
        if (diskCacheProbeCandidates.isEmpty()) {
          null
        } else {
          val probeSources =
              Array<VitoImageSource>(diskCacheProbeCandidates.size) { index ->
                buildOnlyIfCachedSource(diskCacheProbeCandidates[index].uri)
              }
          ImageSourceProvider.firstAvailable(*probeSources)
        }
    val lowerResSource =
        when {
          memoryCacheSource != null && diskCacheSource != null ->
              ImageSourceProvider.increasingQuality(memoryCacheSource, diskCacheSource)
          diskCacheSource != null -> diskCacheSource
          else -> memoryCacheSource
        }
    val source =
        when {
          higherResSource == null -> ImageSourceProvider.forUri(cachedImageSource?.uri)
          cacheControl == ImageCacheControl.ONLY_IF_CACHED -> higherResSource
          lowerResSource == null -> higherResSource
          else -> ImageSourceProvider.increasingQuality(lowerResSource, higherResSource)
        }

    VitoView.show(
        source,
        imageOptions,
        callerContext,
        fetchListener(downloadListener),
        this,
        null,
        "reactnative",
    )
  }

  protected override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
    super.onSizeChanged(w, h, oldw, oldh)
    if (w > 0 && h > 0) {
      isDirty = isDirty || hasMultipleSources()
      maybeUpdateView()
    }
  }

  // Disable rasterizing to offscreen layer in order to preserve background effects like box-shadow
  // or outline which may draw outside of bounds.
  public override fun hasOverlappingRendering(): Boolean = false

  public fun setBorderColor(borderColor: Int?) {
    BackgroundStyleApplicator.setBorderColor(this, LogicalEdge.ALL, borderColor)
  }

  public fun setOverlayColor(overlayColor: Int?) {
    if (this.overlayColor != overlayColor) {
      this.overlayColor = overlayColor
      isDirty = true
    }
  }

  public fun setBorderRadius(borderCornerRadius: Float) {
    val radius =
        if (borderCornerRadius.isNaN()) null
        else LengthPercentage(borderCornerRadius, LengthPercentageType.POINT)
    BackgroundStyleApplicator.setBorderRadius(this, BorderRadiusProp.BORDER_RADIUS, radius)
  }

  @Suppress("EnumValuesSoftDeprecate")
  public fun setBorderRadius(borderRadius: Float, position: Int) {
    val radius =
        if (borderRadius.isNaN()) null
        else LengthPercentage(borderRadius, LengthPercentageType.POINT)
    BackgroundStyleApplicator.setBorderRadius(this, BorderRadiusProp.values()[position], radius)
  }

  public fun setScaleType(scaleType: ScalingUtils.ScaleType) {
    if (this.scaleType !== scaleType) {
      this.scaleType = scaleType
      isDirty = true
    }
  }

  public fun setTileMode(tileMode: Shader.TileMode) {
    if (this.tileMode != tileMode) {
      this.tileMode = tileMode
      isDirty = true
    }
  }

  public fun setResizeMethod(resizeMethod: ImageResizeMethod) {
    if (this.resizeMethod != resizeMethod) {
      this.resizeMethod = resizeMethod
      isDirty = true
    }
  }

  public fun setResizeMultiplier(resizeMultiplier: Float) {
    val isNewMultiplier = (this.resizeMultiplier - resizeMultiplier).absoluteValue > 0.0001f
    if (isNewMultiplier) {
      this.resizeMultiplier = resizeMultiplier
      isDirty = true
    }
  }

  public fun setLoadingIndicatorSource(name: String?) {
    if (loadingImageDrawableResourceName != name) {
      loadingImageDrawableResourceName = name
      val drawable = ResourceDrawableIdHelper.getResourceDrawable(context, name)
      val animatedDrawable = drawable?.let { AutoRotateDrawable(it, 1_000) }
      loadingImageDrawable = animatedDrawable
      isDirty = true
    }
  }

  public override fun setBackgroundColor(backgroundColor: Int) {
    BackgroundStyleApplicator.setBackgroundColor(this, backgroundColor)
  }

  protected override fun onDraw(canvas: Canvas) {
    BackgroundStyleApplicator.clipToPaddingBoxWithAntiAliasing(this, canvas) {
      try {
        super.onDraw(canvas)
      } catch (e: RuntimeException) {
        // Only provide updates if downloadListener is set (shouldNotify is true)
        if (downloadListener != null) {
          val eventDispatcher = UIManagerHelper.getEventDispatcher(context as ReactContext)
          eventDispatcher?.dispatchEvent(
              ImageLoadEvent.createErrorEvent(UIManagerHelper.getSurfaceId(this), id, e),
          )
        }
      }
    }
  }

  /**
   * Enables or disables dispatching React Native [ImageLoadEvent] callbacks (`onLoadStart`,
   * `onProgress`, `onLoad`, `onError`, `onLoadEnd`) for this view's image loads.
   */
  public fun setShouldNotifyLoadEvents(shouldNotify: Boolean) {
    // Skip update if shouldNotify is already in sync with the download listener
    if (shouldNotify == (downloadListener != null)) {
      return
    }
    isDirty = true
    if (!shouldNotify) {
      downloadListener = null
      return
    }
    val eventDispatcher = UIManagerHelper.getEventDispatcher(context as ReactContext)
    if (eventDispatcher == null) {
      if (ReactBuildConfig.DEBUG) {
        RNLog.e(context as ReactContext, "ReactVitoImageView: Unable to obtain EventDispatcher")
      }
      downloadListener = null
      return
    }
    downloadListener =
        ImagePrefetcherDownloadListener(
            UIManagerHelper.getSurfaceId(this),
            getId(),
            eventDispatcher,
            downloadListenerImageSource,
        )
  }

  public fun setProgressiveRenderingEnabled(enabled: Boolean?) {
    progressiveRenderingEnabled = enabled
    // no worth marking as dirty if it already rendered..
  }

  public fun setHeaders(headers: ReadableMap?) {
    this.headers = headers
  }

  public fun setTintColor(tintColor: Int?) {
    if (this.tintColor != tintColor) {
      this.tintColor = tintColor
      isDirty = true
    }
  }

  public fun setFadeDuration(durationMs: Int) {
    fadeDurationMs = durationMs
    // no need to invalidate
  }

  /** Releases the active Fresco Vito image request and drawable associated with this view. */
  public fun release() {
    VitoView.release(this)
  }

  private fun buildUriSource(
      uri: Uri,
      cacheControl: ImageCacheControl,
  ): VitoImageSource {
    return if (headers != null || cacheControl != ImageCacheControl.DEFAULT) {
      buildNetworkSource(uri, headers, cacheControl)
    } else {
      ImageSourceProvider.forUri(uri)
    }
  }

  private fun buildNetworkSource(
      uri: Uri,
      headers: ReadableMap?,
      cacheControl: ImageCacheControl,
  ): ImagePipelineImageSource {
    return object : ImagePipelineImageSource {
      override val imageUri: Uri = uri
      override val extras: Map<String, Any>? = null

      override fun maybeExtractFinalImageRequest(
          imagePipelineUtils: ImagePipelineUtils,
          imageOptions: ImageOptions,
      ): ImageRequest? {
        val baseRequest = imagePipelineUtils.buildImageRequest(uri, imageOptions) ?: return null
        return ReactNetworkImageRequest.fromBuilderWithHeaders(
            ImageRequestBuilder.fromRequest(baseRequest),
            headers,
            cacheControl,
        )
      }
    }
  }

  /**
   * Build a cache-only [ImagePipelineImageSource] that restricts the pipeline to
   * [ImageRequest.RequestLevel.DISK_CACHE]. This avoids synchronous disk I/O (`isInDiskCacheSync`)
   * on the UI thread and TOCTOU races from manual cache checks, letting the pipeline handle cache
   * lookup asynchronously. If the image is not cached, the pipeline will report a failure through
   * the download listener.
   */
  private fun buildOnlyIfCachedSource(uri: Uri): ImagePipelineImageSource =
      object : ImagePipelineImageSource {
        override val imageUri: Uri = uri
        override val extras: Map<String, Any>? = null

        override fun maybeExtractFinalImageRequest(
            imagePipelineUtils: ImagePipelineUtils,
            imageOptions: ImageOptions,
        ): ImageRequest? {
          val baseRequest = imagePipelineUtils.buildImageRequest(uri, imageOptions) ?: return null
          return ImageRequestBuilder.fromRequest(baseRequest)
              .setLowestPermittedRequestLevel(ImageRequest.RequestLevel.DISK_CACHE)
              .build()
        }

        override fun getRequestLevelForFetch(): ImageRequest.RequestLevel =
            ImageRequest.RequestLevel.DISK_CACHE
      }
}
