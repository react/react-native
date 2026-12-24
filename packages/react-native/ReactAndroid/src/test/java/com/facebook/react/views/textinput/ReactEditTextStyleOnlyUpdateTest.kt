/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.textinput

import android.graphics.Color
import android.text.Editable
import android.text.Layout
import android.text.SpannableString
import android.text.Spanned
import android.text.TextWatcher
import android.text.style.SuggestionSpan
import android.util.DisplayMetrics
import android.view.Gravity
import android.view.inputmethod.BaseInputConnection
import androidx.core.content.res.ResourcesCompat.ID_NULL
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.views.text.ReactTextUpdate
import com.facebook.react.views.text.internal.span.CustomLineHeightSpan
import com.facebook.react.views.text.internal.span.ReactAbsoluteSizeSpan
import com.facebook.react.views.text.internal.span.ReactForegroundColorSpan
import com.facebook.react.views.text.internal.span.ReactUnderlineSpan
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config

/** Tests for TextInput updates whose text matches the native text and only the styling differs. */
@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ReactEditTextStyleOnlyUpdateTest {

  private lateinit var view: ReactEditText
  private lateinit var watcher: CountingTextWatcher

  @Before
  fun setup() {
    setUpFlag(enabled = true)
  }

  @After
  fun tearDown() {
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun appearanceOnlyUpdateSwapsSpansAndKeepsTheText() {
    view.setSelection(2)
    val marker = MarkerSpan()
    text().setSpan(marker, 0, 5, Spanned.SPAN_INCLUSIVE_INCLUSIVE)

    view.maybeSetTextFromState(update("hello", ReactForegroundColorSpan(Color.BLUE)))

    assertThat(text().toString()).isEqualTo("hello")
    assertThat(watcher.changes).isZero()
    assertThat(view.selectionStart).isEqualTo(2)
    assertThat(colors()).containsExactly(Color.BLUE)
    // Spans that aren't ours stay in place.
    assertThat(text().getSpans(0, 5, MarkerSpan::class.java)).containsExactly(marker)
  }

  @Test
  fun appearanceOnlyUpdateRedrawsDecorationsDrawnByTheView() {
    view.maybeSetTextFromState(update("hello", ReactUnderlineSpan(Color.RED)))
    shadowOf(view).clearWasInvalidated()

    view.maybeSetTextFromState(update("hello", ReactUnderlineSpan(Color.BLUE)))

    // Underlines are drawn by the view from their spans, and TextView doesn't redraw when only
    // such spans change.
    assertThat(shadowOf(view).wasInvalidated()).isTrue()
    assertThat(watcher.changes).isZero()
  }

  @Test
  fun removingALayoutSpanReplacesTheText() {
    view.maybeSetTextFromState(
        update("hello", ReactForegroundColorSpan(Color.RED), CustomLineHeightSpan(80f))
    )
    watcher.changes = 0

    view.maybeSetTextFromState(update("hello", ReactForegroundColorSpan(Color.BLUE)))

    assertThat(watcher.changes).isPositive()
    assertThat(text().getSpans(0, 5, CustomLineHeightSpan::class.java)).isEmpty()
  }

  @Test
  fun fontSizeUpdateReplacesTheText() {
    view.maybeSetTextFromState(
        update("hello", ReactForegroundColorSpan(Color.RED), ReactAbsoluteSizeSpan(99))
    )

    assertThat(watcher.changes).isPositive()
  }

  @Test
  fun composingAndSuggestionSpansKeepTheirRangesAndFlags() {
    BaseInputConnection.setComposingSpans(text())
    val suggestion =
        SuggestionSpan(RuntimeEnvironment.getApplication(), arrayOf("help"), 0).also {
          text().setSpan(it, 1, 4, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        }
    val composingStart = BaseInputConnection.getComposingSpanStart(text())
    val composingEnd = BaseInputConnection.getComposingSpanEnd(text())

    view.maybeSetTextFromState(update("hello", ReactForegroundColorSpan(Color.BLUE)))

    assertThat(BaseInputConnection.getComposingSpanStart(text())).isEqualTo(composingStart)
    assertThat(BaseInputConnection.getComposingSpanEnd(text())).isEqualTo(composingEnd)
    assertThat(text().getSpanStart(suggestion)).isEqualTo(1)
    assertThat(text().getSpanEnd(suggestion)).isEqualTo(4)
    assertThat(text().getSpanFlags(suggestion)).isEqualTo(Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
  }

  @Test
  fun repeatedAppearanceUpdatesDoNotAddSpans() {
    repeat(3) { i ->
      view.maybeSetTextFromState(update("hello", ReactForegroundColorSpan(Color.rgb(i, 0, 0))))
    }

    assertThat(colors()).containsExactly(Color.rgb(2, 0, 0))
  }

  @Test
  fun appearanceOnlyUpdateFromJSSwapsSpans() {
    view.maybeSetTextFromJS(update("hello", ReactForegroundColorSpan(Color.BLUE)))

    assertThat(watcher.changes).isZero()
    assertThat(colors()).containsExactly(Color.BLUE)
  }

  @Test
  fun lineHeightUpdateReplacesTheText() {
    view.maybeSetTextFromState(
        update("hello", ReactForegroundColorSpan(Color.RED), CustomLineHeightSpan(80f))
    )

    // Line height changes the layout, which only a text replace reflows.
    assertThat(watcher.changes).isPositive()
    assertThat(text().getSpans(0, 5, CustomLineHeightSpan::class.java)).hasSize(1)
  }

  @Test
  fun updateWithASpanThatIsNotOursReplacesTheText() {
    view.maybeSetTextFromState(update("hello", ReactForegroundColorSpan(Color.BLUE), MarkerSpan()))

    assertThat(watcher.changes).isPositive()
  }

  @Test
  fun textChangeReplacesTheText() {
    view.maybeSetTextFromState(update("help", ReactForegroundColorSpan(Color.BLUE)))

    assertThat(text().toString()).isEqualTo("help")
    assertThat(watcher.changes).isPositive()
    assertThat(colors()).containsExactly(Color.BLUE)
  }

  @Test
  fun withTheFlagOffAnAppearanceOnlyUpdateReplacesTheText() {
    ReactNativeFeatureFlags.dangerouslyReset()
    setUpFlag(enabled = false)

    view.maybeSetTextFromState(update("hello", ReactForegroundColorSpan(Color.BLUE)))

    assertThat(watcher.changes).isPositive()
    assertThat(colors()).containsExactly(Color.BLUE)
  }

  private fun setUpFlag(enabled: Boolean) {
    ReactNativeFeatureFlagsForTests.setUp()
    ReactNativeFeatureFlags.dangerouslyForceOverride(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enableTextInputStyleOnlyUpdatesAndroid(): Boolean = enabled
        }
    )
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics())
    val themedContext =
        ThemedReactContext(
            createTestReactApplicationContext(),
            RuntimeEnvironment.getApplication(),
            null,
            ID_NULL,
        )
    view = ReactTextInputManager().createViewInstance(themedContext)
    view.maybeSetTextFromState(update("hello", ReactForegroundColorSpan(Color.RED)))
    watcher = CountingTextWatcher().also { view.addTextChangedListener(it) }
  }

  private fun text(): Editable = checkNotNull(view.text)

  private fun colors(): List<Int> =
      text().getSpans(0, text().length, ReactForegroundColorSpan::class.java).map {
        it.foregroundColor
      }

  private fun update(text: String, vararg spans: Any, eventCount: Int = 0): ReactTextUpdate =
      ReactTextUpdate(
          SpannableString(text).apply {
            for (span in spans) {
              setSpan(span, 0, length, Spanned.SPAN_INCLUSIVE_INCLUSIVE)
            }
          },
          eventCount,
          Gravity.START,
          Layout.BREAK_STRATEGY_HIGH_QUALITY,
          0,
      )

  private class MarkerSpan

  private class CountingTextWatcher : TextWatcher {
    var changes = 0

    override fun beforeTextChanged(s: CharSequence?, start: Int, count: Int, after: Int) = Unit

    override fun onTextChanged(s: CharSequence?, start: Int, before: Int, count: Int) {
      changes++
    }

    override fun afterTextChanged(s: Editable?) = Unit
  }
}
