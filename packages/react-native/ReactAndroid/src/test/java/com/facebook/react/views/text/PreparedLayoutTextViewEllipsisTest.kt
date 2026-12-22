/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.app.Activity
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.RectF
import android.graphics.text.LineBreakConfig
import android.os.Bundle
import android.text.Layout
import android.text.Spannable
import android.text.SpannableString
import android.text.TextPaint
import android.text.TextUtils
import android.text.style.ForegroundColorSpan
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeProvider
import androidx.annotation.RequiresApi
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.mapbuffer.WritableMapBuffer
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.views.text.internal.span.ReactLinkSpan
import com.facebook.react.views.text.internal.span.StatefulSpan
import com.facebook.yoga.YogaMeasureMode
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.android.controller.ActivityController
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

/** [PreparedLayoutTextView] drawing and accessibility when its text is ellipsized. */
@OptIn(UnstableReactNativeAPI::class)
@RequiresApi(34)
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34])
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class PreparedLayoutTextViewEllipsisTest {
  private lateinit var activityController: ActivityController<Activity>
  private lateinit var view: PreparedLayoutTextView
  private val key = AccessibilityNodeInfo.EXTRA_DATA_TEXT_CHARACTER_LOCATION_KEY
  private val longText = (1..40).joinToString(" ") { "word$it" }

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    setTrimmingEnabled(true)
    activityController = Robolectric.buildActivity(Activity::class.java).setup()
    val activity = activityController.get()
    view = PreparedLayoutTextView(activity).apply { id = 10 }
    activity.setContentView(view)
    view.layout(0, 0, 400, 100)
  }

  @After
  fun tearDown() {
    activityController.pause().stop().destroy()
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun `a link ending at the trim boundary keeps its own virtual view`() {
    val text = SpannableString(longText)
    val end = trimmedLength(text)
    text.setSpan(ReactLinkSpan(0), 0, end, Spannable.SPAN_EXCLUSIVE_EXCLUSIVE)
    val prepared = prepare(text)
    assertThat(prepared.layout).isInstanceOf(EllipsisTrimmedLayout::class.java)
    assertThat(prepared.layout.text.length).isEqualTo(end)

    PreparedLayoutTextViewManager().updateExtraData(view, prepared)

    // The link covers the whole drawn text, but not the whole text, so it is not the host link.
    val provider = checkNotNull(view.accessibilityNodeProvider)
    val host =
        checkNotNull(provider.createAccessibilityNodeInfo(AccessibilityNodeProvider.HOST_VIEW_ID))
    assertThat(host.childCount).isEqualTo(1)
  }

  @Test
  fun `character locations are the same as without trimming`() {
    val text = SpannableString(longText)
    val trimmed = prepare(text)
    val untrimmed = prepare(text, trim = false)
    assertThat(trimmed.layout).isInstanceOf(EllipsisTrimmedLayout::class.java)
    assertThat(untrimmed.layout).isNotInstanceOf(EllipsisTrimmedLayout::class.java)
    val drawn = trimmed.layout.text.length

    for ((start, length) in
        listOf(0 to 5, drawn - 4 to 8, drawn to 6, drawn + 20 to 6, text.length - 2 to 6)) {
      val trimmedRects = checkNotNull(requestBounds(trimmed, start, length))
      val untrimmedRects = checkNotNull(requestBounds(untrimmed, start, length))
      assertThat(trimmedRects).describedAs("start %d", start).isEqualTo(untrimmedRects)
    }
    // Characters in the hidden text keep null slots.
    val hidden = checkNotNull(requestBounds(trimmed, drawn + 20, 6))
    assertThat(hidden).hasSize(6)
    assertThat(hidden.all { it == null }).isTrue()
    // Visible characters still have bounds.
    assertThat(checkNotNull(requestBounds(trimmed, 0, 5)).all { it != null && !it.isEmpty })
        .isTrue()
  }

  @Test
  fun `arabic-indic digits draw the same with and without the feature flag`() {
    val text = SpannableString("١٢٣٤٥٦٧٨٩٠ ".repeat(30))

    setTrimmingEnabled(false)
    view.preparedLayout = prepare(text)
    val expected = drawView()
    setTrimmingEnabled(true)
    view.preparedLayout = prepare(text)
    val actual = drawView()

    assertThat(actual.sameAs(expected)).isTrue()
    // Make sure that text was drawn at all.
    assertThat(
            (0 until actual.height).any { y ->
              (0 until actual.width).any { x -> actual.getPixel(x, y) != Color.WHITE }
            }
        )
        .isTrue()
  }

  @Test
  fun `character locations cover the whole text with stateful spans`() {
    val text = SpannableString(longText)
    text.setSpan(ColorStatefulSpan(), 0, 5, Spannable.SPAN_EXCLUSIVE_EXCLUSIVE)
    val trimmed = prepare(text)
    assertThat(trimmed.layout).isInstanceOf(EllipsisTrimmedLayout::class.java)
    val drawn = trimmed.layout.text.length

    // The view wraps the trimmed layout to clone the stateful spans.
    val hidden = checkNotNull(requestBounds(trimmed, drawn + 20, 6))
    assertThat(checkNotNull(view.preparedLayout).layout)
        .isInstanceOf(MutableSpannableLayout::class.java)
    assertThat(hidden).hasSize(6)
    assertThat(hidden.all { it == null }).isTrue()
    assertThat(checkNotNull(requestBounds(trimmed, 0, 5)).all { it != null && !it.isEmpty })
        .isTrue()
  }

  private fun setTrimmingEnabled(enabled: Boolean) {
    ReactNativeFeatureFlags.dangerouslyReset()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enableEllipsizedTextTrimmingAndroid(): Boolean = enabled

          override fun enablePreparedTextAccessibilityCharacterLocations(): Boolean = true
        }
    )
  }

  private fun drawView(): Bitmap {
    val bitmap = Bitmap.createBitmap(view.width, view.height, Bitmap.Config.ARGB_8888)
    val canvas = Canvas(bitmap)
    canvas.drawColor(Color.WHITE)
    view.draw(canvas)
    return bitmap
  }

  /** The length of [text] drawn by a one-line layout trimmed after its ellipsis. */
  private fun trimmedLength(text: Spannable): Int {
    val layout = createLayout(text)
    return layout.getLineStart(0) + layout.getEllipsisStart(0) + 1
  }

  private fun prepare(text: Spannable, trim: Boolean = true): PreparedLayout {
    val layout = createLayout(text)
    return PreparedLayout(
        if (trim) {
          TextLayoutManager.layoutForDrawing(
              layout,
              text,
              Layout.HYPHENATION_FREQUENCY_NONE,
              Layout.JUSTIFICATION_MODE_NONE,
          )
        } else {
          layout
        },
        maximumNumberOfLines = 1,
        verticalOffset = 0f,
        reactTags = intArrayOf(42),
        textBreakStrategy = Layout.BREAK_STRATEGY_HIGH_QUALITY,
        justificationMode = Layout.JUSTIFICATION_MODE_NONE,
        baseTextAttributes = TextAttributeProps.fromMapBuffer(WritableMapBuffer()),
        sourceText = text,
    )
  }

  private fun createLayout(text: Spannable): Layout =
      TextLayoutManager.createLayout(
          text,
          /* boring = */ null,
          /* width = */ 400f,
          YogaMeasureMode.EXACTLY,
          /* includeFontPadding = */ false,
          /* textBreakStrategy = */ Layout.BREAK_STRATEGY_HIGH_QUALITY,
          /* hyphenationFrequency = */ Layout.HYPHENATION_FREQUENCY_NONE,
          /* lineBreakStyle = */ LineBreakConfig.LINE_BREAK_STYLE_NONE,
          /* lineBreakWordStyle = */ LineBreakConfig.LINE_BREAK_WORD_STYLE_NONE,
          Layout.Alignment.ALIGN_NORMAL,
          Layout.JUSTIFICATION_MODE_NONE,
          TextUtils.TruncateAt.END,
          /* maxLines = */ 1,
          TextPaint(TextPaint.ANTI_ALIAS_FLAG).apply { textSize = 26f },
      )

  private class ColorStatefulSpan : ForegroundColorSpan(Color.BLUE), StatefulSpan {
    override fun clone(): StatefulSpan = ColorStatefulSpan()
  }

  private fun requestBounds(prepared: PreparedLayout, start: Int, length: Int): Array<RectF?>? {
    view.preparedLayout = prepared
    val info = view.createAccessibilityNodeInfo()
    view.addExtraDataToAccessibilityNodeInfo(
        info,
        key,
        Bundle().apply {
          putInt(AccessibilityNodeInfo.EXTRA_DATA_TEXT_CHARACTER_LOCATION_ARG_START_INDEX, start)
          putInt(AccessibilityNodeInfo.EXTRA_DATA_TEXT_CHARACTER_LOCATION_ARG_LENGTH, length)
        },
    )
    return info.extras.getParcelableArray(key, RectF::class.java)
  }
}
