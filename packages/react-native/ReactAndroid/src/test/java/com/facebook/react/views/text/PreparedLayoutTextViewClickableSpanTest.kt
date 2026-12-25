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
import android.view.MotionEvent
import android.view.View
import android.widget.FrameLayout
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.mapbuffer.WritableMapBuffer
import com.facebook.react.uimanager.RootView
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

  private val view = PreparedLayoutTextView(RuntimeEnvironment.getApplication())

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
  fun `a touchable span press that ends tells the root the native gesture ended`() {
    val root = attachToRoot()
    view.preparedLayout = preparedLayout(textWith(ConsumingTouchableSpan()))

    touch(MotionEvent.ACTION_DOWN)
    assertThat(root.started).isEqualTo(1)
    assertThat(root.ended).isZero()
    touch(MotionEvent.ACTION_UP)
    assertThat(root.ended).isEqualTo(1)
  }

  @Test
  fun `a touchable span press cancelled by an ancestor leaves the end to that ancestor`() {
    val root = attachToRoot()
    view.preparedLayout = preparedLayout(textWith(ConsumingTouchableSpan()))

    // e.g. a ScrollView starts scrolling: it tells the root when its own gesture ends.
    touch(MotionEvent.ACTION_DOWN)
    touch(MotionEvent.ACTION_CANCEL)
    assertThat(root.started).isEqualTo(1)
    assertThat(root.ended).isZero()

    // The next press is a new native gesture, ended as usual.
    touch(MotionEvent.ACTION_DOWN)
    touch(MotionEvent.ACTION_UP)
    assertThat(root.started).isEqualTo(2)
    assertThat(root.ended).isEqualTo(1)
  }

  @Test
  fun `a touchable span that stops handling mid-gesture still ends the native gesture`() {
    val root = attachToRoot()
    // e.g. a spoiler revealed on down no longer handles the up.
    val span = ConsumingTouchableSpan()
    view.preparedLayout = preparedLayout(textWith(span))

    touch(MotionEvent.ACTION_DOWN)
    span.consumes = false
    touch(MotionEvent.ACTION_UP)

    assertThat(root.started).isEqualTo(1)
    assertThat(root.ended).isEqualTo(1)
  }

  @Test
  fun `a clickable span press is not a native gesture`() {
    val root = attachToRoot()
    view.preparedLayout = preparedLayout(textWith(CountingClickableSpan()))

    tap()

    assertThat(root.started).isZero()
    assertThat(root.ended).isZero()
  }

  private fun attachToRoot(): FakeRootView =
      FakeRootView(RuntimeEnvironment.getApplication()).also { it.addView(view) }

  /** Sends one touch event at the start of the text. */
  private fun touch(action: Int) {
    val time = SystemClock.uptimeMillis()
    val event = MotionEvent.obtain(time, time, action, 5f, 5f, 0)
    view.onTouchEvent(event)
    event.recycle()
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

  private fun textWith(span: Any): SpannableString =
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

  private class ConsumingTouchableSpan : TouchableSpan {
    var consumes = true

    override fun onTouchEvent(action: Int, layoutX: Float, layoutY: Float): Boolean = consumes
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
  }
}
