/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.textinput

import android.text.SpannableString
import android.text.Spanned
import android.text.style.UnderlineSpan
import android.util.DisplayMetrics
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection
import androidx.core.content.res.ResourcesCompat.ID_NULL
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ReactStylesDiffMap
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
class NoDefaultComposingStyleInputConnectionWrapperTest {

  private lateinit var manager: ReactTextInputManager
  private lateinit var view: ReactEditText
  private var flagEnabled = true

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun disableDefaultComposingTextStyleWithoutSuggestionsAndroid(): Boolean =
              flagEnabled
        },
    )
    val context = createTestReactApplicationContext()
    val themedContext = ThemedReactContext(context, context.baseContext, null, ID_NULL)
    manager = ReactTextInputManager()
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics())
    view = manager.createViewInstance(themedContext)
  }

  @Test
  fun composingText_withoutSuggestions_hasNoDefaultStyle() {
    val inputConnection = createInputConnection(flagEnabled = true, autoCorrect = false)

    inputConnection.setComposingText("hello", 1)

    assertThat(underlines()).isEmpty()
    assertComposingRegion(0, 5)
  }

  @Test
  fun composingRegion_withoutSuggestions_hasNoDefaultStyle() {
    val inputConnection = createInputConnection(flagEnabled = true, autoCorrect = false)
    inputConnection.commitText("hello world", 1)

    inputConnection.setComposingRegion(0, 5)

    assertThat(underlines()).isEmpty()
    assertComposingRegion(0, 5)
  }

  @Test
  fun composingText_withoutSuggestions_keepsImeStyle() {
    val inputConnection = createInputConnection(flagEnabled = true, autoCorrect = false)
    val imeText =
        SpannableString("hello").apply {
          setSpan(UnderlineSpan(), 0, length, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        }

    inputConnection.setComposingText(imeText, 1)

    assertThat(underlines()).hasSize(1)
  }

  @Test
  fun composingText_withSuggestions_keepsDefaultStyle() {
    val inputConnection = createInputConnection(flagEnabled = true, autoCorrect = true)

    inputConnection.setComposingText("hello", 1)

    assertThat(underlines()).isNotEmpty()
  }

  @Test
  fun composingText_withFlagDisabled_keepsDefaultStyle() {
    val inputConnection = createInputConnection(flagEnabled = false, autoCorrect = false)

    inputConnection.setComposingText("hello", 1)

    assertThat(underlines()).isNotEmpty()
  }

  private fun createInputConnection(flagEnabled: Boolean, autoCorrect: Boolean): InputConnection {
    this.flagEnabled = flagEnabled
    manager.updateProperties(view, ReactStylesDiffMap(JavaOnlyMap.of("autoCorrect", autoCorrect)))
    return checkNotNull(view.onCreateInputConnection(EditorInfo()))
  }

  private fun underlines(): Array<UnderlineSpan> {
    val text = checkNotNull(view.text)
    return text.getSpans(0, text.length, UnderlineSpan::class.java)
  }

  private fun assertComposingRegion(start: Int, end: Int) {
    val text = checkNotNull(view.text)
    assertThat(BaseInputConnection.getComposingSpanStart(text)).isEqualTo(start)
    assertThat(BaseInputConnection.getComposingSpanEnd(text)).isEqualTo(end)
  }
}
