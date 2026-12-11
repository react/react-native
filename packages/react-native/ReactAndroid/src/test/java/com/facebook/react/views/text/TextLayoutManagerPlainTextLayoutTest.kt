/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.graphics.Color
import android.text.Spanned
import android.text.TextPaint
import android.text.style.CharacterStyle
import android.text.style.MetricAffectingSpan
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.mapbuffer.MapBuffer
import com.facebook.react.common.mapbuffer.ReadableMapBuffer
import com.facebook.react.common.mapbuffer.WritableMapBuffer
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ReactAccessibilityDelegate.Role
import com.facebook.react.views.text.internal.span.ReactFragmentIndexSpan
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.yoga.YogaMeasureMode
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.AdditionalAnswers.delegatesTo
import org.mockito.Mockito.doReturn
import org.mockito.Mockito.mock
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

@OptIn(UnstableReactNativeAPI::class)
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34], shadows = [ShadowNativeLoader::class])
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class TextLayoutManagerPlainTextLayoutTest {
  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    setPlainTextLayout(true)
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(RuntimeEnvironment.getApplication())
  }

  private fun setPlainTextLayout(enabled: Boolean) {
    ReactNativeFeatureFlags.dangerouslyReset()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enablePreparedTextLayout(): Boolean = true

          override fun enablePlainTextLayoutAndroid(): Boolean = enabled
        },
    )
  }

  @After
  fun tearDown() {
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun `plain text is laid out without style spans`() {
    val layout = prepare(fragment("Plain text", 42, attributes(color = Color.RED)))

    val text = layout.layout.text as Spanned
    assertThat(styleSpans(text)).isEmpty()
    val indexSpans = text.getSpans(0, text.length, ReactFragmentIndexSpan::class.java)
    assertThat(indexSpans).hasSize(1)
    assertThat(indexSpans.single().fragmentIndex).isEqualTo(0)
    assertThat(layout.reactTags).containsExactly(42)
    assertThat(layout.sourceText.toString()).isEqualTo("Plain text")
  }

  @Test
  fun `plain text carries its styles on the paint`() {
    assertPaintMatchesSpans(fontWeightAdjustment = 0)
  }

  @Test
  fun `plain text carries its styles on the paint with a font weight adjustment`() {
    assertPaintMatchesSpans(fontWeightAdjustment = 300)
  }

  @Test
  fun `italic plain text with a font weight adjustment matches spans`() {
    assertPaintMatchesSpans(fontWeightAdjustment = 300, attributes(fontStyle = "italic"))
  }

  private fun assertPaintMatchesSpans(
      fontWeightAdjustment: Int,
      attrs: WritableMapBuffer =
          attributes(
              color = Color.RED,
              fontWeight = "bold",
              letterSpacing = 2.0,
              fontFamily = "serif",
          ),
  ) {
    val fragments = arrayOf(fragment("Plain text", 42, attrs))
    val plain =
        prepare(fragments, paragraphAttributes(), fontWeightAdjustment = fontWeightAdjustment)
    assertThat(styleSpans(plain.layout.text as Spanned)).isEmpty()
    setPlainTextLayout(false)
    val spanned =
        prepare(fragments, paragraphAttributes(), fontWeightAdjustment = fontWeightAdjustment)

    // What Android draws the spanned text with: its paint with its spans applied.
    val text = spanned.layout.text as Spanned
    val expected = TextPaint(spanned.layout.paint)
    text.getSpans(0, text.length, MetricAffectingSpan::class.java).forEach {
      it.updateMeasureState(expected)
    }
    text.getSpans(0, text.length, CharacterStyle::class.java).forEach {
      it.updateDrawState(expected)
    }

    val paint = plain.layout.paint
    assertThat(paint.textSize).isEqualTo(expected.textSize)
    assertThat(paint.color).isEqualTo(expected.color)
    assertThat(paint.letterSpacing).isEqualTo(expected.letterSpacing)
    assertThat(paint.typeface.weight).isEqualTo(expected.typeface.weight)
    assertThat(paint.typeface.style).isEqualTo(expected.typeface.style)
    assertThat(paint.isFakeBoldText).isEqualTo(expected.isFakeBoldText)
    assertThat(paint.textSkewX).isEqualTo(expected.textSkewX)
    assertThat(paint.isSubpixelText).isEqualTo(expected.isSubpixelText)
    assertThat(paint.isLinearText).isEqualTo(expected.isLinearText)
    assertThat(paint.fontFeatureSettings).isEqualTo(expected.fontFeatureSettings)
  }

  @Test
  fun `plain text measures like the same text with spans`() {
    val paragraphs =
        listOf(
            paragraphAttributes(),
            paragraphAttributes()
                .put(TextLayoutManager.PA_KEY_MAX_NUMBER_OF_LINES, 1)
                .put(TextLayoutManager.PA_KEY_ELLIPSIZE_MODE, "tail"),
            paragraphAttributes().put(TextLayoutManager.PA_KEY_INCLUDE_FONT_PADDING, false),
        )
    val texts =
        listOf(
            "Text long enough to wrap onto more lines",
            "First line\nsecond line",
            "Ends with a newline\n",
            "",
        )
    for ((width, paragraph, text) in
        listOf(300f, 40f).flatMap { w ->
          paragraphs.flatMap { p -> texts.map { t -> Triple(w, p, t) } }
        }) {
      val attrs = attributes(color = Color.BLUE, fontWeight = "bold", letterSpacing = 1.0)
      setPlainTextLayout(true)
      val plain = prepare(arrayOf(fragment(text, 7, attrs)), paragraph, width)
      setPlainTextLayout(false)
      val spanned = prepare(arrayOf(fragment(text, 7, attrs)), paragraph, width)

      assertThat(styleSpans(spanned.layout.text as Spanned)).isNotEmpty()
      assertThat(plain.layout.width).isEqualTo(spanned.layout.width)
      assertThat(plain.layout.height).isEqualTo(spanned.layout.height)
      assertThat(plain.layout.lineCount).isEqualTo(spanned.layout.lineCount)
      for (line in 0 until plain.layout.lineCount) {
        assertThat(plain.layout.getLineEnd(line)).isEqualTo(spanned.layout.getLineEnd(line))
        assertThat(plain.layout.getLineWidth(line)).isEqualTo(spanned.layout.getLineWidth(line))
        assertThat(plain.layout.getLineTop(line)).isEqualTo(spanned.layout.getLineTop(line))
        assertThat(plain.layout.getLineAscent(line)).isEqualTo(spanned.layout.getLineAscent(line))
        assertThat(plain.layout.getLineDescent(line)).isEqualTo(spanned.layout.getLineDescent(line))
        assertThat(plain.layout.getEllipsisCount(line))
            .isEqualTo(spanned.layout.getEllipsisCount(line))
      }
    }
  }

  @Test
  fun `full opacity and a transparent background stay plain`() {
    val layout =
        prepare(
            fragment(
                "Plain text",
                42,
                attributes(opacity = 1.0, backgroundColor = Color.TRANSPARENT),
            ),
        )

    assertThat(styleSpans(layout.layout.text as Spanned)).isEmpty()
  }

  @Test
  fun `text that needs spans keeps them`() {
    val cases =
        listOf(
            arrayOf(fragment("One ", 1), fragment("two", 2)),
            arrayOf(fragment("Underlined", 1, attributes(textDecorationLine = "underline"))),
            arrayOf(fragment("Link", 1, attributes(role = Role.LINK))),
            arrayOf(fragment("Background", 1, attributes(backgroundColor = Color.YELLOW))),
            arrayOf(fragment("Translucent", 1, attributes(opacity = 0.5))),
            arrayOf(fragment("Line height", 1, attributes(lineHeight = 30.0))),
            arrayOf(fragment("Struck", 1, attributes(textDecorationLine = "strikethrough"))),
            arrayOf(fragment("Shadow", 1, attributes(shadowRadius = 2.0))),
            arrayOf(
                fragment("\uFFFC", 1)
                    .put(TextLayoutManager.FR_KEY_IS_ATTACHMENT, true)
                    .put(TextLayoutManager.FR_KEY_WIDTH, 10.0)
                    .put(TextLayoutManager.FR_KEY_HEIGHT, 10.0),
            ),
        )

    for (fragments in cases) {
      val text = prepare(*fragments).layout.text as Spanned
      assertThat(styleSpans(text)).describedAs(text.toString()).isNotEmpty()
    }
  }

  @Test
  fun `text that fits its font size to its box keeps spans`() {
    val layout =
        prepare(
            arrayOf(fragment("Fitted", 1)),
            paragraphAttributes().put(TextLayoutManager.PA_KEY_ADJUST_FONT_SIZE_TO_FIT, true),
        )

    assertThat(styleSpans(layout.layout.text as Spanned)).isNotEmpty()
  }

  @Test
  fun `a fragment with other font metrics than its paragraph keeps spans`() {
    // <Text style={{fontSize: 16}}><Text style={{fontWeight: 'bold'}}>…</Text></Text>
    for (attrs in
        listOf(
            attributes(fontWeight = "bold"),
            attributes(fontSize = 20.0),
            attributes(letterSpacing = 1.0),
            attributes(fontFamily = "serif"),
            attributes(fontStyle = "italic"),
        )) {
      val layout =
          prepare(
              arrayOf(fragment("Nested", 1, attrs)),
              paragraphAttributes(),
              baseAttributes = attributes(),
          )

      assertThat(styleSpans(layout.layout.text as Spanned)).isNotEmpty()
    }
  }

  @Test
  fun `a fragment with only another color than its paragraph stays plain`() {
    val layout =
        prepare(
            arrayOf(fragment("Nested", 1, attributes(color = Color.RED))),
            paragraphAttributes(),
            baseAttributes = attributes(),
        )

    assertThat(styleSpans(layout.layout.text as Spanned)).isEmpty()
    assertThat(layout.layout.paint.color).isEqualTo(Color.RED)
  }

  @Test
  fun `text a view manager callback post-processes keeps spans`() {
    val callback =
        PreparedLayoutTextViewManager(
            object : ReactTextViewManagerCallback {
              override fun onPostProcessSpannable(text: android.text.Spannable) = Unit
            },
        )

    val layout =
        prepare(arrayOf(fragment("Plain text", 42)), paragraphAttributes(), callback = callback)

    assertThat(styleSpans(layout.layout.text as Spanned)).isNotEmpty()
  }

  @Test
  fun `text a custom callback receives keeps spans`() {
    val callback =
        object : ReactTextViewManagerCallback {
          override fun onPostProcessSpannable(text: android.text.Spannable) = Unit
        }

    val layout =
        prepare(arrayOf(fragment("Plain text", 42)), paragraphAttributes(), callback = callback)

    assertThat(styleSpans(layout.layout.text as Spanned)).isNotEmpty()
  }

  @Test
  fun `text a view manager subclass post-processes keeps spans`() {
    val callback =
        object : ReactTextViewManager() {
          override fun onPostProcessSpannable(text: android.text.Spannable) = Unit
        }

    val layout =
        prepare(arrayOf(fragment("Plain text", 42)), paragraphAttributes(), callback = callback)

    assertThat(styleSpans(layout.layout.text as Spanned)).isNotEmpty()
  }

  @Test
  fun `a view manager without a callback keeps text plain`() {
    val layout =
        prepare(
            arrayOf(fragment("Plain text", 42)),
            paragraphAttributes(),
            callback = PreparedLayoutTextViewManager(),
        )

    assertThat(styleSpans(layout.layout.text as Spanned)).isEmpty()
  }

  @Test
  fun `disabled flag keeps spans for plain text`() {
    setPlainTextLayout(false)

    val layout = prepare(fragment("Plain text", 42))

    assertThat(styleSpans(layout.layout.text as Spanned)).isNotEmpty()
  }

  private fun styleSpans(text: Spanned): List<Any> =
      text.getSpans(0, text.length, MetricAffectingSpan::class.java).toList() +
          text.getSpans(0, text.length, CharacterStyle::class.java).toList()

  private fun attributes(
      fontSize: Double = 16.0,
      shadowRadius: Double? = null,
      color: Int? = null,
      backgroundColor: Int? = null,
      opacity: Double? = null,
      fontWeight: String? = null,
      fontFamily: String? = null,
      fontStyle: String? = null,
      letterSpacing: Double? = null,
      lineHeight: Double? = null,
      textDecorationLine: String? = null,
      role: Role? = null,
  ): WritableMapBuffer =
      WritableMapBuffer().apply {
        put(TextAttributeProps.TA_KEY_FONT_SIZE, fontSize)
        shadowRadius?.let {
          put(TextAttributeProps.TA_KEY_TEXT_SHADOW_RADIUS, it)
          put(TextAttributeProps.TA_KEY_TEXT_SHADOW_COLOR, Color.BLACK)
        }
        color?.let { put(TextAttributeProps.TA_KEY_FOREGROUND_COLOR, it) }
        backgroundColor?.let { put(TextAttributeProps.TA_KEY_BACKGROUND_COLOR, it) }
        opacity?.let { put(TextAttributeProps.TA_KEY_OPACITY, it) }
        fontWeight?.let { put(TextAttributeProps.TA_KEY_FONT_WEIGHT, it) }
        fontFamily?.let { put(TextAttributeProps.TA_KEY_FONT_FAMILY, it) }
        fontStyle?.let { put(TextAttributeProps.TA_KEY_FONT_STYLE, it) }
        letterSpacing?.let { put(TextAttributeProps.TA_KEY_LETTER_SPACING, it) }
        lineHeight?.let { put(TextAttributeProps.TA_KEY_LINE_HEIGHT, it) }
        textDecorationLine?.let { put(TextAttributeProps.TA_KEY_TEXT_DECORATION_LINE, it) }
        role?.let { put(TextAttributeProps.TA_KEY_ROLE, it.ordinal) }
      }

  private fun fragment(
      text: String,
      tag: Int,
      attrs: WritableMapBuffer = attributes(),
  ): WritableMapBuffer =
      WritableMapBuffer()
          .put(TextLayoutManager.FR_KEY_STRING, text)
          .put(TextLayoutManager.FR_KEY_REACT_TAG, tag)
          .put(TextLayoutManager.FR_KEY_TEXT_ATTRIBUTES, attrs)

  private fun paragraphAttributes(): WritableMapBuffer =
      WritableMapBuffer()
          .put(TextLayoutManager.PA_KEY_TEXT_BREAK_STRATEGY, "highQuality")
          .put(TextLayoutManager.PA_KEY_HYPHENATION_FREQUENCY, "none")

  private fun prepare(vararg fragments: WritableMapBuffer): PreparedLayout =
      prepare(arrayOf(*fragments), paragraphAttributes())

  private fun prepare(fragment: WritableMapBuffer, width: Float): PreparedLayout =
      prepare(arrayOf(fragment), paragraphAttributes(), width)

  private fun prepare(
      fragments: Array<WritableMapBuffer>,
      paragraphAttributes: WritableMapBuffer,
      width: Float = 300f,
      callback: ReactTextViewManagerCallback? = null,
      fontWeightAdjustment: Int = 0,
      // A paragraph's base attributes are its own; its only fragment usually has the same ones.
      baseAttributes: MapBuffer =
          fragments[0].getMapBuffer(TextLayoutManager.FR_KEY_TEXT_ATTRIBUTES),
  ): PreparedLayout {
    val fragmentMap = WritableMapBuffer()
    fragments.forEachIndexed { index, fragment -> fragmentMap.put(index, fragment) }
    val attributedString =
        WritableMapBuffer()
            .put(TextLayoutManager.AS_KEY_FRAGMENTS, fragmentMap)
            .put(TextLayoutManager.AS_KEY_BASE_ATTRIBUTES, baseAttributes)
    return TextLayoutManager.createPreparedLayout(
        RuntimeEnvironment.getApplication().assets,
        fontWeightAdjustment,
        readable(attributedString),
        readable(paragraphAttributes),
        width,
        YogaMeasureMode.AT_MOST,
        Float.NaN,
        YogaMeasureMode.UNDEFINED,
        callback,
    )
  }

  private fun readable(buffer: MapBuffer): ReadableMapBuffer {
    val result = mock(ReadableMapBuffer::class.java, delegatesTo<Any>(buffer))
    for (entry in buffer) {
      if (entry.type == MapBuffer.DataType.MAP) {
        doReturn(readable(entry.mapBufferValue)).`when`(result).getMapBuffer(entry.key)
      }
    }
    return result
  }
}
