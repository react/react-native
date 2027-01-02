/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.app.Activity
import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.text.Layout
import android.text.SpannableString
import android.text.Spanned
import android.text.TextPaint
import android.text.TextUtils
import android.text.style.ReplacementSpan
import android.util.TypedValue
import android.view.Gravity
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import androidx.core.graphics.createBitmap
import androidx.core.graphics.get
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ReactStylesDiffMap
import com.facebook.react.views.text.internal.span.CanvasEffectSpan
import com.facebook.react.views.text.internal.span.ReactAbsoluteSizeSpan
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
class ReactTextViewTest {

  @Before
  fun setUp() {
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(RuntimeEnvironment.getApplication())
  }

  @After
  fun tearDown() {
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
  }

  @Test
  fun tailEllipsisUsesBaseTextAttributeMetrics() {
    val attributes =
        textAttributes(
            "fontFamily",
            "serif",
            "fontSize",
            32.0,
            "letterSpacing",
            1.5,
            "fontVariant",
            JavaOnlyArray.of("small-caps"),
        )
    val expectedPaint = paintWithAttributes(attributes)
    val view = TestReactTextView(RuntimeEnvironment.getApplication())
    view.setNumberOfLines(1)
    view.setEllipsizeLocation(TextUtils.TruncateAt.END)
    view.setText(
        textUpdate(SpannableString("Search files in a very long directory name"), attributes)
    )
    view.updateView()
    view.measure(
        View.MeasureSpec.makeMeasureSpec(40, View.MeasureSpec.EXACTLY),
        View.MeasureSpec.makeMeasureSpec(60, View.MeasureSpec.EXACTLY),
    )
    view.layout(0, 0, 40, 60)

    val paint = checkNotNull(view.layout).paint
    assertThat(view.ellipsize).isEqualTo(TextUtils.TruncateAt.END)
    assertThat(paint.typeface).isEqualTo(expectedPaint.typeface)
    assertThat(paint.textSize).isEqualTo(expectedPaint.textSize)
    assertThat(paint.letterSpacing).isEqualTo(expectedPaint.letterSpacing)
    assertThat(paint.fontFeatureSettings).isEqualTo("'smcp'")
    assertThat(paint.measureText("…")).isEqualTo(expectedPaint.measureText("…"))
  }

  @Test
  fun baseTextAttributesDoNotLeakAcrossUpdatesOrRecycling() {
    val text = SpannableString("Text")
    val view = TestReactTextView(RuntimeEnvironment.getApplication())
    val defaultTextSize = view.textSize
    val custom =
        textAttributes(
            "fontFamily",
            "serif",
            "fontSize",
            32.0,
            "letterSpacing",
            1.5,
            "fontVariant",
            JavaOnlyArray.of("small-caps"),
        )

    view.setText(textUpdate(text, custom))
    assertThat(view.paint.typeface).isNotNull
    assertThat(view.textSize).isNotEqualTo(defaultTextSize)

    view.setText(textUpdate(text, textAttributes()))
    assertDefaultPaint(view, defaultTextSize)

    view.setText(textUpdate(text, custom))
    view.recycleView()
    assertDefaultPaint(view, defaultTextSize)
  }

  @Test
  fun baseTextAttributesPreserveViewFontSizeAndLetterSpacingWhenUnset() {
    val view = TestReactTextView(RuntimeEnvironment.getApplication())
    view.setFontSize(32f)
    view.letterSpacing = 1.5f
    val expectedTextSize = view.textSize
    val expectedLetterSpacing = view.letterSpacing

    view.setText(textUpdate(SpannableString("Text"), textAttributes("fontFamily", "serif")))

    assertThat(view.paint.typeface).isNotNull
    assertThat(view.textSize).isEqualTo(expectedTextSize)
    assertThat(view.letterSpacing).isEqualTo(expectedLetterSpacing)
  }

  @Test
  fun effectSpansPaintAfterFramePreservingUpdateWithoutRemeasure() {
    val width = 200
    val height = 100
    val view = TestReactTextView(RuntimeEnvironment.getApplication())
    view.layoutParams =
        ViewGroup.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT,
            ViewGroup.LayoutParams.WRAP_CONTENT,
        )
    view.setTextColor(Color.BLACK)
    view.setTextSize(TypedValue.COMPLEX_UNIT_PX, 24f)
    val plain = SpannableString("Hello")
    view.setSpanned(plain)
    view.text = plain
    view.measure(
        View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY),
        View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.EXACTLY),
    )
    view.layout(0, 0, width, height)
    assertThat(view.layout).isNotNull()

    val span = RecordingCanvasEffectSpan()
    val decorated = SpannableString("Hello")
    decorated.setSpan(span, 0, decorated.length, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
    view.setSpanned(decorated)
    view.text = decorated
    view.drawTextForTest(Canvas(createBitmap(width, height)))

    assertThat(view.layout).isNotNull()
    assertThat(span.drawCalls + span.preDrawCalls).isGreaterThan(0)
  }

  @Test
  fun drawsGlyphInkOutsideLineHeightWhenOverflowIsVisible() {
    val bitmap = drawReactTextViewWithOverflow(null)

    assertThat(hasVisiblePixelBelowViewBounds(bitmap)).isTrue()
  }

  @Test
  fun bottomGravityDoesNotShiftLayoutUpWhenTextIsTallerThanView() {
    val lineHeight = 48
    val viewHeight = 24
    val bitmap = drawReactTextViewWithOverflow(null, lineHeight, viewHeight, Gravity.BOTTOM)

    assertThat(firstVisiblePixelY(bitmap)).isGreaterThanOrEqualTo(lineHeight)
  }

  @Test
  fun adjustsFontSizeToFitRecalculatesWhenContainerHeightShrinks() {
    val width = 200
    val tallHeight = 200
    val shortHeight = 20
    val largeFontSize = 40

    val text = SpannableString("Hello")
    text.setSpan(
        ReactAbsoluteSizeSpan(largeFontSize),
        0,
        text.length,
        Spanned.SPAN_EXCLUSIVE_EXCLUSIVE,
    )

    val view = TestReactTextView(RuntimeEnvironment.getApplication())
    view.layoutParams =
        ViewGroup.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT,
            ViewGroup.LayoutParams.WRAP_CONTENT,
        )
    view.setTextColor(Color.BLACK)
    view.setMinimumFontScale(0.1f)
    view.setNumberOfLines(0)
    view.setAdjustFontSizeToFit(true)
    view.setSpanned(text)
    view.text = text

    layoutAndDraw(view, width, tallHeight)
    val fontSizeWhenTall = largestAbsoluteSizeSpan(text)

    // Shrinking the container must retrigger the font recalculation, otherwise the
    // stale large font is drawn into the smaller container and gets clipped.
    layoutAndDraw(view, width, shortHeight)
    val fontSizeWhenShort = largestAbsoluteSizeSpan(text)

    assertThat(fontSizeWhenShort).isLessThan(fontSizeWhenTall)
  }

  @Test
  fun adjustsFontSizeToFitGrowsBackWhenContainerHeightGrows() {
    val width = 200
    val tallHeight = 200
    val shortHeight = 20
    val largeFontSize = 40

    val text = SpannableString("Hello")
    text.setSpan(
        ReactAbsoluteSizeSpan(largeFontSize),
        0,
        text.length,
        Spanned.SPAN_EXCLUSIVE_EXCLUSIVE,
    )

    val view = TestReactTextView(RuntimeEnvironment.getApplication())
    view.layoutParams =
        ViewGroup.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT,
            ViewGroup.LayoutParams.WRAP_CONTENT,
        )
    view.setTextColor(Color.BLACK)
    view.setMinimumFontScale(0.1f)
    view.setNumberOfLines(0)
    view.setAdjustFontSizeToFit(true)
    view.setSpanned(text)
    view.text = text

    layoutAndDraw(view, width, shortHeight)
    val fontSizeWhenShort = largestAbsoluteSizeSpan(text)

    // Growing the container without a new text update must fit the text again starting from its
    // original font size, not from the size it was already shrunk to.
    layoutAndDraw(view, width, tallHeight)
    val fontSizeWhenTall = largestAbsoluteSizeSpan(text)

    assertThat(fontSizeWhenShort).isLessThan(largeFontSize)
    assertThat(fontSizeWhenTall).isEqualTo(largeFontSize)
  }

  @Test
  @Config(sdk = [35])
  fun breaksLinesOnAdvancesLikeMeasurementOnApi35() {
    // TextLayoutManager measures with an advance-based StaticLayout; on API 35+ a TextView in an
    // app targeting 35+ defaults to bounds-based breaking, which can wrap one more line at draw
    // than at measure and clip it. The view must opt out so both agree.
    val view = ReactTextView(RuntimeEnvironment.getApplication())

    assertThat(view.useBoundsForWidth).isFalse()
  }

  @Test
  @Config(sdk = [35])
  fun recyclingRestoresAdvanceBasedLineBreaking() {
    val view = ReactTextView(RuntimeEnvironment.getApplication())
    view.useBoundsForWidth = true

    view.recycleView()

    assertThat(view.useBoundsForWidth).isFalse()
  }

  @Test
  fun attachRestoresSelectableFocusWithoutRebuildingLayout() {
    val view = selectableTextView()
    // The `accessible` prop is applied after `selectable` and clears the focusability selection
    // needs.
    view.isFocusable = false
    val layout = view.layout

    view.onAttachedToWindow()

    assertThat(view.isFocusableInTouchMode).isTrue()
    assertThat(view.layout).isSameAs(layout)
  }

  @Test
  fun selectionWorksWhenTextWasLaidOutBeforeTheViewHadAWindow() {
    val container = windowContainer()
    val view = selectableTextView()

    container.addView(view)

    assertSelectAllWorks(view)
  }

  @Test
  fun selectionWorksAfterTheViewIsReattachedToAWindow() {
    val container = windowContainer()
    val view = selectableTextView()
    container.addView(view)
    // A row scrolled out of a clipped list is detached, and can be updated while it is.
    container.removeView(view)
    view.setText(textUpdate(SpannableString("Updated selectable text"), textAttributes()))
    view.measure(
        View.MeasureSpec.makeMeasureSpec(200, View.MeasureSpec.EXACTLY),
        View.MeasureSpec.makeMeasureSpec(60, View.MeasureSpec.EXACTLY),
    )
    view.layout(0, 0, 200, 60)

    container.addView(view)

    assertSelectAllWorks(view)
  }

  private fun selectableTextView(): ReactTextView {
    val view = ReactTextView(RuntimeEnvironment.getApplication())
    view.setText(textUpdate(SpannableString("Selectable text"), textAttributes()))
    view.setTextIsSelectable(true)
    view.measure(
        View.MeasureSpec.makeMeasureSpec(200, View.MeasureSpec.EXACTLY),
        View.MeasureSpec.makeMeasureSpec(60, View.MeasureSpec.EXACTLY),
    )
    view.layout(0, 0, 200, 60)
    return view
  }

  private fun windowContainer(): FrameLayout {
    val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    val container = FrameLayout(activity)
    activity.setContentView(container)
    return container
  }

  private fun assertSelectAllWorks(view: ReactTextView) {
    // Ctrl+A, like accessibility selection and the selection handles, only works when the Editor
    // has selection turned on.
    val ctrlA = KeyEvent(0, 0, KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_A, 0, KeyEvent.META_CTRL_ON)

    assertThat(view.onKeyShortcut(KeyEvent.KEYCODE_A, ctrlA)).isTrue()
    assertThat(view.selectionStart).isEqualTo(0)
    assertThat(view.selectionEnd).isEqualTo(view.text.length)
  }

  private fun layoutAndDraw(view: TestReactTextView, width: Int, height: Int) {
    view.measure(
        View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY),
        View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.EXACTLY),
    )
    view.layout(0, 0, width, height)
    view.drawTextForTest(Canvas(createBitmap(width, height)))
  }

  private fun largestAbsoluteSizeSpan(text: Spanned): Int =
      text.getSpans(0, text.length, ReactAbsoluteSizeSpan::class.java).maxOfOrNull { it.size } ?: 0

  private fun textAttributes(vararg keysAndValues: Any): TextAttributeProps =
      TextAttributeProps.fromReadableMap(ReactStylesDiffMap(JavaOnlyMap.of(*keysAndValues)))

  private fun paintWithAttributes(attributes: TextAttributeProps): TextPaint =
      TextPaint(TextPaint.ANTI_ALIAS_FLAG).apply {
        TextLayoutManager.updateTextPaint(
            this,
            attributes,
            RuntimeEnvironment.getApplication().assets,
            0,
        )
      }

  private fun textUpdate(text: Spanned, attributes: TextAttributeProps): ReactTextUpdate =
      ReactTextUpdate(text, -1, Gravity.START, 0, 0, attributes)

  private fun assertDefaultPaint(view: ReactTextView, defaultTextSize: Float) {
    assertThat(view.paint.typeface).isNull()
    assertThat(view.textSize).isEqualTo(defaultTextSize)
    assertThat(view.letterSpacing).isEqualTo(0f)
    assertThat(view.paint.fontFeatureSettings).isNull()
  }

  private fun drawReactTextViewWithOverflow(overflow: String?): Bitmap {
    return drawReactTextViewWithOverflow(overflow, lineHeight = 24, viewHeight = 24, gravity = null)
  }

  private fun drawReactTextViewWithOverflow(
      overflow: String?,
      lineHeight: Int,
      viewHeight: Int,
      gravity: Int?,
  ): Bitmap {
    val width = 200
    val bitmapHeight = 80
    val text = SpannableString("x")
    text.setSpan(
        OverflowingInkSpan(lineHeight),
        0,
        text.length,
        Spanned.SPAN_EXCLUSIVE_EXCLUSIVE,
    )

    val view = TestReactTextView(RuntimeEnvironment.getApplication())
    view.setTextColor(Color.BLACK)
    view.setTextSize(TypedValue.COMPLEX_UNIT_PX, 24f)
    view.includeFontPadding = true
    view.setSpanned(text)
    view.text = text
    view.setOverflow(overflow)
    if (gravity != null) {
      view.setGravityVertical(gravity)
    }
    view.measure(
        View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY),
        View.MeasureSpec.makeMeasureSpec(viewHeight, View.MeasureSpec.EXACTLY),
    )
    view.layout(0, 0, width, viewHeight)

    return createBitmap(width, bitmapHeight).also { view.drawTextForTest(Canvas(it)) }
  }

  private fun hasVisiblePixelBelowViewBounds(bitmap: Bitmap): Boolean {
    for (y in 24 until bitmap.height) {
      for (x in 0 until bitmap.width) {
        if (Color.alpha(bitmap[x, y]) != 0) {
          return true
        }
      }
    }

    return false
  }

  private fun firstVisiblePixelY(bitmap: Bitmap): Int {
    for (y in 0 until bitmap.height) {
      for (x in 0 until bitmap.width) {
        if (Color.alpha(bitmap[x, y]) != 0) {
          return y
        }
      }
    }

    return bitmap.height
  }

  private class TestReactTextView(context: Context) : ReactTextView(context) {
    fun drawTextForTest(canvas: Canvas) {
      super.draw(canvas)
    }
  }

  private class RecordingCanvasEffectSpan : CanvasEffectSpan() {
    var preDrawCalls = 0
    var drawCalls = 0

    override fun onPreDraw(start: Int, end: Int, canvas: Canvas, layout: Layout) {
      preDrawCalls++
    }

    override fun onDraw(start: Int, end: Int, canvas: Canvas, layout: Layout) {
      drawCalls++
    }
  }

  private class OverflowingInkSpan(private val lineHeight: Int) : ReplacementSpan() {
    override fun getSize(
        paint: Paint,
        text: CharSequence,
        start: Int,
        end: Int,
        fm: Paint.FontMetricsInt?,
    ): Int {
      fm?.ascent = -lineHeight
      fm?.descent = 0
      fm?.top = -lineHeight
      fm?.bottom = 0
      return lineHeight
    }

    override fun draw(
        canvas: Canvas,
        text: CharSequence,
        start: Int,
        end: Int,
        x: Float,
        top: Int,
        y: Int,
        bottom: Int,
        paint: Paint,
    ) {
      canvas.drawRect(
          x,
          y + (lineHeight / 4f),
          x + lineHeight,
          y + (lineHeight / 2f),
          paint,
      )
    }
  }
}
