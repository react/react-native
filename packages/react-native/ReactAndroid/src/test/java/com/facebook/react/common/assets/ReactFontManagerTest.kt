/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.common.assets

import android.content.ContextWrapper
import android.graphics.Typeface
import androidx.core.content.res.ResourcesCompat
import java.util.concurrent.CountDownLatch
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.ArgumentMatchers.anyInt
import org.mockito.MockedStatic
import org.mockito.Mockito.mockStatic
import org.mockito.Mockito.never
import org.mockito.Mockito.times
import org.mockito.kotlin.any
import org.mockito.kotlin.eq
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment

@RunWith(RobolectricTestRunner::class)
class ReactFontManagerTest {

  @Test
  fun getTypeface_returnsRegisteredCustomFont() {
    val fontManager = ReactFontManager()

    fontManager.addCustomFont("CustomFont", Typeface.SERIF)

    assertThat(fontManager.customFontFamilies).containsExactly("CustomFont")
    assertThat(fontManager.getTypeface("CustomFont", Typeface.NORMAL, null)).isNotNull()
  }

  @Test
  fun addCustomFont_ignoresNullTypeface() {
    val fontManager = ReactFontManager()

    fontManager.addCustomFont("CustomFont", null)

    assertThat(fontManager.customFontFamilies).isEmpty()
  }

  @Test
  fun addCustomFontResource_loadsOnFirstUseOnly() {
    val application = RuntimeEnvironment.getApplication()
    withMockedFonts(FONT_ID to Typeface.SERIF) { resourcesCompat ->
      val fontManager = ReactFontManager()

      fontManager.addCustomFont(ContextWrapper(application), "CustomFont", FONT_ID)

      assertThat(fontManager.customFontFamilies).containsExactly("CustomFont")
      resourcesCompat.verify({ ResourcesCompat.getFont(any(), anyInt()) }, never())

      assertThat(fontManager.getTypeface("CustomFont", Typeface.NORMAL, null)).isNotNull()
      assertThat(fontManager.getTypeface("CustomFont", Typeface.BOLD, null)).isNotNull()

      resourcesCompat.verify({ ResourcesCompat.getFont(application, FONT_ID) }, times(1))
      assertThat(fontManager.customFontFamilies).containsExactly("CustomFont")
    }
  }

  @Test
  fun addCustomFontResource_replacesLoadedFont() {
    val application = RuntimeEnvironment.getApplication()
    withMockedFonts(FONT_ID to Typeface.SERIF, OTHER_FONT_ID to Typeface.MONOSPACE) {
        resourcesCompat ->
      val fontManager = ReactFontManager()
      fontManager.addCustomFont(application, "CustomFont", FONT_ID)
      fontManager.getTypeface("CustomFont", Typeface.NORMAL, null)

      fontManager.addCustomFont(application, "CustomFont", OTHER_FONT_ID)
      fontManager.getTypeface("CustomFont", Typeface.NORMAL, null)

      resourcesCompat.verify({ ResourcesCompat.getFont(application, FONT_ID) }, times(1))
      resourcesCompat.verify({ ResourcesCompat.getFont(application, OTHER_FONT_ID) }, times(1))
      assertThat(fontManager.customFontFamilies).containsExactly("CustomFont")
    }
  }

  @Test
  fun addCustomFontTypeface_replacesPendingFont() {
    val application = RuntimeEnvironment.getApplication()
    withMockedFonts(FONT_ID to Typeface.SERIF) { resourcesCompat ->
      val fontManager = ReactFontManager()
      fontManager.addCustomFont(application, "CustomFont", FONT_ID)

      fontManager.addCustomFont("CustomFont", Typeface.MONOSPACE)
      fontManager.getTypeface("CustomFont", Typeface.NORMAL, null)

      resourcesCompat.verify({ ResourcesCompat.getFont(any(), anyInt()) }, never())
      assertThat(fontManager.customFontFamilies).containsExactly("CustomFont")
    }
  }

  @Test
  fun concurrentRegistrationAndLookup_keepsEveryFont() {
    val fontManager = ReactFontManager()
    val threadCount = 8
    val fontsPerThread = 200
    val executor = Executors.newFixedThreadPool(threadCount)
    val start = CountDownLatch(1)
    val errors = mutableListOf<Throwable>()

    val futures =
        (0 until threadCount).map { thread ->
          executor.submit {
            start.await()
            try {
              for (i in 0 until fontsPerThread) {
                fontManager.addCustomFont("Custom $thread $i", Typeface.SERIF)
                fontManager.getTypeface("Custom $thread $i", Typeface.BOLD, null)
                fontManager.getTypeface("Asset $thread $i", Typeface.NORMAL, null)
                fontManager.customFontFamilies
              }
            } catch (e: Throwable) {
              synchronized(errors) { errors.add(e) }
            }
          }
        }
    start.countDown()
    futures.forEach { it.get(30, TimeUnit.SECONDS) }
    executor.shutdown()

    assertThat(errors).isEmpty()
    assertThat(fontManager.customFontFamilies).hasSize(threadCount * fontsPerThread)
  }

  private fun withMockedFonts(
      vararg fonts: Pair<Int, Typeface>,
      block: (MockedStatic<ResourcesCompat>) -> Unit,
  ) {
    mockStatic(ResourcesCompat::class.java).use { resourcesCompat ->
      for ((fontId, font) in fonts) {
        resourcesCompat
            .`when`<Typeface?> { ResourcesCompat.getFont(any(), eq(fontId)) }
            .thenReturn(font)
      }
      block(resourcesCompat)
    }
  }

  private companion object {
    const val FONT_ID = 1
    const val OTHER_FONT_ID = 2
  }
}
