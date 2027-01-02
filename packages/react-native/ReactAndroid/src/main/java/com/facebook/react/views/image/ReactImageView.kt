/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION") // GenericDraweeView is deprecated

package com.facebook.react.views.image

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapShader
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.Rect
import android.graphics.Shader
import android.graphics.Shader.TileMode
import android.graphics.drawable.Animatable
import android.graphics.drawable.Drawable
import android.net.Uri
import android.view.View
import com.facebook.common.internal.Supplier
import com.facebook.common.references.CloseableReference
import com.facebook.common.util.UriUtil
import com.facebook.datasource.DataSource
import com.facebook.datasource.FirstAvailableDataSourceSupplier
import com.facebook.datasource.IncreasingQualityDataSourceSupplier
import com.facebook.drawee.backends.pipeline.Fresco
import com.facebook.drawee.backends.pipeline.PipelineDraweeController
import com.facebook.drawee.controller.AbstractDraweeControllerBuilder
import com.facebook.drawee.controller.ControllerListener
import com.facebook.drawee.controller.ForwardingControllerListener
import com.facebook.drawee.drawable.AutoRotateDrawable
import com.facebook.drawee.drawable.ScalingUtils
import com.facebook.drawee.generic.GenericDraweeHierarchyBuilder
import com.facebook.drawee.generic.RoundingParams
import com.facebook.drawee.view.GenericDraweeView
import com.facebook.imagepipeline.bitmaps.PlatformBitmapFactory
import com.facebook.imagepipeline.common.ResizeOptions
import com.facebook.imagepipeline.common.RotationOptions
import com.facebook.imagepipeline.core.DownsampleMode
import com.facebook.imagepipeline.image.CloseableImage
import com.facebook.imagepipeline.image.ImageInfo
import com.facebook.imagepipeline.postprocessors.IterativeBoxBlurPostProcessor
import com.facebook.imagepipeline.request.BasePostprocessor
import com.facebook.imagepipeline.request.ImageRequest
import com.facebook.imagepipeline.request.ImageRequest.RequestLevel
import com.facebook.imagepipeline.request.ImageRequestBuilder
import com.facebook.imagepipeline.request.Postprocessor
import com.facebook.react.bridge.ReactContext
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.annotations.VisibleForTesting
import com.facebook.react.common.build.ReactBuildConfig
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeNewArchitectureFeatureFlags
import com.facebook.react.modules.fresco.ImageCacheControl
import com.facebook.react.modules.fresco.ReactNetworkImageRequest
import com.facebook.react.uimanager.BackgroundStyleApplicator
import com.facebook.react.uimanager.LengthPercentage
import com.facebook.react.uimanager.LengthPercentageType
import com.facebook.react.uimanager.PixelUtil.dpToPx
import com.facebook.react.uimanager.PixelUtil.pxToDp
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.style.BorderRadiusProp
import com.facebook.react.uimanager.style.LogicalEdge
import com.facebook.react.util.RNLog
import com.facebook.react.views.image.ImageLoadEvent.Companion.createErrorEvent
import com.facebook.react.views.image.ImageLoadEvent.Companion.createLoadEndEvent
import com.facebook.react.views.image.ImageLoadEvent.Companion.createLoadEvent
import com.facebook.react.views.image.ImageLoadEvent.Companion.createLoadStartEvent
import com.facebook.react.views.image.ImageLoadEvent.Companion.createProgressEvent
import com.facebook.react.views.image.ImageResizeMode.defaultTileMode
import com.facebook.react.views.image.ImageResizeMode.defaultValue
import com.facebook.react.views.image.MultiPostprocessor.Companion.from
import com.facebook.react.views.imagehelper.ImageSource
import com.facebook.react.views.imagehelper.ImageSource.Companion.getTransparentBitmapImageSource
import com.facebook.react.views.imagehelper.MultiSourceHelper.getBestSourceForSize
import com.facebook.react.views.imagehelper.ResourceDrawableIdHelper
import kotlin.math.abs

/**
 * Wrapper class around Fresco's GenericDraweeView, enabling persisting props across multiple view
 * update and consistent processing of both static and network images.
 */
@OptIn(UnstableReactNativeAPI::class)
public class ReactImageView(
    context: Context,
    private val draweeControllerBuilder: AbstractDraweeControllerBuilder<*, *, *, *>,
    private val globalImageLoadListener: GlobalImageLoadListener?,
    private var callerContext: Any?,
) : GenericDraweeView(context, GenericDraweeHierarchyBuilder(context.resources).build()) {

  private val sources: MutableList<ImageSource> = mutableListOf()
  internal var imageSource: ImageSource? = null
  private var cachedImageSource: ImageSource? = null
  private var diskCacheProbeCandidates: List<ImageSource> = emptyList()
  private var defaultImageDrawable: Drawable? = null
  private var loadingImageDrawable: Drawable? = null
  private var overlayColor = 0
  private var scaleType = defaultValue()
  private var tileMode = defaultTileMode()
  private var isDirty = false
  private var tilePostprocessor: TilePostprocessor? = null
  private var iterativeBoxBlurPostProcessor: IterativeBoxBlurPostProcessor? = null
  private var downloadListener: ReactImageDownloadListener<ImageInfo>? = null
  // Bits (1 shl event type) of the load events that JS has handlers for, valid once JS has set any
  // load event handler prop. Until then, every load event is sent.
  private var loadEventHandlers = 0
  private var hasLoadEventHandlerProps = false
  private var controllerForTesting: ControllerListener<ImageInfo>? = null
  private var fadeDurationMs = -1
  private var progressiveRenderingEnabled = false
  private var headers: ReadableMap? = null
  private var resizeMultiplier = 1.0f
  private var resizeMethod = ImageResizeMethod.AUTO
  internal var excludedFromKeyboardFocus = false

  init {
    // Workaround Android bug where ImageView visibility is not propagated to the Drawable, so you
    // have to manually update visibility. Will be resolved once we move to VitoView.
    setLegacyVisibilityHandlingEnabled(true)
  }

  public fun updateCallerContext(callerContext: Any?) {
    if (this.callerContext != callerContext) {
      this.callerContext = callerContext
      isDirty = true
    }
  }

  internal fun setHasLoadEventHandler(
      @ImageLoadEvent.ImageEventType eventType: Int,
      hasHandler: Boolean,
  ) {
    hasLoadEventHandlerProps = true
    loadEventHandlers =
        if (hasHandler) {
          loadEventHandlers or (1 shl eventType)
        } else {
          loadEventHandlers and (1 shl eventType).inv()
        }
  }

  // Each event that JS gets runs React's event dispatch, even when nothing listens to it.
  private fun shouldDispatchLoadEvent(@ImageLoadEvent.ImageEventType eventType: Int): Boolean =
      !ReactNativeFeatureFlags.skipUnhandledImageLoadEventsAndroid() ||
          !hasLoadEventHandlerProps ||
          (loadEventHandlers and (1 shl eventType)) != 0

  public fun setShouldNotifyLoadEvents(shouldNotify: Boolean) {
    // Skip update if shouldNotify is already in sync with the download listener
    if (shouldNotify == (downloadListener != null)) {
      return
    }

    if (!shouldNotify) {
      downloadListener = null
    } else {
      val eventDispatcher = UIManagerHelper.getEventDispatcher((context as ReactContext))
      downloadListener =
          object : ReactImageDownloadListener<ImageInfo>() {
            override fun onProgressChange(loaded: Int, total: Int) {
              // TODO: Somehow get image size and convert `loaded` and `total` to image bytes.
              if (
                  eventDispatcher == null ||
                      imageSource == null ||
                      !shouldDispatchLoadEvent(ImageLoadEvent.ON_PROGRESS)
              ) {
                return
              }
              // TODO: Somehow get image size and convert `loaded` and `total` to image bytes.
              eventDispatcher.dispatchEvent(
                  createProgressEvent(
                      UIManagerHelper.getSurfaceId(this@ReactImageView),
                      id,
                      imageSource?.source,
                      loaded,
                      total,
                  ),
              )
            }

            override fun onSubmit(id: String, callerContext: Any?) {
              if (
                  eventDispatcher == null || !shouldDispatchLoadEvent(ImageLoadEvent.ON_LOAD_START)
              ) {
                return
              }
              eventDispatcher.dispatchEvent(
                  createLoadStartEvent(UIManagerHelper.getSurfaceId(this@ReactImageView), getId()),
              )
            }

            override fun onFinalImageSet(
                id: String,
                imageInfo: ImageInfo?,
                animatable: Animatable?,
            ) {
              if (imageInfo != null && imageSource != null && eventDispatcher != null) {
                if (shouldDispatchLoadEvent(ImageLoadEvent.ON_LOAD)) {
                  eventDispatcher.dispatchEvent(
                      createLoadEvent(
                          UIManagerHelper.getSurfaceId(this@ReactImageView),
                          getId(),
                          imageSource?.source,
                          imageInfo.width,
                          imageInfo.height,
                      ),
                  )
                }
                if (shouldDispatchLoadEvent(ImageLoadEvent.ON_LOAD_END)) {
                  eventDispatcher.dispatchEvent(
                      createLoadEndEvent(
                          UIManagerHelper.getSurfaceId(this@ReactImageView),
                          getId(),
                      ),
                  )
                }
              }
            }

            override fun onFailure(id: String, throwable: Throwable) {
              if (eventDispatcher == null || !shouldDispatchLoadEvent(ImageLoadEvent.ON_ERROR)) {
                return
              }
              eventDispatcher.dispatchEvent(
                  createErrorEvent(
                      UIManagerHelper.getSurfaceId(this@ReactImageView),
                      getId(),
                      throwable,
                  ),
              )
            }
          }
    }
    isDirty = true
  }

  public fun setBlurRadius(blurRadius: Float) {
    // Divide `blurRadius` by 2 to more closely match other platforms.
    val pixelBlurRadius = blurRadius.dpToPx().toInt() / 2
    iterativeBoxBlurPostProcessor =
        if (pixelBlurRadius == 0) {
          null
        } else {
          IterativeBoxBlurPostProcessor(2, pixelBlurRadius)
        }
    isDirty = true
  }

  public override fun setBackgroundColor(backgroundColor: Int) {
    BackgroundStyleApplicator.setBackgroundColor(this, backgroundColor)
  }

  public fun setBorderColor(borderColor: Int) {
    BackgroundStyleApplicator.setBorderColor(this, LogicalEdge.ALL, borderColor)
  }

  public fun setOverlayColor(overlayColor: Int) {
    if (this.overlayColor != overlayColor) {
      this.overlayColor = overlayColor
      isDirty = true
    }
  }

  public fun setBorderWidth(borderWidth: Float) {
    BackgroundStyleApplicator.setBorderWidth(this, LogicalEdge.ALL, borderWidth)
  }

  public fun setBorderRadius(borderRadius: Float) {
    val radius =
        if (borderRadius.isNaN()) null
        else LengthPercentage(borderRadius.pxToDp(), LengthPercentageType.POINT)
    BackgroundStyleApplicator.setBorderRadius(this, BorderRadiusProp.BORDER_RADIUS, radius)
  }

  public fun setBorderRadius(borderRadius: Float, position: Int) {
    val radius =
        if (borderRadius.isNaN()) null
        else LengthPercentage(borderRadius.pxToDp(), LengthPercentageType.POINT)
    BackgroundStyleApplicator.setBorderRadius(this, BorderRadiusProp.values()[position], radius)
  }

  public fun setScaleType(scaleType: ScalingUtils.ScaleType) {
    if (this.scaleType !== scaleType) {
      this.scaleType = scaleType
      isDirty = true
    }
  }

  public fun setTileMode(tileMode: TileMode) {
    if (this.tileMode != tileMode) {
      this.tileMode = tileMode
      tilePostprocessor = if (isTiled) TilePostprocessor() else null
      isDirty = true
    }
  }

  public fun setResizeMethod(resizeMethod: ImageResizeMethod) {
    if (this.resizeMethod != resizeMethod) {
      this.resizeMethod = resizeMethod
      isDirty = true
    }
  }

  public fun setResizeMultiplier(multiplier: Float) {
    val isNewMultiplier = abs((resizeMultiplier - multiplier).toDouble()) > 0.0001f
    if (isNewMultiplier) {
      resizeMultiplier = multiplier
      isDirty = true
    }
  }

  public fun setSource(sources: ReadableArray?) {
    val tmpSources = mutableListOf<ImageSource>()

    if (sources == null || sources.size() == 0) {
      tmpSources.add(getTransparentBitmapImageSource(context))
    } else if (sources.size() == 1) {
      // Optimize for the case where we have just one uri, case in which we don't need the sizes
      val source = checkNotNull(sources.getMap(0))
      val cacheControl = computeCacheControl(source.getString("cache"))
      var imageSource = ImageSource(context, source.getString("uri"), cacheControl = cacheControl)
      if (Uri.EMPTY == imageSource.uri) {
        warnImageSource(source.getString("uri"))
        imageSource = getTransparentBitmapImageSource(context)
      }
      tmpSources.add(imageSource)
    } else {
      for (idx in 0 until sources.size()) {
        val source = sources.getMap(idx) ?: continue
        val cacheControl = computeCacheControl(source.getString("cache"))
        var imageSource =
            ImageSource(
                context,
                source.getString("uri"),
                source.getDouble("width"),
                source.getDouble("height"),
                cacheControl,
            )
        if (Uri.EMPTY == imageSource.uri) {
          warnImageSource(source.getString("uri"))
          imageSource = getTransparentBitmapImageSource(context)
        }
        tmpSources.add(imageSource)
      }
    }

    // Don't reset sources and dirty node if sources haven't changed
    if (this.sources == tmpSources) {
      return
    }

    this.sources.clear()
    this.sources.addAll(tmpSources)
    isDirty = true
  }

  private fun computeCacheControl(cacheControl: String?): ImageCacheControl {
    return when (cacheControl) {
      null,
      "default" -> ImageCacheControl.DEFAULT
      "reload" -> ImageCacheControl.RELOAD
      "force-cache" -> ImageCacheControl.FORCE_CACHE
      "only-if-cached" -> ImageCacheControl.ONLY_IF_CACHED
      else -> ImageCacheControl.DEFAULT
    }
  }

  private fun computeRequestLevel(cacheControl: ImageCacheControl): RequestLevel {
    return when (cacheControl) {
      ImageCacheControl.ONLY_IF_CACHED -> RequestLevel.DISK_CACHE
      else -> RequestLevel.FULL_FETCH
    }
  }

  public fun setDefaultSource(name: String?) {
    val newDefaultDrawable = ResourceDrawableIdHelper.getResourceDrawable(context, name)
    if (defaultImageDrawable != newDefaultDrawable) {
      defaultImageDrawable = newDefaultDrawable
      isDirty = true
    }
  }

  public fun setLoadingIndicatorSource(name: String?) {
    val drawable = ResourceDrawableIdHelper.getResourceDrawable(context, name)
    val newLoadingIndicatorSource = drawable?.let { AutoRotateDrawable(it, 1000) }
    if (loadingImageDrawable != newLoadingIndicatorSource) {
      loadingImageDrawable = newLoadingIndicatorSource
      isDirty = true
    }
  }

  public fun setProgressiveRenderingEnabled(enabled: Boolean) {
    progressiveRenderingEnabled = enabled
    // no worth marking as dirty if it already rendered.
  }

  public fun setFadeDuration(durationMs: Int) {
    fadeDurationMs = durationMs
    // no worth marking as dirty if it already rendered.
  }

  /** Sets the request headers. A change rebuilds the image request on the next update. */
  public fun setHeaders(headers: ReadableMap?) {
    if (this.headers != headers) {
      this.headers = headers
      isDirty = true
    }
  }

  // Disable rasterizing to offscreen layer in order to preserve background effects like box-shadow
  // or outline which may draw outside of bounds.
  public override fun hasOverlappingRendering(): Boolean = false

  public override fun addFocusables(views: ArrayList<View>, direction: Int, focusableMode: Int) {
    // `accessible` sets isFocusable for accessibility services, `focusable={false}` only drops the
    // view from keyboard navigation. A focused view stays a candidate so focus can move on from it.
    if (excludedFromKeyboardFocus && !isFocused) {
      return
    }
    super.addFocusables(views, direction, focusableMode)
  }

  public override fun requestFocus(direction: Int, previouslyFocusedRect: Rect?): Boolean {
    if (excludedFromKeyboardFocus) {
      return focusSearch(direction)?.requestFocus(direction, previouslyFocusedRect) ?: false
    }
    return super.requestFocus(direction, previouslyFocusedRect)
  }

  public override fun onDraw(canvas: Canvas) {
    val drawImage = {
      try {
        super.onDraw(canvas)
      } catch (e: RuntimeException) {
        // Only provide updates if downloadListener is set (shouldNotify is true)
        if (downloadListener != null && shouldDispatchLoadEvent(ImageLoadEvent.ON_ERROR)) {
          val eventDispatcher = UIManagerHelper.getEventDispatcher(context as ReactContext)
          eventDispatcher?.dispatchEvent(
              createErrorEvent(UIManagerHelper.getSurfaceId(this), id, e),
          )
        }
      }
    }
    // On Android 9 and 10 an avatar-like padding box takes the outline clip, which needs no layer;
    // anything else is clipped as before.
    if (BackgroundStyleApplicator.updatePaddingBoxOutlineClip(this, canvas, true)) {
      drawImage()
    } else {
      BackgroundStyleApplicator.clipToPaddingBoxWithAntiAliasing(this, canvas, drawImage)
    }
  }

  public fun maybeUpdateView() {
    if (!isDirty) {
      return
    }

    if (hasMultipleSources() && (width <= 0 || height <= 0)) {
      // If we need to choose from multiple uris but the size is not yet set, wait for layout pass
      return
    }

    setSourceImage()
    updateViewForSelectedSource()
  }

  private fun updateViewForSelectedSource() {
    val imageSourceSafe = this.imageSource ?: return
    val doResize = shouldResize(imageSourceSafe)

    if (doResize && (width <= 0 || height <= 0)) {
      // If need a resize and the size is not yet set, wait until the layout pass provides one
      return
    }

    if (isTiled && (width <= 0 || height <= 0)) {
      // If need to tile and the size is not yet set, wait until the layout pass provides one
      return
    }

    // We store this in a local variable as it's coming from super.getHierarchy()
    val hierarchy = this.hierarchy
    hierarchy.setActualImageScaleType(scaleType)

    val defaultDrawable = defaultImageDrawable
    if (defaultDrawable != null) {
      hierarchy.setPlaceholderImage(defaultDrawable, scaleType)
    }

    val loadingDrawable = loadingImageDrawable
    if (loadingDrawable != null) {
      hierarchy.setPlaceholderImage(loadingDrawable, ScalingUtils.ScaleType.CENTER)
    }

    // Border radius is clipped by BackgroundStyleApplicator, so the Fresco corner radius is
    // always 0 and rounding params are only kept for overlayColor. Without them, Fresco doesn't
    // wrap each layer of the hierarchy in a rounded drawable.
    if (overlayColor != Color.TRANSPARENT) {
      if (hierarchy.roundingParams?.overlayColor != overlayColor) {
        hierarchy.roundingParams =
            RoundingParams.fromCornersRadius(0f)
                .setPaintFilterBitmap(true)
                .setOverlayColor(overlayColor)
      }
    } else if (hierarchy.roundingParams != null) {
      hierarchy.roundingParams = null
    }
    hierarchy.fadeDuration =
        when {
          fadeDurationMs >= 0 -> fadeDurationMs
          imageSourceSafe.isResource -> 0
          else -> REMOTE_IMAGE_FADE_DURATION_MS
        }

    maybeUpdateViewFromRequest(doResize)

    isDirty = false
  }

  private fun maybeUpdateViewFromRequest(doResize: Boolean) {
    val imageSource = this.imageSource ?: return
    val uri = imageSource.uri
    val cacheControl = imageSource.cacheControl
    val requestLevel = computeRequestLevel(cacheControl)

    val postprocessorList = mutableListOf<Postprocessor>()
    iterativeBoxBlurPostProcessor?.let { postprocessorList.add(it) }
    tilePostprocessor?.let { postprocessorList.add(it) }
    val postprocessor = from(postprocessorList)

    val resizeOptions = if (doResize) resizeOptions else null

    val imagePipeline = Fresco.getImagePipeline()
    if (cacheControl == ImageCacheControl.RELOAD) {
      imagePipeline.evictFromCache(uri)
    }

    val imageRequestBuilder =
        ImageRequestBuilder.newBuilderWithSource(uri)
            .setPostprocessor(postprocessor)
            .setResizeOptions(resizeOptions)
            .setRotationOptions(RotationOptions.autoRotate())
            .setProgressiveRenderingEnabled(progressiveRenderingEnabled)
            .setLowestPermittedRequestLevel(requestLevel)

    if (resizeMethod == ImageResizeMethod.NONE) {
      imageRequestBuilder.setDownsampleOverride(DownsampleMode.NEVER)
    }
    sampleNetworkImageWhenDecoding(imageRequestBuilder, imageSource, resizeOptions)

    val imageRequest: ImageRequest =
        ReactNetworkImageRequest.fromBuilderWithHeaders(imageRequestBuilder, headers, cacheControl)

    globalImageLoadListener?.onLoadAttempt(uri)

    @Suppress("UNCHECKED_CAST") // Unsafe cast necessary as this java class used raw generics
    val builder =
        draweeControllerBuilder
            as
            AbstractDraweeControllerBuilder<
                *,
                ImageRequest,
                CloseableReference<CloseableImage>,
                ImageInfo,
            >

    // This builder is reused
    builder.reset()
    builder.setDataSourceSupplier(null)

    builder.setAutoPlayAnimations(true).setOldController(controller)

    val cachedImageRequest =
        cachedImageSource?.let { cachedSource ->
          val cachedImageRequestBuilder =
              ImageRequestBuilder.newBuilderWithSource(cachedSource.uri)
                  .setPostprocessor(postprocessor)
                  .setResizeOptions(resizeOptions)
                  .setRotationOptions(RotationOptions.autoRotate())
                  .setProgressiveRenderingEnabled(progressiveRenderingEnabled)
          if (resizeMethod == ImageResizeMethod.NONE) {
            cachedImageRequestBuilder.setDownsampleOverride(DownsampleMode.NEVER)
          }
          sampleNetworkImageWhenDecoding(cachedImageRequestBuilder, cachedSource, resizeOptions)
          cachedImageRequestBuilder.build()
        }

    if (diskCacheProbeCandidates.isEmpty()) {
      builder.setImageRequest(imageRequest).setLowResImageRequest(cachedImageRequest)
    } else {
      val diskCacheRequests = ArrayList<ImageRequest>(diskCacheProbeCandidates.size)
      for (source in diskCacheProbeCandidates) {
        val diskCacheRequestBuilder =
            ImageRequestBuilder.newBuilderWithSource(source.uri)
                .setPostprocessor(postprocessor)
                .setResizeOptions(resizeOptions)
                .setRotationOptions(RotationOptions.autoRotate())
                .setProgressiveRenderingEnabled(progressiveRenderingEnabled)
                .setLowestPermittedRequestLevel(RequestLevel.DISK_CACHE)
        if (resizeMethod == ImageResizeMethod.NONE) {
          diskCacheRequestBuilder.setDownsampleOverride(DownsampleMode.NEVER)
        }
        sampleNetworkImageWhenDecoding(diskCacheRequestBuilder, source, resizeOptions)
        diskCacheRequests.add(
            ReactNetworkImageRequest.fromBuilderWithHeaders(
                diskCacheRequestBuilder,
                headers,
                source.cacheControl,
            ),
        )
      }
      val requestCallerContext = callerContext
      builder.setDataSourceSupplier(
          Supplier {
            val pipelineController = controller as? PipelineDraweeController
            val requestListener = pipelineController?.requestListener
            val controllerId = pipelineController?.id
            fun dataSourceSupplierFor(request: ImageRequest, level: RequestLevel) =
                imagePipeline.getDataSourceSupplier(
                    request,
                    requestCallerContext,
                    level,
                    requestListener,
                    controllerId,
                )

            val diskCacheDataSourceSuppliers =
                ArrayList<
                    Supplier<DataSource<CloseableReference<CloseableImage>>>,
                >(
                    diskCacheRequests.size,
                )
            for (request in diskCacheRequests) {
              diskCacheDataSourceSuppliers.add(
                  dataSourceSupplierFor(request, RequestLevel.FULL_FETCH),
              )
            }
            val diskCacheDataSourceSupplier =
                FirstAvailableDataSourceSupplier.create(diskCacheDataSourceSuppliers)
            val lowerResDataSourceSupplier =
                cachedImageRequest?.let { memoryCacheRequest ->
                  IncreasingQualityDataSourceSupplier.create(
                      arrayListOf(
                          diskCacheDataSourceSupplier,
                          dataSourceSupplierFor(
                              memoryCacheRequest,
                              RequestLevel.BITMAP_MEMORY_CACHE,
                          ),
                      ),
                      imagePipeline.isLazyDataSource.get(),
                  )
                } ?: diskCacheDataSourceSupplier
            val highResDataSourceSupplier =
                dataSourceSupplierFor(imageRequest, RequestLevel.FULL_FETCH)
            IncreasingQualityDataSourceSupplier.create(
                    arrayListOf(highResDataSourceSupplier, lowerResDataSourceSupplier),
                    imagePipeline.isLazyDataSource.get(),
                )
                .get()
          },
      )
    }

    callerContext?.let { builder.setCallerContext(it) }

    if (downloadListener != null && controllerForTesting != null) {
      val combinedListener: ForwardingControllerListener<ImageInfo> =
          ForwardingControllerListener<ImageInfo>()
      combinedListener.addListener(downloadListener)
      combinedListener.addListener(controllerForTesting)
      builder.setControllerListener(combinedListener)
    } else if (controllerForTesting != null) {
      builder.setControllerListener(controllerForTesting)
    } else if (downloadListener != null) {
      builder.setControllerListener(downloadListener)
    }

    if (downloadListener != null) {
      hierarchy.setProgressBarImage(downloadListener)
    }

    controller = builder.build()

    // Reset again so the DraweeControllerBuilder clears all it's references. Otherwise, this causes
    // a memory leak.
    builder.setDataSourceSupplier(null)
    builder.reset()
  }

  @VisibleForTesting
  public fun setControllerListener(controllerListener: ControllerListener<ImageInfo>?) {
    controllerForTesting = controllerListener
    isDirty = true
    maybeUpdateView()
  }

  protected override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
    super.onSizeChanged(w, h, oldw, oldh)
    if (w > 0 && h > 0) {
      isDirty = isDirty || hasMultipleSources() || isTiled
      maybeUpdateView()
    }
  }

  private fun hasMultipleSources(): Boolean = sources.size > 1

  private val isTiled: Boolean
    get() = tileMode != TileMode.CLAMP

  private fun setSourceImage() {
    imageSource = null
    cachedImageSource = null
    diskCacheProbeCandidates = emptyList()
    if (sources.isEmpty()) {
      sources.add(getTransparentBitmapImageSource(context))
    } else if (hasMultipleSources()) {
      val asyncDiskCacheCheckEnabled =
          ReactNativeFeatureFlags.enableAsyncDiskCacheCheckInMultiSourceImageAndroid()
      val multiSource =
          getBestSourceForSize(
              width,
              height,
              sources,
              1.0,
              checkDiskCache = !asyncDiskCacheCheckEnabled,
          )
      imageSource = multiSource.bestResult
      cachedImageSource = multiSource.bestResultInCache
      diskCacheProbeCandidates = multiSource.diskCacheProbeCandidates
      return
    }
    imageSource = sources[0]
  }

  private fun shouldResize(imageSource: ImageSource): Boolean =
      // Resizing is inferior to scaling. See http://frescolib.org/docs/resizing-rotating.html#_
      // We resize here only for images likely to be from the device's camera, where the app
      // developer has no control over the original size, and, behind a flag, for network images.
      when (resizeMethod) {
        ImageResizeMethod.AUTO ->
            UriUtil.isLocalContentUri(imageSource.uri) ||
                UriUtil.isLocalFileUri(imageSource.uri) ||
                isResizedNetworkImage(imageSource)
        ImageResizeMethod.RESIZE -> true
        else -> false
      }

  // Tiled images are drawn at their decoded size, so resizing them would change how they look.
  private fun isResizedNetworkImage(imageSource: ImageSource): Boolean =
      resizeMethod == ImageResizeMethod.AUTO &&
          !isTiled &&
          ReactNativeFeatureFlags.enableNetworkImageResizingAndroid() &&
          UriUtil.isNetworkUri(imageSource.uri)

  // Network images resized by `auto` are sampled down while decoding, instead of going through
  // Fresco's resize transcoder, which decodes and re-encodes the JPEG before decoding it again.
  // Sampling only reduces in powers of 2, so an image less than about twice the view's size isn't
  // reduced at all.
  private fun sampleNetworkImageWhenDecoding(
      builder: ImageRequestBuilder,
      source: ImageSource,
      resizeOptions: ResizeOptions?,
  ) {
    if (resizeOptions != null && isResizedNetworkImage(source)) {
      builder.setDownsampleOverride(DownsampleMode.ALWAYS).setResizingAllowedOverride(false)
    }
  }

  private val resizeOptions: ResizeOptions?
    get() {
      val scale =
          if (imageSource?.let { isResizedNetworkImage(it) } == true) {
            resizeMultiplier * NETWORK_RESIZE_HEADROOM
          } else {
            resizeMultiplier
          }
      val width = Math.round(width.toFloat() * scale)
      val height = Math.round(height.toFloat() * scale)
      if (width <= 0 || height <= 0) {
        return null
      }
      return ResizeOptions(width, height)
    }

  private fun warnImageSource(uri: String?) {
    // TODO(T189014077): This code-path produces an infinite loop of js calls with logbox.
    // This is an issue with Fabric view preallocation, react, and LogBox. Fix.
    // The bug:
    // 1. An app renders an <Image/>
    // 2. Fabric preallocates <Image/>; sets a null src to ReactImageView (potential problem?).
    // 3. ReactImageView detects the null src; displays a warning in LogBox (via this code).
    // 3. LogBox renders an <Image/>, which fabric preallocates.
    // 4. Rinse and repeat.
    if (
        ReactBuildConfig.DEBUG &&
            !ReactNativeNewArchitectureFeatureFlags.enableBridgelessArchitecture()
    ) {
      RNLog.w(context as ReactContext, "ReactImageView: Image source \"$uri\" doesn't exist")
    }
  }

  private inner class TilePostprocessor : BasePostprocessor() {
    override fun process(
        source: Bitmap,
        bitmapFactory: PlatformBitmapFactory,
    ): CloseableReference<Bitmap> {
      val destRect = Rect(0, 0, width, height)
      scaleType.getTransform(tileMatrix, destRect, source.width, source.height, 0.0f, 0.0f)

      val paint = Paint()
      paint.isAntiAlias = true
      val shader: Shader = BitmapShader(source, tileMode, tileMode)
      shader.setLocalMatrix(tileMatrix)
      paint.setShader(shader)

      val output = bitmapFactory.createBitmap(width, height)
      try {
        val canvas = Canvas(output.get())
        canvas.drawRect(destRect, paint)
        return output.clone()
      } finally {
        CloseableReference.closeSafely(output)
      }
    }
  }

  public companion object {
    public const val REMOTE_IMAGE_FADE_DURATION_MS: Int = 300

    // Fresco samples an image down until it's within 3/4 to 3/2 of the requested size. Network
    // images resized by `auto` ask for 4/3 of the view size, so they are decoded between the view
    // size and twice it, and an image less than twice the view's size is left as it is. An
    // explicit `resize` keeps asking for the view size, as before.
    private const val NETWORK_RESIZE_HEADROOM = 4f / 3f

    // Fresco lacks support for repeating images, see https://github.com/facebook/fresco/issues/1575
    // We implement it here as a postprocessing step.
    private val tileMatrix = Matrix()
  }
}
