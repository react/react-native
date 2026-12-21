/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager.drawable

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Matrix
import com.facebook.common.executors.UiThreadImmediateExecutorService
import com.facebook.common.logging.FLog
import com.facebook.common.references.CloseableReference
import com.facebook.datasource.BaseDataSubscriber
import com.facebook.datasource.DataSource
import com.facebook.fresco.middleware.HasExtraData
import com.facebook.imagepipeline.common.ImageDecodeOptions
import com.facebook.imagepipeline.core.ImagePipelineFactory
import com.facebook.imagepipeline.image.CloseableImage
import com.facebook.imagepipeline.image.CloseableStaticBitmap
import com.facebook.imagepipeline.request.ImageRequestBuilder
import com.facebook.react.bridge.UiThreadUtil
import com.facebook.react.common.ReactConstants
import com.facebook.react.uimanager.style.BackgroundImageLayer
import com.facebook.react.views.imagehelper.ImageSource

/**
 * Loads the `url()` layers of a view's background image. Keeps one request for each unique uri and
 * calls [onLoad] on the UI thread each time an image finishes loading. Use it only on the UI
 * thread.
 */
internal class BackgroundImageURLLoader(
    private val context: Context,
    private val onLoad: () -> Unit,
) {

  private companion object {
    // Identifies these requests in Fresco's pipeline
    const val CALLER_CONTEXT = "BackgroundImage"
  }

  private var entries: List<Entry> = emptyList()

  /**
   * Requests every `url()` layer in [backgroundImageLayers]. Does nothing if the uris did not
   * change since the last call. Cancels all requests when there are no `url()` layers.
   */
  fun loadBackgroundImages(backgroundImageLayers: List<BackgroundImageLayer>) {
    val distinctUris =
        backgroundImageLayers.mapNotNull { it.uri }.filter { it.isNotEmpty() }.distinct()
    if (distinctUris == entries.map { it.uri }) {
      return
    }

    // Keep the entries for uris that are still used, so their images do not disappear while the
    // new ones load.
    val newEntries = mutableListOf<Entry>()
    val nextEntries =
        distinctUris.map { uri ->
          entries.find { it.uri == uri } ?: Entry(uri).also { newEntries.add(it) }
        }
    entries.filter { it !in nextEntries }.forEach { it.cancel() }
    entries = nextEntries
    newEntries.forEach { it.start() }
  }

  fun cancelRequests() {
    entries.forEach { it.cancel() }
    entries = emptyList()
  }

  /** Returns null until the image for [uri] has loaded. */
  fun imageForUri(uri: String): LoadedImage? = entries.find { it.uri == uri }?.image

  /**
   * A decoded image from the pipeline's cache. The pipeline already applied the EXIF orientation.
   *
   * [encodedWidth] and [encodedHeight] are the image size before downsampling, or zero if unknown.
   */
  class LoadedImage(val bitmap: Bitmap, encodedWidth: Int = 0, encodedHeight: Int = 0) {
    private val hasEncodedSize = encodedWidth >= bitmap.width && encodedHeight >= bitmap.height

    /** Natural width of the image in pixels. */
    val width: Float = (if (hasEncodedSize) encodedWidth else bitmap.width).toFloat()

    /** Natural height of the image in pixels. */
    val height: Float = (if (hasEncodedSize) encodedHeight else bitmap.height).toFloat()

    /** Returns a matrix that draws [bitmap] scaled to [width] x [height]. */
    fun drawMatrix(width: Float, height: Float): Matrix =
        Matrix().apply { setScale(width / bitmap.width, height / bitmap.height) }
  }

  private inner class Entry(val uri: String) {
    var image: LoadedImage? = null
      private set

    private var dataSource: DataSource<CloseableReference<CloseableImage>>? = null
    // Keeps the bitmap in the pipeline's cache while this entry draws it.
    private var imageReference: CloseableReference<CloseableImage>? = null
    private var cancelled = false

    fun start() {
      // The default decode options, like `Image`, so that an `Image` without resize options and a
      // background image with the same uri can share one decoded bitmap in the cache.
      fetch(forceStaticImage = false)
    }

    private fun fetch(forceStaticImage: Boolean) {
      val requestBuilder = ImageRequestBuilder.newBuilderWithSource(ImageSource(context, uri).uri)
      if (forceStaticImage) {
        requestBuilder.setImageDecodeOptions(
            ImageDecodeOptions.newBuilder().setForceStaticImage(true).build()
        )
      }
      val imageRequest =
          try {
            requestBuilder.build()
          } catch (e: RuntimeException) {
            // `build()` validates the uri, e.g. a `res:` uri must name a resource id.
            FLog.w(ReactConstants.TAG, e, "Invalid background image uri: %s", uri)
            return
          }
      // An app can register a pipeline without a factory, or no pipeline at all.
      val imagePipeline = ImagePipelineFactory.getImagePipelineOrNull()
      if (imagePipeline == null) {
        FLog.w(ReactConstants.TAG, "No image pipeline for background image: %s", uri)
        return
      }
      val dataSource = imagePipeline.fetchDecodedImage(imageRequest, CALLER_CONTEXT)
      this.dataSource = dataSource
      dataSource.subscribe(
          object : BaseDataSubscriber<CloseableReference<CloseableImage>>() {
            override fun onNewResultImpl(
                dataSource: DataSource<CloseableReference<CloseableImage>>
            ) {
              if (!dataSource.isFinished) {
                return
              }
              val imageReference = dataSource.result ?: return
              // This is the final image. Closing the data source makes any later callback get
              // no result, so only this reference is kept.
              dataSource.close()
              val closeableImage = imageReference.get()
              val staticBitmap = closeableImage as? CloseableStaticBitmap
              val bitmap = staticBitmap?.underlyingBitmap
              if (cancelled || staticBitmap == null || bitmap == null) {
                CloseableReference.closeSafely(imageReference)
                if (!cancelled && staticBitmap == null) {
                  if (!forceStaticImage) {
                    // An animated image. Like iOS, show its first frame.
                    fetch(forceStaticImage = true)
                  } else {
                    FLog.w(
                        ReactConstants.TAG,
                        "Background image is not a static bitmap: %s",
                        uri,
                    )
                  }
                }
                return
              }
              this@Entry.imageReference = imageReference
              image =
                  LoadedImage(
                      bitmap,
                      closeableImage.getExtra<Int>(HasExtraData.KEY_ENCODED_WIDTH) ?: 0,
                      closeableImage.getExtra<Int>(HasExtraData.KEY_ENCODED_HEIGHT) ?: 0,
                  )
              onLoad()
            }

            override fun onFailureImpl(dataSource: DataSource<CloseableReference<CloseableImage>>) {
              FLog.w(
                  ReactConstants.TAG,
                  dataSource.failureCause,
                  "Failed to load background image: %s",
                  uri,
              )
            }
          },
          // Like Fresco's drawee. A cached image calls back at once.
          UiThreadImmediateExecutorService.getInstance(),
      )
    }

    fun cancel() {
      cancelled = true
      dataSource?.close()
      image = null
      val imageReference = imageReference ?: return
      this.imageReference = null
      // The last frame drawn can still use the bitmap, so release it after that frame, like
      // Fresco's drawee.
      UiThreadUtil.runOnUiThread { CloseableReference.closeSafely(imageReference) }
    }
  }
}
