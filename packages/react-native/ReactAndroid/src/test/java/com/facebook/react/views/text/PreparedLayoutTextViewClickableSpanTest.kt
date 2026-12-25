/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.text.LineBreakConfig
import android.os.SystemClock
import android.text.Layout
import android.text.Spannable
import android.text.SpannableString
import android.text.TextPaint
import android.text.style.ClickableSpan
import android.text.style.URLSpan
import android.view.MotionEvent
import android.view.View
import android.widget.FrameLayout
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.mapbuffer.WritableMapBuffer
import com.facebook.react.uimanager.RootView
import com.facebook.react.views.text.internal.span.ReactLinkSpan
import com.facebook.react.views.text.internal.span.TouchableSpan
import com.facebook.yoga.YogaMeasureMode
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

/** Tapping a [ClickableSpan] in a [PreparedLayoutTextView] clicks it, for the current text only. */
@OptIn(UnstableReactNativeAPI::class)
@RunWith(RobolectricTestRunner::class)
@SuppressLint("NewApi")
@Config(sdk = [34])
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class PreparedLayoutTextViewClickableSpanTest {

  private val view =
      PreparedLayoutTextView(RuntimeEnvironment.getApplication()).apply { layout(0, 0, 400, 100) }

  @Test
  fun `tapping a clickable span clicks it`() {
    val span = CountingClickableSpan()
    view.preparedLayout = preparedLayout(textWith(span))

    assertThat(tap()).isTrue()
    assertThat(span.clicks).isEqualTo(1)
  }

  @Test
  fun `tapping text without clickable spans does not click`() {
    val span = CountingClickableSpan()
    view.preparedLayout = preparedLayout(textWith(span))
    tap()

    view.preparedLayout = preparedLayout(SpannableString(TEXT))

    assertThat(tap()).isFalse()
    assertThat(span.clicks).isEqualTo(1)
  }

  @Test
  fun `tapping a clickable span in new text clicks it`() {
    view.preparedLayout = preparedLayout(SpannableString(TEXT))
    tap()

    val span = CountingClickableSpan()
    view.preparedLayout = preparedLayout(textWith(span))

    assertThat(tap()).isTrue()
    assertThat(span.clicks).isEqualTo(1)
  }

  @Test
  fun `a recycled view does not click spans of its previous text`() {
    val span = CountingClickableSpan()
    view.preparedLayout = preparedLayout(textWith(span))
    tap()

    view.recycleView()

    assertThat(tap()).isFalse()
    assertThat(span.clicks).isEqualTo(1)
  }

  @Test
  fun `a detected link inside the React link spans of a pressable root Text is clicked`() {
    val detected = CountingClickableSpan()
    val text =
        SpannableString(TEXT).apply {
          setSpan(ReactLinkSpan(0), 0, 3, Spannable.SPAN_INCLUSIVE_INCLUSIVE)
          setSpan(ReactLinkSpan(1), 3, TEXT.length, Spannable.SPAN_EXCLUSIVE_INCLUSIVE)
          setSpan(detected, 0, 4, Spannable.SPAN_INCLUSIVE_EXCLUSIVE)
        }
    view.preparedLayout = preparedLayout(text)

    assertThat(tap()).isTrue()
    assertThat(detected.clicks).isEqualTo(1)
  }

  @Test
  fun `a gesture that ends on another span clicks neither`() {
    val first = CountingClickableSpan()
    val second = CountingClickableSpan()
    val text =
        SpannableString(TEXT).apply {
          setSpan(first, 0, 3, Spannable.SPAN_EXCLUSIVE_EXCLUSIVE)
          setSpan(second, 9, TEXT.length, Spannable.SPAN_EXCLUSIVE_EXCLUSIVE)
        }
    view.preparedLayout = preparedLayout(text)

    touch(MotionEvent.ACTION_DOWN, xOf(1))
    touch(MotionEvent.ACTION_MOVE, xOf(11))
    assertThat(touch(MotionEvent.ACTION_UP, xOf(11))).isTrue()

    assertThat(first.clicks).isEqualTo(0)
    assertThat(second.clicks).isEqualTo(0)
  }

  @Test
  fun `a gesture that slides off a span clicks nothing and the next tap still clicks`() {
    val span = CountingClickableSpan()
    val text =
        SpannableString(TEXT).apply { setSpan(span, 0, 3, Spannable.SPAN_EXCLUSIVE_EXCLUSIVE) }
    view.preparedLayout = preparedLayout(text)

    assertThat(touch(MotionEvent.ACTION_DOWN, xOf(1))).isTrue()
    assertThat(touch(MotionEvent.ACTION_MOVE, xOf(6))).isTrue()
    assertThat(touch(MotionEvent.ACTION_UP, xOf(6))).isTrue()
    assertThat(span.clicks).isEqualTo(0)

    // A tap that starts off the span isn't the old gesture's end.
    assertThat(touch(MotionEvent.ACTION_DOWN, xOf(6))).isFalse()
    assertThat(touch(MotionEvent.ACTION_UP, xOf(1))).isTrue()
    assertThat(span.clicks).isEqualTo(0)

    assertThat(tap()).isTrue()
    assertThat(span.clicks).isEqualTo(1)
  }

  @Test
  fun `a gesture lifted outside the view clicks nothing`() {
    val span = CountingClickableSpan()
    val text =
        SpannableString(TEXT).apply { setSpan(span, 0, 3, Spannable.SPAN_EXCLUSIVE_EXCLUSIVE) }
    view.preparedLayout = preparedLayout(text)

    touch(MotionEvent.ACTION_DOWN, xOf(1))
    // Hit testing would find the span on the nearest line, above the view.
    touch(MotionEvent.ACTION_UP, xOf(1), y = -300f)

    assertThat(span.clicks).isEqualTo(0)
  }

  @Test
  fun `a cancelled gesture clicks nothing`() {
    val span = CountingClickableSpan()
    view.preparedLayout = preparedLayout(textWith(span))

    touch(MotionEvent.ACTION_DOWN, xOf(1))
    touch(MotionEvent.ACTION_CANCEL, xOf(1))
    touch(MotionEvent.ACTION_UP, xOf(1))

    assertThat(span.clicks).isEqualTo(0)
  }

  @Test
  fun `a tap on plain text next to a span is left to the responder`() {
    val span = CountingClickableSpan()
    val text =
        SpannableString(TEXT).apply { setSpan(span, 0, 3, Spannable.SPAN_EXCLUSIVE_EXCLUSIVE) }
    view.preparedLayout = preparedLayout(text)

    assertThat(touch(MotionEvent.ACTION_DOWN, xOf(6))).isFalse()
    assertThat(touch(MotionEvent.ACTION_UP, xOf(6))).isFalse()
    assertThat(span.clicks).isEqualTo(0)
  }

  @Test
  fun `a link press that ends tells the root the native gesture ended`() {
    val root = attachToRoot()
    view.preparedLayout = preparedLayout(textWith(CountingClickableSpan()))

    touch(MotionEvent.ACTION_DOWN, xOf(1))
    assertThat(root.started).isEqualTo(1)
    assertThat(root.ended).isZero()
    touch(MotionEvent.ACTION_UP, xOf(1))
    assertThat(root.ended).isEqualTo(1)
  }

  @Test
  fun `a link press cancelled by an ancestor leaves the end to that ancestor`() {
    val root = attachToRoot()
    view.preparedLayout = preparedLayout(textWith(CountingClickableSpan()))

    // e.g. a ScrollView starts scrolling: it tells the root when its own gesture ends.
    touch(MotionEvent.ACTION_DOWN, xOf(1))
    touch(MotionEvent.ACTION_CANCEL, xOf(1))
    assertThat(root.started).isEqualTo(1)
    assertThat(root.ended).isZero()
  }

  @Test
  fun `recycling a view mid-press ends its native gesture`() {
    val root = attachToRoot()
    view.preparedLayout = preparedLayout(textWith(CountingClickableSpan()))

    touch(MotionEvent.ACTION_DOWN, xOf(1))
    view.recycleView()
    assertThat(root.ended).isEqualTo(1)

    // Nothing is left to end, or to click, afterwards.
    view.preparedLayout = preparedLayout(textWith(CountingClickableSpan()))
    touch(MotionEvent.ACTION_UP, xOf(1))
    assertThat(root.ended).isEqualTo(1)
  }

  @Test
  fun `a link press that ends off the link tells the root the native gesture ended`() {
    val root = attachToRoot()
    val text =
        SpannableString(TEXT).apply {
          setSpan(CountingClickableSpan(), 0, 3, Spannable.SPAN_EXCLUSIVE_EXCLUSIVE)
        }
    view.preparedLayout = preparedLayout(text)

    touch(MotionEvent.ACTION_DOWN, xOf(1))
    touch(MotionEvent.ACTION_UP, xOf(6))

    assertThat(root.started).isEqualTo(1)
    assertThat(root.ended).isEqualTo(1)
  }

  @Test
  fun `a press on a React link or plain text is not a native gesture`() {
    val root = attachToRoot()
    val text =
        SpannableString(TEXT).apply {
          setSpan(ReactLinkSpan(0), 0, 3, Spannable.SPAN_INCLUSIVE_INCLUSIVE)
        }
    view.preparedLayout = preparedLayout(text)

    touch(MotionEvent.ACTION_DOWN, xOf(1))
    touch(MotionEvent.ACTION_UP, xOf(1))
    touch(MotionEvent.ACTION_DOWN, xOf(6))
    touch(MotionEvent.ACTION_UP, xOf(6))

    assertThat(root.started).isZero()
    assertThat(root.ended).isZero()
  }

  @Test
  fun `a touchable span press that ends tells the root the native gesture ended`() {
    val root = attachToRoot()
    val text =
        SpannableString(TEXT).apply {
          setSpan(ConsumingTouchableSpan(), 0, TEXT.length, Spannable.SPAN_INCLUSIVE_INCLUSIVE)
        }
    view.preparedLayout = preparedLayout(text)

    touch(MotionEvent.ACTION_DOWN, xOf(1))
    touch(MotionEvent.ACTION_UP, xOf(1))

    assertThat(root.started).isEqualTo(1)
    assertThat(root.ended).isEqualTo(1)
  }

  @Test
  fun `a link pressed during a new layout of the same text is clicked`() {
    val clicks = intArrayOf(0)
    view.preparedLayout = preparedLayout(textWithUrl(CountingUrlSpan(URL, clicks)))

    touch(MotionEvent.ACTION_DOWN, xOf(1))
    // e.g. a Pressable restyles the Text when pressed, which makes new spans.
    view.preparedLayout = preparedLayout(textWithUrl(CountingUrlSpan(URL, clicks)))
    touch(MotionEvent.ACTION_UP, xOf(1))

    assertThat(clicks[0]).isEqualTo(1)
  }

  @Test
  fun `a link pressed during a new layout with another link there is not clicked`() {
    val clicks = intArrayOf(0)
    view.preparedLayout = preparedLayout(textWithUrl(CountingUrlSpan(URL, clicks)))

    touch(MotionEvent.ACTION_DOWN, xOf(1))
    view.preparedLayout =
        preparedLayout(textWithUrl(CountingUrlSpan("https://example.com", clicks)))
    touch(MotionEvent.ACTION_UP, xOf(1))

    assertThat(clicks[0]).isZero()
  }

  @Test
  fun `a link press does not carry over to the next gesture`() {
    val clicks = intArrayOf(0)
    view.preparedLayout = preparedLayout(textWithUrl(CountingUrlSpan(URL, clicks)))

    touch(MotionEvent.ACTION_DOWN, xOf(1))
    touch(MotionEvent.ACTION_CANCEL, xOf(1))
    view.preparedLayout = preparedLayout(textWithUrl(CountingUrlSpan(URL, clicks)))
    touch(MotionEvent.ACTION_UP, xOf(1))

    assertThat(clicks[0]).isZero()
  }

  private fun attachToRoot(): FakeRootView =
      FakeRootView(RuntimeEnvironment.getApplication()).also { it.addView(view) }

  private fun textWithUrl(span: URLSpan): SpannableString =
      SpannableString(TEXT).apply { setSpan(span, 0, 3, Spannable.SPAN_EXCLUSIVE_EXCLUSIVE) }

  /** Sends one touch event at [x] on the first line; returns whether it was handled. */
  private fun touch(action: Int, x: Float, y: Float = 5f): Boolean {
    val time = SystemClock.uptimeMillis()
    val event = MotionEvent.obtain(time, time, action, x, y, 0)
    val handled = view.onTouchEvent(event)
    event.recycle()
    return handled
  }

  /** The horizontal position in the middle of the character at [offset]. */
  private fun xOf(offset: Int): Float {
    val layout = checkNotNull(view.preparedLayout).layout
    return (layout.getPrimaryHorizontal(offset) + layout.getPrimaryHorizontal(offset + 1)) / 2
  }

  /** Sends a down and an up at the start of the text; returns whether the up was handled. */
  private fun tap(): Boolean {
    val time = SystemClock.uptimeMillis()
    val down = MotionEvent.obtain(time, time, MotionEvent.ACTION_DOWN, 5f, 5f, 0)
    val up = MotionEvent.obtain(time, time, MotionEvent.ACTION_UP, 5f, 5f, 0)
    view.onTouchEvent(down)
    val handled = view.onTouchEvent(up)
    down.recycle()
    up.recycle()
    return handled
  }

  private fun textWith(span: ClickableSpan): SpannableString =
      SpannableString(TEXT).apply {
        setSpan(span, 0, TEXT.length, Spannable.SPAN_INCLUSIVE_INCLUSIVE)
      }

  private fun preparedLayout(text: SpannableString): PreparedLayout =
      PreparedLayout(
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
              /* justificationMode = */ 0,
              /* ellipsizeMode = */ null,
              /* maxNumberOfLines = */ 0,
              TextPaint(TextPaint.ANTI_ALIAS_FLAG).apply { textSize = 26f },
          ),
          /* maximumNumberOfLines = */ 0,
          /* verticalOffset = */ 0f,
          /* reactTags = */ IntArray(0),
          /* textBreakStrategy = */ Layout.BREAK_STRATEGY_HIGH_QUALITY,
          /* justificationMode = */ 0,
          baseTextAttributes = TextAttributeProps.fromMapBuffer(WritableMapBuffer()),
          /* sourceText = */ text,
      )

  private class CountingClickableSpan : ClickableSpan() {
    var clicks = 0

    override fun onClick(widget: View) {
      clicks++
    }
  }

  private class CountingUrlSpan(url: String, private val clicks: IntArray) : URLSpan(url) {
    override fun onClick(widget: View) {
      clicks[0]++
    }
  }

  private class ConsumingTouchableSpan : TouchableSpan {
    override fun onTouchEvent(action: Int, layoutX: Float, layoutY: Float): Boolean = true
  }

  private class FakeRootView(context: Context) : FrameLayout(context), RootView {
    var started = 0
    var ended = 0

    override fun onChildStartedNativeGesture(childView: View?, ev: MotionEvent) {
      started++
    }

    override fun onChildEndedNativeGesture(childView: View, ev: MotionEvent) {
      ended++
    }

    override fun handleException(t: Throwable): Unit = throw t
  }

  private companion object {
    const val TEXT = "Tap this text"
    const val URL = "https://reactnative.dev"
  }
}
