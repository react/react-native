/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.textinput

import android.graphics.Color
import android.graphics.Typeface
import android.text.Layout
import android.text.Spannable
import android.text.SpannableStringBuilder
import android.util.DisplayMetrics
import android.view.Gravity
import androidx.core.content.res.ResourcesCompat.ID_NULL
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.StateWrapper
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.views.text.ReactTextUpdate
import com.facebook.react.views.text.internal.span.CustomLetterSpacingSpan
import com.facebook.react.views.text.internal.span.CustomLineHeightSpan
import com.facebook.react.views.text.internal.span.CustomStyleSpan
import com.facebook.react.views.text.internal.span.ReactAbsoluteSizeSpan
import com.facebook.react.views.text.internal.span.ReactBackgroundColorSpan
import com.facebook.react.views.text.internal.span.ReactClickableSpan
import com.facebook.react.views.text.internal.span.ReactForegroundColorSpan
import com.facebook.react.views.text.internal.span.ReactFragmentIndexSpan
import com.facebook.react.views.text.internal.span.ReactOpacitySpan
import com.facebook.react.views.text.internal.span.ReactSpan
import com.facebook.react.views.text.internal.span.ReactStrikethroughSpan
import com.facebook.react.views.text.internal.span.ReactUnderlineSpan
import com.facebook.react.views.text.internal.span.ShadowStyleSpan
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.mock
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ReactEditTextIdenticalStateUpdateTest {

  private lateinit var view: ReactEditText

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics())
  }

  @Test
  fun `typed text that state sends back is not replaced`() {
    createView()
    view.maybeSetTextFromState(update("abc", ::red))
    val spans = currentReactSpans()

    // The user types a character; inclusive spans grow over it.
    view.text!!.append("d")
    view.maybeSetTextFromState(update("abcd", ::red))

    assertThat(view.text.toString()).isEqualTo("abcd")
    assertThat(currentReactSpans()).containsExactlyInAnyOrderElementsOf(spans)
  }

  @Test
  fun `identical text is replaced when the flag is off`() {
    createView(skipIdenticalUpdates = false)
    assertApplied(update("abc", ::red), update("abc", ::red))
  }

  @Test
  fun `a style change with the same text is applied`() {
    createView()
    view.maybeSetTextFromState(update("abc", ::red))

    view.maybeSetTextFromState(update("abc", { ReactForegroundColorSpan(Color.BLUE) }))

    assertThat(colorSpan().foregroundColor).isEqualTo(Color.BLUE)
  }

  @Test
  fun `a span range change with the same text is applied`() {
    createView()
    view.maybeSetTextFromState(update("abc", ::red))

    view.maybeSetTextFromState(update("abc", ::red, end = 1))

    assertThat(view.text!!.getSpanEnd(colorSpan())).isEqualTo(1)
  }

  @Test
  fun `a span flags change with the same text is applied`() {
    createView()
    assertApplied(
        update("abc", ::red),
        update("abc", ::red, flags = Spannable.SPAN_EXCLUSIVE_INCLUSIVE),
    )
  }

  @Test
  fun `an added span with the same text is applied`() {
    createView()
    assertApplied(update("abc", ::red), update("abc", ::red, { ReactOpacitySpan(0.5f) }))
  }

  @Test
  fun `a span that stops matching the view style is applied`() {
    createView(textColor = Color.RED)
    // The red span equals the view color, so it is stripped and the view color draws the text.
    view.maybeSetTextFromState(update("abc", ::red))
    view.setTextColor(Color.BLACK)

    view.maybeSetTextFromState(update("abc", ::red))

    assertThat(colorSpan().foregroundColor).isEqualTo(Color.RED)
  }

  @Test
  fun `a break strategy change with the same text is applied`() {
    createView()
    view.maybeSetTextFromState(update("abc", ::red))

    view.maybeSetTextFromState(
        update("abc", ::red, breakStrategy = Layout.BREAK_STRATEGY_HIGH_QUALITY)
    )

    assertThat(view.breakStrategy).isEqualTo(Layout.BREAK_STRATEGY_HIGH_QUALITY)
  }

  @Test
  fun `typing at a fragment boundary is applied when state splits fragments differently`() {
    createView()
    view.maybeSetTextFromState(twoFragments("ab", "cd"))
    // Inclusive spans on both sides of the boundary grow over the typed character.
    view.text!!.insert(2, "x")

    assertApplied(null, twoFragments("abx", "cd"))
  }

  @Test
  fun `identical text with line height is not replaced`() {
    createView()
    assertSkipped(
        update("abc", ::red, { CustomLineHeightSpan(40f) }),
        update("abc", ::red, { CustomLineHeightSpan(40f) }),
    )
  }

  @Test
  fun `identical text with a custom font is not replaced`() {
    createView()
    assertSkipped(update("abc", ::bold), update("abc", ::bold))
  }

  @Test
  fun `a font weight change with the same text is applied`() {
    createView()
    assertApplied(update("abc", ::bold), update("abc", { customStyle(weight = 300) }))
  }

  @Test
  fun `identical text with an underline is not replaced`() {
    createView()
    assertSkipped(
        update("abc", ::red, { ReactUnderlineSpan(Color.RED) }),
        update("abc", ::red, { ReactUnderlineSpan(Color.RED) }),
    )
  }

  @Test
  fun `an update with a span kind that cannot be compared is applied`() {
    createView()
    assertApplied(
        update("abc", ::red, { ReactClickableSpan(7) }),
        update("abc", ::red, { ReactClickableSpan(7) }),
    )
  }

  @Test
  fun `a keyboard span on the text does not block the skip and is kept`() {
    createView()
    view.maybeSetTextFromState(update("abc", ::red))
    val keyboardSpan = Any()
    view.text!!.setSpan(
        keyboardSpan,
        0,
        3,
        Spannable.SPAN_EXCLUSIVE_EXCLUSIVE or Spannable.SPAN_COMPOSING,
    )

    assertSkipped(null, update("abc", ::red))
    assertThat(view.text!!.getSpanStart(keyboardSpan)).isEqualTo(0)
  }

  @Test
  fun `identical text from a JS command is still replaced`() {
    createView()
    view.maybeSetTextFromState(update("abc", ::red))
    val spans = currentReactSpans()

    view.maybeSetTextFromJS(
        ReactTextUpdate(SpannableStringBuilder("abc"), 0, Gravity.NO_GRAVITY, 0, 0)
    )

    assertThat(currentReactSpans()).doesNotContainAnyElementsOf(spans)
  }

  @Test
  fun `the selection is kept when an update is skipped`() {
    createView()
    view.maybeSetTextFromState(update("abcd", ::red))
    view.setSelection(2)

    view.maybeSetTextFromState(update("abcd", ::red))

    assertThat(view.selectionStart).isEqualTo(2)
    assertThat(view.selectionEnd).isEqualTo(2)
  }

  @Test
  fun `empty text is always applied`() {
    createView()
    view.maybeSetTextFromState(update("abc", ::red))

    view.maybeSetTextFromState(
        ReactTextUpdate(SpannableStringBuilder(""), 0, Gravity.NO_GRAVITY, 0, 0)
    )

    assertThat(view.text.toString()).isEmpty()
  }

  @Test
  fun `span kinds compare their styles`() {
    val assets = RuntimeEnvironment.getApplication().assets
    val cases: List<Triple<ReactSpan, ReactSpan, ReactSpan>> =
        listOf(
            Triple(ReactAbsoluteSizeSpan(10), ReactAbsoluteSizeSpan(10), ReactAbsoluteSizeSpan(12)),
            Triple(
                CustomLetterSpacingSpan(1f),
                CustomLetterSpacingSpan(1f),
                CustomLetterSpacingSpan(2f),
            ),
            Triple(ReactOpacitySpan(0.5f), ReactOpacitySpan(0.5f), ReactOpacitySpan(1f)),
            Triple(
                ReactBackgroundColorSpan(Color.RED),
                ReactBackgroundColorSpan(Color.RED),
                ReactBackgroundColorSpan(Color.BLUE),
            ),
            Triple(
                ShadowStyleSpan(1f, 1f, 2f, Color.BLACK),
                ShadowStyleSpan(1f, 1f, 2f, Color.BLACK),
                ShadowStyleSpan(1f, 1f, 3f, Color.BLACK),
            ),
            Triple(
                ReactStrikethroughSpan(Color.RED),
                ReactStrikethroughSpan(Color.RED),
                ReactStrikethroughSpan(Color.BLUE),
            ),
            Triple(
                CustomStyleSpan(Typeface.NORMAL, Typeface.BOLD, null, null, null, assets, 0),
                CustomStyleSpan(Typeface.NORMAL, Typeface.BOLD, null, null, null, assets, 0),
                CustomStyleSpan(Typeface.NORMAL, Typeface.BOLD, null, null, null, assets, 300),
            ),
        )
    for ((span, same, different) in cases) {
      assertThat(span.hasSameStyle(same)).describedAs("%s same", span).isTrue()
      assertThat(span.hasSameStyle(different)).describedAs("%s different", span).isFalse()
      assertThat(span.hasSameStyle(ReactForegroundColorSpan(Color.RED)))
          .describedAs("%s other kind", span)
          .isFalse()
    }
  }

  private fun createView(skipIdenticalUpdates: Boolean = true, textColor: Int = Color.BLACK) {
    if (skipIdenticalUpdates) {
      ReactNativeFeatureFlags.override(
          object : ReactNativeFeatureFlagsDefaults() {
            override fun skipIdenticalTextInputStateUpdatesAndroid(): Boolean = true
          },
      )
    }
    val reactContext = createTestReactApplicationContext()
    val themedContext =
        ThemedReactContext(reactContext, RuntimeEnvironment.getApplication(), null, ID_NULL)
    view = ReactTextInputManager().createViewInstance(themedContext)
    view.id = 42
    view.setTextColor(textColor)
    view.stateWrapper = mock<StateWrapper>()
  }

  /** Applies [first] (if any), then [second], and checks that [second] was skipped. */
  private fun assertSkipped(first: ReactTextUpdate?, second: ReactTextUpdate) {
    first?.let { view.maybeSetTextFromState(it) }
    val spans = currentReactSpans()

    view.maybeSetTextFromState(second)

    assertThat(spans).isNotEmpty
    assertThat(currentReactSpans()).containsExactlyInAnyOrderElementsOf(spans)
  }

  /** Applies [first] (if any), then [second], and checks that [second] replaced the text. */
  private fun assertApplied(first: ReactTextUpdate?, second: ReactTextUpdate) {
    first?.let { view.maybeSetTextFromState(it) }
    val spans = currentReactSpans()

    view.maybeSetTextFromState(second)

    assertThat(view.text.toString()).isEqualTo(second.text.toString())
    assertThat(currentReactSpans()).doesNotContainAnyElementsOf(spans)
  }

  private fun currentReactSpans(): List<Any> =
      view.text!!.getSpans(0, view.text!!.length, Any::class.java).filter {
        it is com.facebook.react.views.text.internal.span.ReactSpan
      }

  private fun colorSpan(): ReactForegroundColorSpan =
      view.text!!.getSpans(0, view.text!!.length, ReactForegroundColorSpan::class.java).single()

  private fun red(): Any = ReactForegroundColorSpan(Color.RED)

  private fun bold(): Any = customStyle(weight = Typeface.BOLD)

  private fun customStyle(weight: Int): Any =
      CustomStyleSpan(
          Typeface.NORMAL,
          weight,
          null,
          null,
          null,
          RuntimeEnvironment.getApplication().assets,
      )

  private fun update(
      text: String,
      vararg spans: () -> Any,
      end: Int = text.length,
      flags: Int = Spannable.SPAN_INCLUSIVE_INCLUSIVE,
      breakStrategy: Int = Layout.BREAK_STRATEGY_SIMPLE,
  ): ReactTextUpdate {
    val sb = SpannableStringBuilder(text)
    for (span in spans) {
      sb.setSpan(span(), 0, end, flags)
    }
    sb.setSpan(ReactFragmentIndexSpan(0), 0, text.length, Spannable.SPAN_INCLUSIVE_INCLUSIVE)
    return ReactTextUpdate(sb, 0, Gravity.NO_GRAVITY, breakStrategy, 0)
  }

  private fun twoFragments(first: String, second: String): ReactTextUpdate {
    val sb = SpannableStringBuilder(first + second)
    val flags = Spannable.SPAN_INCLUSIVE_INCLUSIVE
    sb.setSpan(ReactForegroundColorSpan(Color.RED), 0, first.length, flags)
    sb.setSpan(ReactFragmentIndexSpan(0), 0, first.length, flags)
    sb.setSpan(ReactForegroundColorSpan(Color.BLUE), first.length, sb.length, flags)
    sb.setSpan(ReactFragmentIndexSpan(1), first.length, sb.length, flags)
    return ReactTextUpdate(sb, 0, Gravity.NO_GRAVITY, Layout.BREAK_STRATEGY_SIMPLE, 0)
  }
}
