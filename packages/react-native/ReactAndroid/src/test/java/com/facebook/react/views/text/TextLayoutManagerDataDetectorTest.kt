/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.content.Context
import android.text.SpannableString
import android.text.Spanned
import android.text.style.URLSpan
import android.text.util.Linkify
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.mapbuffer.WritableMapBuffer
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ReactAccessibilityDelegate
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.yoga.YogaMeasureMode
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config

/** `dataDetectorType` turns the matching data into [URLSpan]s in a [PreparedLayout]. */
@OptIn(UnstableReactNativeAPI::class)
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34], shadows = [ShadowNativeLoader::class])
class TextLayoutManagerDataDetectorTest {

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enablePreparedTextLayout(): Boolean = true
        },
    )
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(RuntimeEnvironment.getApplication())
  }

  @After
  fun tearDown() {
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun `link detects web URLs only`() {
    assertThat(urls(layout("link"))).containsExactly("https://reactnative.dev")
  }

  @Test
  fun `email detects email addresses only`() {
    assertThat(urls(layout("email"))).containsExactly("mailto:hello@example.com")
  }

  @Test
  fun `phoneNumber detects phone numbers only`() {
    assertThat(urls(layout("phoneNumber"))).containsExactly("tel:+16502530000")
  }

  @Test
  fun `all detects every kind`() {
    assertThat(urls(layout("all")))
        .containsExactlyInAnyOrder(
            "https://reactnative.dev",
            "mailto:hello@example.com",
            "tel:+16502530000",
        )
  }

  @Test
  fun `all does not look for map addresses`() {
    assertThat(TextLayoutManager.dataDetectorLinkifyMask("all", TEXT))
        .isEqualTo(Linkify.WEB_URLS or Linkify.EMAIL_ADDRESSES or Linkify.PHONE_NUMBERS)
  }

  @Test
  fun `kinds of data the text cannot hold are not looked for`() {
    assertThat(TextLayoutManager.dataDetectorLinkifyMask("all", "Call me at 12 maybe")).isZero()
    assertThat(TextLayoutManager.dataDetectorLinkifyMask("all", "Room 123"))
        .isEqualTo(Linkify.PHONE_NUMBERS)
    assertThat(TextLayoutManager.dataDetectorLinkifyMask("all", "Go to reactnative.dev"))
        .isEqualTo(Linkify.WEB_URLS)
    assertThat(TextLayoutManager.dataDetectorLinkifyMask("all", "Write to a@b"))
        .isEqualTo(Linkify.EMAIL_ADDRESSES)
    assertThat(TextLayoutManager.dataDetectorLinkifyMask("email", "No address here.")).isZero()
  }

  @Test
  fun `phone numbers in non-ASCII digits are looked for`() {
    for (number in listOf("۰۹۱۲۳۴۵۶۷۸۹", "٠٩١٢٣٤٥٦٧٨٩", "०९१२३४५६७८९")) {
      val text = "Call $number"
      assertThat(TextLayoutManager.dataDetectorLinkifyMask("phoneNumber", text))
          .isEqualTo(Linkify.PHONE_NUMBERS)
      // Whatever Linkify finds is kept.
      val plain = SpannableString(text)
      Linkify.addLinks(plain, Linkify.PHONE_NUMBERS)
      assertThat(urls(layout("phoneNumber", text = text)))
          .containsExactlyElementsOf(
              plain.getSpans(0, plain.length, URLSpan::class.java).map { it.url }
          )
    }
  }

  @Test
  fun `nested Text with a role of its own keeps its behavior`() {
    val layout =
        layout(
            "link",
            fragments =
                listOf(
                    "Read " to null,
                    "https://reactnative.dev" to "link",
                    " or https://example.com" to null,
                ),
        )

    assertThat(urls(layout)).containsExactly("https://example.com")
  }

  @Test
  fun `a link partly in nested Text with a role of its own is not detected`() {
    val layout =
        layout(
            "link",
            fragments = listOf("Go to https://react" to null, "native.dev now" to "button"),
        )

    assertThat(urls(layout)).isEmpty()
  }

  @Test
  fun `nested Text with the role of the root Text gets links`() {
    // A pressable root Text has the link role, and nested Text inherits it.
    val layout =
        layout(
            "link",
            baseRole = "link",
            fragments = listOf("Read " to "link", "https://reactnative.dev" to "link"),
        )

    assertThat(urls(layout)).containsExactly("https://reactnative.dev")
  }

  @Test
  fun `role and accessibilityRole with the same meaning are the same role`() {
    val layout =
        layout(
            "link",
            baseRole = "link",
            fragments = listOf("Read https://reactnative.dev" to ROLE_LINK),
        )

    assertThat(urls(layout)).containsExactly("https://reactnative.dev")
  }

  @Test
  fun `nested Text with another role than the pressable root Text keeps its behavior`() {
    val layout =
        layout(
            "link",
            baseRole = "link",
            fragments =
                listOf(
                    "Read https://reactnative.dev " to "link",
                    "https://example.com" to "button",
                ),
        )

    assertThat(urls(layout)).containsExactly("https://reactnative.dev")
  }

  @Test
  fun `none adds no links`() {
    assertThat(urls(layout("none"))).isEmpty()
  }

  @Test
  fun `no data detector type adds no links`() {
    assertThat(urls(layout(null))).isEmpty()
  }

  @Test
  fun `links keep their text offsets`() {
    val text = layout("link").layout.text as Spanned
    val span = text.getSpans(0, text.length, URLSpan::class.java).single()
    assertThat(text.subSequence(text.getSpanStart(span), text.getSpanEnd(span)).toString())
        .isEqualTo("https://reactnative.dev")
  }

  @Test
  fun `the link color is set only when links are added`() {
    val context = RuntimeEnvironment.getApplication()
    assertThat(layout("link", linkColorContext = context).layout.paint.linkColor)
        .isEqualTo(DefaultStyleValuesUtil.getDefaultTextColorLink(context))
        .isNotZero()
    assertThat(layout("link").layout.paint.linkColor)
        .isEqualTo(DefaultStyleValuesUtil.getDefaultTextColorLink(null))
    assertThat(layout(null, linkColorContext = context).layout.paint.linkColor).isZero()
    assertThat(layout("none", linkColorContext = context).layout.paint.linkColor).isZero()
    assertThat(
            layout("link", text = "Nothing to see", linkColorContext = context)
                .layout
                .paint
                .linkColor
        )
        .isZero()
  }

  @Test
  fun `an ellipsized text keeps its visible links`() {
    val layout = layout("all", maximumNumberOfLines = 1, width = 120f)

    assertThat(layout.layout.lineCount).isEqualTo(1)
    val text = layout.layout.text as Spanned
    val first = text.getSpans(0, text.length, URLSpan::class.java).minBy { text.getSpanStart(it) }
    assertThat(first.url).isEqualTo("https://reactnative.dev")
    assertThat(urls(layout)).hasSize(3)
  }

  private fun layout(
      dataDetectorType: String?,
      text: String = TEXT,
      maximumNumberOfLines: Int? = null,
      width: Float = 300f,
      linkColorContext: Context? = null,
      baseRole: String? = null,
      fragments: List<Pair<String, String?>> = listOf(text to baseRole),
  ): PreparedLayout {
    val fragmentBuffers = WritableMapBuffer()
    for ((i, fragment) in fragments.withIndex()) {
      fragmentBuffers.put(
          i,
          WritableMapBuffer()
              .put(TextLayoutManager.FR_KEY_STRING, fragment.first)
              .put(TextLayoutManager.FR_KEY_REACT_TAG, 42 + i)
              .put(TextLayoutManager.FR_KEY_TEXT_ATTRIBUTES, textAttributes(fragment.second)),
      )
    }
    val attributedString =
        WritableMapBuffer()
            .put(TextLayoutManager.AS_KEY_FRAGMENTS, fragmentBuffers)
            .put(TextLayoutManager.AS_KEY_BASE_ATTRIBUTES, textAttributes(baseRole))
    val paragraphAttributes =
        WritableMapBuffer()
            .put(TextLayoutManager.PA_KEY_TEXT_BREAK_STRATEGY, "highQuality")
            .put(TextLayoutManager.PA_KEY_HYPHENATION_FREQUENCY, "none")
    dataDetectorType?.let {
      paragraphAttributes.put(TextLayoutManager.PA_KEY_DATA_DETECTOR_TYPE, it)
    }
    maximumNumberOfLines?.let {
      paragraphAttributes
          .put(TextLayoutManager.PA_KEY_MAX_NUMBER_OF_LINES, it)
          .put(TextLayoutManager.PA_KEY_ELLIPSIZE_MODE, "tail")
    }

    return TextLayoutManager.createPreparedLayout(
        RuntimeEnvironment.getApplication().assets,
        0,
        readable(attributedString),
        readable(paragraphAttributes),
        width,
        YogaMeasureMode.EXACTLY,
        Float.NaN,
        YogaMeasureMode.UNDEFINED,
        null,
        null,
        linkColorContext,
    )
  }

  /** Text attributes with [role] as the `accessibilityRole`, or as the `role` for [ROLE_LINK]. */
  private fun textAttributes(role: String?): WritableMapBuffer {
    val attributes = WritableMapBuffer().put(TextAttributeProps.TA_KEY_FONT_SIZE, 16.0)
    when (role) {
      null -> {}
      ROLE_LINK ->
          attributes.put(
              TextAttributeProps.TA_KEY_ROLE,
              ReactAccessibilityDelegate.Role.LINK.ordinal,
          )
      else -> attributes.put(TextAttributeProps.TA_KEY_ACCESSIBILITY_ROLE, role)
    }
    return attributes
  }

  private fun urls(layout: PreparedLayout): List<String> {
    val text = layout.layout.text as Spanned
    return text.getSpans(0, text.length, URLSpan::class.java).map { it.url }
  }

  private companion object {
    const val ROLE_LINK = "role=link"
    const val TEXT =
        "See https://reactnative.dev, write to hello@example.com or call +1 650-253-0000"
  }
}
