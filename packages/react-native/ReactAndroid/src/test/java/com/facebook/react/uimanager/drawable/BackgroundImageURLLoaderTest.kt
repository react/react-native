/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager.drawable

import android.graphics.Bitmap
import com.facebook.imagepipeline.core.ImagePipelineFactory
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.uimanager.style.BackgroundImageLayer
import org.assertj.core.api.Assertions.*
import org.junit.After
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.GraphicsMode

/** Tests for [BackgroundImageURLLoader] */
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class BackgroundImageURLLoaderTest {
  private val bitmap = Bitmap.createBitmap(60, 40, Bitmap.Config.ARGB_8888)

  private fun mappedCorners(image: BackgroundImageURLLoader.LoadedImage, w: Float, h: Float) =
      floatArrayOf(0f, 0f, bitmap.width.toFloat(), bitmap.height.toFloat())
          .also { image.drawMatrix(w, h).mapPoints(it) }
          .toList()

  @Test
  fun testUsesBitmapSizeWithoutEncodedSize() {
    val image = BackgroundImageURLLoader.LoadedImage(bitmap)
    assertThat(image.width).isEqualTo(60f)
    assertThat(image.height).isEqualTo(40f)
    assertThat(mappedCorners(image, 30f, 80f)).containsExactly(0f, 0f, 30f, 80f)
  }

  @Test
  fun testUsesEncodedSizeForDownsampledBitmap() {
    val image = BackgroundImageURLLoader.LoadedImage(bitmap, 120, 80)
    assertThat(image.width).isEqualTo(120f)
    assertThat(image.height).isEqualTo(80f)
    // The smaller bitmap still fills the tile.
    assertThat(mappedCorners(image, 120f, 80f)).containsExactly(0f, 0f, 120f, 80f)
  }

  @Test
  fun testIgnoresSmallerEncodedSize() {
    for ((encodedWidth, encodedHeight) in listOf(30 to 20, 120 to 20)) {
      val image = BackgroundImageURLLoader.LoadedImage(bitmap, encodedWidth, encodedHeight)
      assertThat(image.width).isEqualTo(60f)
      assertThat(image.height).isEqualTo(40f)
    }
  }

  @After
  fun tearDown() {
    ImagePipelineFactory.shutDown()
  }

  @Test
  fun testTreatsInvalidResourceUriAsFailedLoad() {
    val context = RuntimeEnvironment.getApplication()
    ImagePipelineFactory.initialize(context)
    val loader = BackgroundImageURLLoader(context) {}
    for (uri in listOf("res:///icon", "res:icon")) {
      val layer = BackgroundImageLayer.parse(JavaOnlyMap.of("type", "url", "uri", uri), context)
      loader.loadBackgroundImages(listOfNotNull(layer))
      assertThat(loader.imageForUri(uri)).isNull()
    }
  }

  @Test
  fun testSkipsLoadWithoutImagePipeline() {
    val context = RuntimeEnvironment.getApplication()
    ImagePipelineFactory.shutDown()
    val loader = BackgroundImageURLLoader(context) {}
    val uri = "res:/${android.R.drawable.btn_star}"
    val layer = BackgroundImageLayer.parse(JavaOnlyMap.of("type", "url", "uri", uri), context)
    loader.loadBackgroundImages(listOfNotNull(layer))
    assertThat(loader.imageForUri(uri)).isNull()
  }
}
