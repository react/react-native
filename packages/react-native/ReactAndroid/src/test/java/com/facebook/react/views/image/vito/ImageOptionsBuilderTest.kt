/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import android.graphics.Canvas
import android.graphics.PorterDuff
import android.graphics.PorterDuffColorFilter
import android.graphics.Shader
import android.graphics.drawable.ColorDrawable
import android.graphics.drawable.Drawable
import android.util.DisplayMetrics
import com.facebook.drawee.drawable.ScalingUtils
import com.facebook.fresco.vito.options.ImageOptions
import com.facebook.imagepipeline.common.Priority
import com.facebook.imagepipeline.core.DownsampleMode
import com.facebook.imagepipeline.postprocessors.IterativeBoxBlurPostProcessor
import com.facebook.imagepipeline.request.Postprocessor
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.views.image.GlobalImageLoadListener
import com.facebook.react.views.image.ImageResizeMethod
import com.facebook.react.views.image.MultiPostprocessor
import com.facebook.react.views.imagehelper.ImageSource
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.MockedStatic
import org.mockito.Mockito.mockStatic
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment

@RunWith(RobolectricTestRunner::class)
class ImageOptionsBuilderTest {
  private val defaultImageOptions = ImageOptions.create().build()

  private val dummyDrawable: Drawable? = null
  private val dummyGlobalImageLoadListener: GlobalImageLoadListener? = null
  private val dummyDownloadListener: ReactImageDownloadListener? = null
  private lateinit var displayMetricsHolder: MockedStatic<DisplayMetricsHolder>
  private lateinit var imageSourceLocal: ImageSource
  private lateinit var imageSourceRemote: ImageSource

  @Before
  fun setUp() {
    val context = RuntimeEnvironment.getApplication()
    imageSourceLocal = ImageSource(context, "content://local/image.jpg")
    imageSourceRemote = ImageSource(context, "http://remote/image.jpg")
    displayMetricsHolder = mockStatic(DisplayMetricsHolder::class.java)
    displayMetricsHolder
        .`when`<DisplayMetrics> { DisplayMetricsHolder.getScreenDisplayMetrics() }
        .thenAnswer { DisplayMetrics().apply { density = 1f } }
  }

  @After
  fun tearDown() {
    displayMetricsHolder.close()
  }

  @Test
  fun `shouldResize returns false when imageSource is null`() {
    val result = ImageOptionsBuilder.shouldResize(null, ImageResizeMethod.AUTO)
    assertThat(result).isFalse()
  }

  @Test
  fun `shouldResize returns true for local content URI with AUTO resize method`() {
    val localUri = ImageSource(RuntimeEnvironment.getApplication(), "content://local/image.jpg")
    val result = ImageOptionsBuilder.shouldResize(localUri, ImageResizeMethod.AUTO)
    assertThat(result).isTrue()
  }

  @Test
  fun `shouldResize returns true for RESIZE resize method`() {
    val remoteUri = ImageSource(RuntimeEnvironment.getApplication(), "http://remote/image.jpg")
    val result = ImageOptionsBuilder.shouldResize(remoteUri, ImageResizeMethod.RESIZE)
    assertThat(result).isTrue()
  }

  @Test
  fun `create returns builder without postprocessor when blurRadius is null and tileMode is CLAMP`() {
    val builder =
        ImageOptionsBuilder.create(
            defaultImageOptions,
            imageSourceLocal,
            dummyGlobalImageLoadListener,
            defaultImageResId = 0,
            scaleType = ScalingUtils.ScaleType.CENTER_CROP,
            loadingImageDrawable = dummyDrawable,
            width = 100,
            height = 100,
            resizeMultiplier = 1.0f,
            resizeMethod = ImageResizeMethod.AUTO,
            blurRadius = 0f,
            tileMode = Shader.TileMode.CLAMP,
            downloadListener = dummyDownloadListener,
            overlayColor = null,
            tintColor = null,
            progressiveRenderingEnabled = true,
        )
    val postprocessor = builder.build().postprocessor
    assertThat(postprocessor).isNull()
  }

  @Test
  fun `create returns builder with blur postprocessor when blurRadius is positive`() {
    val builder =
        ImageOptionsBuilder.create(
            defaultImageOptions,
            imageSourceLocal,
            dummyGlobalImageLoadListener,
            defaultImageResId = 0,
            scaleType = ScalingUtils.ScaleType.CENTER_CROP,
            loadingImageDrawable = dummyDrawable,
            width = 100,
            height = 100,
            resizeMultiplier = 1.0f,
            resizeMethod = ImageResizeMethod.AUTO,
            blurRadius = 10f,
            tileMode = Shader.TileMode.CLAMP,
            downloadListener = dummyDownloadListener,
            overlayColor = null,
            tintColor = null,
            progressiveRenderingEnabled = true,
        )
    val postprocessor = builder.build().postprocessor
    assertThat(postprocessor).isNotNull()
    assertThat(postprocessor is IterativeBoxBlurPostProcessor).isTrue()
  }

  @Test
  fun `create returns builder with tile postprocessor when tileMode is not CLAMP`() {
    val builder =
        ImageOptionsBuilder.create(
            defaultImageOptions,
            imageSourceLocal,
            dummyGlobalImageLoadListener,
            defaultImageResId = 0,
            scaleType = ScalingUtils.ScaleType.CENTER_CROP,
            loadingImageDrawable = dummyDrawable,
            width = 100,
            height = 100,
            resizeMultiplier = 1.0f,
            resizeMethod = ImageResizeMethod.AUTO,
            blurRadius = 0f,
            tileMode = Shader.TileMode.REPEAT,
            downloadListener = dummyDownloadListener,
            overlayColor = null,
            tintColor = null,
            progressiveRenderingEnabled = true,
        )
    val postprocessor = builder.build().postprocessor
    assertThat(postprocessor).isNotNull()
    assertThat(postprocessor is TilePostprocessor).isTrue()
  }

  @Test
  fun `create returns builder with multi postprocessor when blurRadius is positvie and tileMode is not CLAMP`() {
    val builder =
        ImageOptionsBuilder.create(
            defaultImageOptions,
            imageSourceLocal,
            dummyGlobalImageLoadListener,
            defaultImageResId = 0,
            scaleType = ScalingUtils.ScaleType.CENTER_CROP,
            loadingImageDrawable = dummyDrawable,
            width = 100,
            height = 100,
            resizeMultiplier = 1.0f,
            resizeMethod = ImageResizeMethod.AUTO,
            blurRadius = 10f,
            tileMode = Shader.TileMode.REPEAT,
            downloadListener = dummyDownloadListener,
            overlayColor = null,
            tintColor = null,
            progressiveRenderingEnabled = true,
        )
    val postprocessor = builder.build().postprocessor
    assertThat(postprocessor).isNotNull()
    assertThat(postprocessor is MultiPostprocessor).isTrue()
    val postprocessors: List<Postprocessor> = (postprocessor as MultiPostprocessor).postprocessors
    assertThat(postprocessors[0] is IterativeBoxBlurPostProcessor).isTrue()
    assertThat(postprocessors[1] is TilePostprocessor).isTrue()
  }

  @Test
  fun `create applies placeholderRes when defaultImageResId is non-zero`() {
    val defaultImageResId = 123
    val builder =
        ImageOptionsBuilder.create(
            defaultImageOptions,
            imageSourceLocal,
            dummyGlobalImageLoadListener,
            defaultImageResId = defaultImageResId,
            scaleType = ScalingUtils.ScaleType.CENTER_CROP,
            loadingImageDrawable = null,
            width = 100,
            height = 100,
            resizeMultiplier = 1.0f,
            resizeMethod = ImageResizeMethod.AUTO,
            blurRadius = 0f,
            tileMode = Shader.TileMode.CLAMP,
            downloadListener = null,
            overlayColor = null,
            tintColor = null,
            progressiveRenderingEnabled = null,
        )
    assertThat(defaultImageResId).isEqualTo(builder.build().placeholderRes)
  }

  @Test
  fun `create applies overlay color when overlayColor is provided`() {
    val overlayColor = 0xFF00FF00.toInt() // green
    val builder =
        ImageOptionsBuilder.create(
            defaultImageOptions,
            imageSourceLocal,
            null,
            defaultImageResId = 0,
            scaleType = ScalingUtils.ScaleType.CENTER_CROP,
            loadingImageDrawable = null,
            width = 100,
            height = 100,
            resizeMultiplier = 1.0f,
            resizeMethod = ImageResizeMethod.AUTO,
            blurRadius = 0f,
            tileMode = Shader.TileMode.CLAMP,
            downloadListener = null,
            overlayColor = overlayColor,
            tintColor = null,
            progressiveRenderingEnabled = null,
        )
    val overlayDrawable = builder.build().overlayDrawable
    assertThat(overlayDrawable).isInstanceOf(OverlayColorDrawable::class.java)
    assertThat((overlayDrawable as OverlayColorDrawable).overlayColor).isEqualTo(overlayColor)
  }

  @Test
  fun `VitoAutoRotateDrawable advances rotation and schedules next frame`() {
    val child = ColorDrawable(0xFF0000FF.toInt())
    val drawable = VitoAutoRotateDrawable(child, intervalMs = 1_000)
    drawable.setBounds(0, 0, 40, 40)

    var scheduleCount = 0
    var unscheduleCount = 0
    val callback =
        object : Drawable.Callback {
          override fun invalidateDrawable(who: Drawable) = Unit

          override fun scheduleDrawable(who: Drawable, what: Runnable, `when`: Long) {
            scheduleCount++
          }

          override fun unscheduleDrawable(who: Drawable, what: Runnable) {
            unscheduleCount++
          }
        }

    // Drawing without a callback must not permanently latch scheduling.
    drawable.draw(Canvas())
    assertThat(scheduleCount).isEqualTo(0)

    drawable.callback = callback
    drawable.draw(Canvas())
    assertThat(scheduleCount).isEqualTo(1)
    assertThat(drawable.rotationAngle).isEqualTo(0f)

    drawable.run()
    assertThat(drawable.rotationAngle).isEqualTo(7.2f)

    // Hiding unschedules and clears pending state; becoming visible with restart resets angle.
    drawable.draw(Canvas())
    assertThat(scheduleCount).isEqualTo(2)
    drawable.setVisible(false, false)
    assertThat(unscheduleCount).isEqualTo(1)

    drawable.draw(Canvas())
    assertThat(scheduleCount).isEqualTo(2)

    drawable.setVisible(true, true)
    assertThat(drawable.rotationAngle).isEqualTo(0f)
    drawable.draw(Canvas())
    assertThat(scheduleCount).isEqualTo(3)
  }

  @Test
  fun `create disables downsample override when resizeMethod is NONE`() {
    val builder =
        ImageOptionsBuilder.create(
            defaultImageOptions,
            imageSourceRemote,
            null,
            defaultImageResId = 0,
            scaleType = ScalingUtils.ScaleType.CENTER_CROP,
            loadingImageDrawable = null,
            width = 100,
            height = 100,
            resizeMultiplier = 1.0f,
            resizeMethod = ImageResizeMethod.NONE,
            blurRadius = 0f,
            tileMode = Shader.TileMode.CLAMP,
            downloadListener = null,
            overlayColor = null,
            tintColor = null,
            progressiveRenderingEnabled = null,
        )
    assertThat(DownsampleMode.NEVER).isEqualTo(builder.build().downsampleOverride)
  }

  @Test
  fun `create returns default priority when not set`() {
    val builder =
        ImageOptionsBuilder.create(
            defaultImageOptions,
            imageSourceRemote,
            null,
            defaultImageResId = 0,
            scaleType = ScalingUtils.ScaleType.CENTER_CROP,
            loadingImageDrawable = null,
            width = 100,
            height = 100,
            resizeMultiplier = 1.0f,
            resizeMethod = ImageResizeMethod.NONE,
            blurRadius = 0f,
            tileMode = Shader.TileMode.CLAMP,
            downloadListener = null,
            overlayColor = null,
            tintColor = null,
            progressiveRenderingEnabled = null,
        )
    assertThat(Priority.HIGH).isEqualTo(builder.build().priority)
  }

  @Test
  fun `create returns custom priority when not set to custompriority`() {
    for (priority in Priority.values()) {
      val builder =
          ImageOptionsBuilder.create(
              defaultImageOptions,
              imageSourceRemote,
              null,
              defaultImageResId = 0,
              scaleType = ScalingUtils.ScaleType.CENTER_CROP,
              loadingImageDrawable = null,
              width = 100,
              height = 100,
              resizeMultiplier = 1.0f,
              resizeMethod = ImageResizeMethod.NONE,
              blurRadius = 0f,
              tileMode = Shader.TileMode.CLAMP,
              downloadListener = null,
              overlayColor = null,
              tintColor = null,
              progressiveRenderingEnabled = null,
              priority = priority,
          )
      assertThat(priority).isEqualTo(builder.build().priority)
    }
  }

  @Test
  fun `create returns null colorFilter when no tintColor as set`() {
    val builder =
        ImageOptionsBuilder.create(
            defaultImageOptions,
            imageSourceRemote,
            null,
            defaultImageResId = 0,
            scaleType = ScalingUtils.ScaleType.CENTER_CROP,
            loadingImageDrawable = null,
            width = 100,
            height = 100,
            resizeMultiplier = 1.0f,
            resizeMethod = ImageResizeMethod.NONE,
            blurRadius = 0f,
            tileMode = Shader.TileMode.CLAMP,
            downloadListener = null,
            overlayColor = null,
            tintColor = null,
            progressiveRenderingEnabled = null,
        )
    assertThat(builder.build().actualImageColorFilter).isNull()
  }

  @Test
  fun `create returns PorterDuffColorFilter when tintColor as set`() {
    val builder =
        ImageOptionsBuilder.create(
            defaultImageOptions,
            imageSourceRemote,
            null,
            defaultImageResId = 0,
            scaleType = ScalingUtils.ScaleType.CENTER_CROP,
            loadingImageDrawable = null,
            width = 100,
            height = 100,
            resizeMultiplier = 1.0f,
            resizeMethod = ImageResizeMethod.NONE,
            blurRadius = 0f,
            tileMode = Shader.TileMode.CLAMP,
            downloadListener = null,
            overlayColor = null,
            tintColor = 3,
            progressiveRenderingEnabled = null,
        )
    assertThat(builder.build().actualImageColorFilter)
        .isEqualTo(PorterDuffColorFilter(3, PorterDuff.Mode.SRC_IN))
  }
}
