/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.textinput

import android.content.ClipData
import android.content.ClipDescription
import android.content.Context
import android.net.Uri
import androidx.core.content.res.ResourcesCompat.ID_NULL
import androidx.core.view.ContentInfoCompat
import androidx.core.view.OnReceiveContentListener
import androidx.core.view.ViewCompat
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ReactEditTextReceiveContentTest {

  private class SubclassEditText(context: Context) : ReactEditText(context) {
    val received = mutableListOf<ContentInfoCompat>()

    fun setImageListener() {
      setReceiveContentListener(
          arrayOf("image/*"),
          OnReceiveContentListener { _, payload ->
            received.add(payload)
            null
          },
      )
    }

    fun removeListener() {
      setReceiveContentListener(null, null)
    }
  }

  private lateinit var view: SubclassEditText

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()
    val context = createTestReactApplicationContext()
    view = SubclassEditText(ThemedReactContext(context, context.baseContext, null, ID_NULL))
  }

  @Test
  fun testOnPasteKeepsSubclassListener() {
    view.setImageListener()

    view.acceptPasteTypes = listOf("application/pdf")
    assertThat(ViewCompat.getOnReceiveContentMimeTypes(view)).contains("image/*", "application/pdf")

    view.acceptPasteTypes = null
    assertThat(ViewCompat.getOnReceiveContentMimeTypes(view)).containsExactly("image/*")
  }

  @Test
  fun testSubclassListenerRemovalKeepsOnPaste() {
    view.setImageListener()
    view.acceptPasteTypes = listOf("application/pdf")

    view.removeListener()
    assertThat(ViewCompat.getOnReceiveContentMimeTypes(view))
        .contains("application/pdf")
        .doesNotContain("image/*")

    view.acceptPasteTypes = null
    assertThat(ViewCompat.getOnReceiveContentMimeTypes(view)).isNull()
  }

  @Test
  fun testSubclassListenerGetsMatchingContentFirst() {
    view.setImageListener()
    view.acceptPasteTypes = listOf("image/*")

    val imageClip =
        ClipData(
            ClipDescription("image", arrayOf("image/png")),
            ClipData.Item(Uri.parse("content://test/image.png")),
        )
    ViewCompat.performReceiveContent(
        view,
        ContentInfoCompat.Builder(imageClip, ContentInfoCompat.SOURCE_CLIPBOARD).build(),
    )
    assertThat(view.received).hasSize(1)

    val textClip = ClipData.newPlainText("text", "hello")
    ViewCompat.performReceiveContent(
        view,
        ContentInfoCompat.Builder(textClip, ContentInfoCompat.SOURCE_CLIPBOARD).build(),
    )
    assertThat(view.received).hasSize(1)
  }
}
