/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
import android.graphics.Rect
import android.os.Build
import android.os.Bundle
import android.os.SystemClock
import android.text.Layout
import android.text.Spanned
import android.text.TextUtils
import android.text.style.ClickableSpan
import android.text.style.URLSpan
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.ViewParent
import android.view.accessibility.AccessibilityNodeInfo
import androidx.annotation.ColorInt
import androidx.annotation.DoNotInline
import androidx.annotation.RequiresApi
import androidx.core.view.ViewCompat
import com.facebook.proguard.annotations.DoNotStrip
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.uimanager.BackgroundStyleApplicator
import com.facebook.react.uimanager.ReactCompoundView
import com.facebook.react.uimanager.RootView
import com.facebook.react.uimanager.style.Overflow
import com.facebook.react.views.text.internal.span.AnimatedEffectSpan
import com.facebook.react.views.text.internal.span.CanvasEffectSpan
import com.facebook.react.views.text.internal.span.ReactFragmentIndexSpan
import com.facebook.react.views.text.internal.span.ReactLinkSpan
import com.facebook.react.views.text.internal.span.TouchableSpan
import kotlin.collections.ArrayList
import kotlin.math.roundToInt

/**
 * A custom version of Android's TextView, providing React Native with lower-level hooks for text
 * drawing, such as fine-grained control over clipping. PreparedLayoutTextView directly draws an
 * existing layout, previously generated for measurement by Fabric, to ensure consistency of
 * measurements, and avoid duplicate work.
 */
@DoNotStrip
internal class PreparedLayoutTextView(context: Context) : ViewGroup(context), ReactCompoundView {

  // Whether the text has a ClickableSpan. Only touch handling needs it, so it is found on first use
  // rather than on every text update; null until then.
  private var hasClickableSpansCache: Boolean? = null
  // The native link that the current gesture started on. A link is clicked only when the gesture
  // also ends on it. It outlives a new layout, which a press can cause by restyling the Text.
  private var pressedLink: PressedLink? = null
  // The root told that this view handles the current gesture natively, so it can be told when the
  // gesture ends.
  private var nativeGestureRoot: RootView? = null
  private var selection: TextSelection? = null
  private var lastFrameTimeNanos: Long = 0L

  var preparedLayout: PreparedLayout? = null
    set(value) {
      if (field != value) {
        val effectiveValue = value?.maybeProxyStatefulSpans()
        val lastSelection = selection
        if (lastSelection != null) {
          if (
              effectiveValue != null &&
                  field?.layout?.text.toString() == effectiveValue.layout.text.toString()
          ) {
            effectiveValue.layout.getSelectionPath(
                lastSelection.start,
                lastSelection.end,
                lastSelection.path,
            )
          } else {
            clearSelection()
          }
        }

        hasClickableSpansCache = null
        if (!TextUtils.equals(field?.sourceText, effectiveValue?.sourceText)) {
          (ViewCompat.getAccessibilityDelegate(this) as? ReactTextViewAccessibilityDelegate)
              ?.resetTextTraversal()
        }

        field = effectiveValue
        invalidate()
      }
    }

  var overflow: Overflow = Overflow.VISIBLE
    set(value) {
      if (field != value) {
        field = value
        invalidate()
      }
    }

  @ColorInt var selectionColor: Int? = null

  val text: CharSequence?
    // Avoid mangling the getter name, to allow black box E2E tests to read text content via
    // reflection. Returns the full logical text, not `layout.text`, which can be an ellipsized
    // `Ellipsizer` exposing only the on-screen (truncated) string to accessibility and the view
    // hierarchy; internal rendering/hit-testing continues to use `layout.text` directly.
    @DoNotStrip get() = preparedLayout?.sourceText

  override fun addExtraDataToAccessibilityNodeInfo(
      info: AccessibilityNodeInfo,
      extraDataKey: String,
      arguments: Bundle?,
  ) {
    when {
      Build.VERSION.SDK_INT < Build.VERSION_CODES.O -> return
      Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE &&
          extraDataKey == AccessibilityNodeInfo.EXTRA_DATA_TEXT_CHARACTER_LOCATION_KEY &&
          ReactNativeFeatureFlags.enablePreparedTextAccessibilityCharacterLocations() ->
          PreparedTextAccessibilityGeometry.addCharacterLocations(
              this,
              preparedLayout,
              info,
              arguments,
          )
      else -> super.addExtraDataToAccessibilityNodeInfo(info, extraDataKey, arguments)
    }
  }

  init {
    // ViewGroup by default says only its children will draw
    setWillNotDraw(false)
  }

  fun recycleView() {
    BackgroundStyleApplicator.reset(this)
    overflow = Overflow.VISIBLE
    selection = null
    selectionColor = null
    lastFrameTimeNanos = 0L
    preparedLayout = null
    hasClickableSpansCache = null
    pressedLink = null
    endNativeGesture()
  }

  override fun onVisibilityChanged(changedView: View, visibility: Int) {
    super.onVisibilityChanged(changedView, visibility)
    if (visibility != VISIBLE) {
      lastFrameTimeNanos = 0L
    }
  }

  @OptIn(UnstableReactNativeAPI::class)
  override fun onDraw(canvas: Canvas) {
    BackgroundStyleApplicator.updatePaddingBoxClip(this, canvas, overflow != Overflow.VISIBLE)

    super.onDraw(canvas)
    canvas.translate(
        paddingLeft.toFloat(),
        paddingTop.toFloat() + (preparedLayout?.verticalOffset ?: 0f),
    )

    val layout = preparedLayout?.layout
    if (layout != null) {
      if (selection != null) {
        selectionPaint.color =
            selectionColor ?: DefaultStyleValuesUtil.getDefaultTextColorHighlight(context)
      }

      val spanned = layout.text as? Spanned
      val canvasEffectSpans =
          spanned?.getSpans(0, spanned.length, CanvasEffectSpan::class.java) ?: emptyArray()

      if (spanned != null) {
        for (span in canvasEffectSpans) {
          span.onPreDraw(
              spanned.getSpanStart(span),
              spanned.getSpanEnd(span),
              canvas,
              layout,
          )
        }
      }

      if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
        Api34Utils.draw(layout, canvas, selection?.path, selectionPaint)
      } else {
        layout.draw(canvas, selection?.path, selectionPaint, 0)
      }

      if (spanned != null) {
        for (span in canvasEffectSpans) {
          span.onDraw(
              spanned.getSpanStart(span),
              spanned.getSpanEnd(span),
              canvas,
              layout,
          )
        }
      }

      if (spanned != null) {
        val animatedEffectSpans =
            spanned.getSpans(0, spanned.length, AnimatedEffectSpan::class.java)

        if (animatedEffectSpans.isNotEmpty()) {
          val now = System.nanoTime()
          val deltaNanos = if (lastFrameTimeNanos == 0L) 0L else now - lastFrameTimeNanos
          lastFrameTimeNanos = now

          var needsNextFrame = false
          for (span in animatedEffectSpans) {
            if (
                span.onDraw(
                    spanned.getSpanStart(span),
                    spanned.getSpanEnd(span),
                    canvas,
                    layout,
                    deltaNanos,
                )
            ) {
              needsNextFrame = true
            }
          }

          if (needsNextFrame) {
            postInvalidateOnAnimation()
          } else {
            lastFrameTimeNanos = 0L
          }
        }
      }
    }
  }

  override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) {
    // No-op
  }

  fun setSelection(start: Int, end: Int) {
    val layout = checkNotNull(preparedLayout).layout
    if (start < 0 || end > layout.text.length || start >= end) {
      throw IllegalArgumentException(
          "setSelection start and end are not in valid range. start: $start, end: $end, text length: ${layout.text.length}",
      )
    }

    val textSelection = selection
    if (textSelection == null) {
      val selectionPath = Path()
      layout.getSelectionPath(start, end, selectionPath)
      selection = TextSelection(start, end, selectionPath)
    } else {
      textSelection.start = start
      textSelection.end = end
      layout.getSelectionPath(start, end, textSelection.path)
    }

    invalidate()
  }

  fun clearSelection() {
    selection = null
    invalidate()
  }

  override fun onTouchEvent(event: MotionEvent): Boolean {
    val handled = handleTouchEvent(event)
    val action = event.actionMasked
    if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
      pressedLink = null
      // The root ignores touches while a child handles a gesture natively, until it's told that the
      // gesture ended. On ACTION_CANCEL an ancestor such as a ScrollView has usually taken the
      // gesture over, and it tells the root when it ends; ending it here would make the root see
      // the rest of that gesture as touches without a start.
      if (action == MotionEvent.ACTION_UP) {
        nativeGestureRoot?.onChildEndedNativeGesture(this, event)
      }
      nativeGestureRoot = null
    }
    return handled
  }

  /** Ends a native gesture still in progress, e.g. when the view is recycled mid-gesture. */
  private fun endNativeGesture() {
    val root = nativeGestureRoot ?: return
    nativeGestureRoot = null
    val now = SystemClock.uptimeMillis()
    val cancel = MotionEvent.obtain(now, now, MotionEvent.ACTION_CANCEL, 0f, 0f, 0)
    root.onChildEndedNativeGesture(this, cancel)
    cancel.recycle()
  }

  private fun startNativeGesture(event: MotionEvent) {
    val root = findRootView() ?: return
    root.onChildStartedNativeGesture(this, event)
    nativeGestureRoot = root
  }

  @OptIn(UnstableReactNativeAPI::class)
  private fun handleTouchEvent(event: MotionEvent): Boolean {
    if (!isEnabled) {
      return super.onTouchEvent(event)
    }

    val action = event.actionMasked
    if (action == MotionEvent.ACTION_CANCEL) {
      // Forward ACTION_CANCEL to all TouchableSpans so they can reset pressed/animation state
      val spanned = preparedLayout?.layout?.text as? Spanned
      for (span in spanned?.getSpans(0, spanned.length, TouchableSpan::class.java).orEmpty()) {
        span.onTouchEvent(action, 0f, 0f)
      }
      clearSelection()
      return false
    }

    val x = event.x.toInt()
    val y = event.y.toInt()

    // Handle TouchableSpan (e.g., spoiler text) — independent of ClickableSpan.
    // Only consume the event if the span actually handled it (e.g., spoiler not yet
    // dismissed). If it returns false, fall through to ClickableSpan handling so that
    // links under dismissed spoiler text remain tappable.
    val touchableSpan = getSpanInCoords(x, y, TouchableSpan::class.java)
    if (touchableSpan != null) {
      val layoutX = event.x - paddingLeft
      val layoutY = event.y - paddingTop - (preparedLayout?.verticalOffset ?: 0f)
      if (touchableSpan.onTouchEvent(action, layoutX, layoutY)) {
        if (action == MotionEvent.ACTION_DOWN) {
          // Returning true from onTouchEvent stops Android's onClickListener path on parents,
          // but RN's gesture responder runs at the JS layer and would still let an ancestor
          // <Pressable> fire onPress on this gesture. Tell the React root we're taking over so
          // it cancels in-flight JS responder tracking — same hook ScrollView uses on intercept.
          startNativeGesture(event)
        }
        invalidate()
        return true
      }
    }

    // Existing ClickableSpan handling
    if (!hasClickableSpans()) {
      return super.onTouchEvent(event)
    }

    val clickableSpan = getSpanInCoords(x, y, ClickableSpan::class.java)

    if (action == MotionEvent.ACTION_DOWN) {
      pressedLink = null
      if (clickableSpan != null && clickableSpan !is ReactLinkSpan) {
        pressedLink = PressedLink.of(clickableSpan, preparedLayout?.layout?.text as? Spanned)
        // A native link (e.g. one found by `dataDetectorType`) handles this tap, so the JS
        // responder must not also see a press on this Text or an ancestor.
        startNativeGesture(event)
      }
    }
    val pressed = pressedLink

    if (action == MotionEvent.ACTION_UP) {
      clearSelection()

      // This will already get triggered by reactTagForTouch() based hit testing if it is React
      // managed clickable text. We still want to click any native ClickableSpan (e.g. for URIs),
      // but only when the finger is lifted on the same link it went down on. Hit testing clamps
      // to the nearest line, so a finger lifted outside the view must be ruled out first.
      if (
          event.x >= 0f &&
              event.x < width &&
              event.y >= 0f &&
              event.y < height &&
              clickableSpan != null &&
              clickableSpan !is ReactLinkSpan &&
              pressed != null &&
              pressed.matches(clickableSpan, preparedLayout?.layout?.text as? Spanned)
      ) {
        clickableSpan.onClick(this)
      }
    }

    if (clickableSpan == null) {
      clearSelection()
      // Keep the rest of a gesture that started on a native link, so it is not seen as a new one.
      return pressed != null || super.onTouchEvent(event)
    }

    return true
  }

  private fun hasClickableSpans(): Boolean =
      hasClickableSpansCache
          ?: hasClickableSpan(preparedLayout?.layout?.text).also { hasClickableSpansCache = it }

  private fun findRootView(): RootView? {
    var p: ViewParent? = parent
    while (p != null) {
      if (p is RootView) return p
      p = p.parent
    }
    return null
  }

  private fun <T> getSpanInCoords(x: Int, y: Int, clazz: Class<T>): T? {
    val offset = getTextOffsetAt(x, y)
    if (offset < 0) {
      return null
    }

    val spanned = preparedLayout?.layout?.text as? Spanned ?: return null

    val spans = spanned.getSpans(offset, offset, clazz)
    if (spans.isEmpty()) {
      return null
    }

    // When we have multiple spans marked with SPAN_EXCLUSIVE_INCLUSIVE next to each other, both
    // spans are returned by getSpans. Links found by `dataDetectorType` can also overlap the React
    // link span of a pressable root Text, in which case the detected link wins (nested Text with a
    // role of its own has no detected links).
    var match: T? = null
    for (span in spans) {
      val spanFlags = spanned.getSpanFlags(span)
      val inclusiveStart =
          if (
              (spanFlags and Spanned.SPAN_INCLUSIVE_INCLUSIVE) != 0 ||
                  (spanFlags and Spanned.SPAN_INCLUSIVE_EXCLUSIVE) != 0
          ) {
            spanned.getSpanStart(span)
          } else {
            spanned.getSpanStart(span) + 1
          }
      val inclusiveEnd =
          if (
              (spanFlags and Spanned.SPAN_INCLUSIVE_INCLUSIVE) != 0 ||
                  (spanFlags and Spanned.SPAN_EXCLUSIVE_INCLUSIVE) != 0
          ) {
            spanned.getSpanEnd(span)
          } else {
            spanned.getSpanEnd(span) - 1
          }

      if (offset >= inclusiveStart && offset <= inclusiveEnd) {
        if (span !is ReactLinkSpan) {
          return span
        }
        match = match ?: span
      }
    }

    return match
  }

  private fun getTextOffsetAt(x: Int, y: Int): Int {
    val layoutX = x - paddingLeft
    val layoutY = y - (paddingTop + (preparedLayout?.verticalOffset?.roundToInt() ?: 0))

    val layout = preparedLayout?.layout ?: return -1
    val line = layout.getLineForVertical(layoutY)

    val left: Float
    val right: Float

    if (layout.alignment == Layout.Alignment.ALIGN_CENTER) {
      /**
       * [Layout#getLineLeft] and [Layout#getLineRight] properly account for paragraph margins on
       * centered text.
       */
      left = layout.getLineLeft(line)
      right = layout.getLineRight(line)
    } else {
      /**
       * [Layout#getLineLeft] and [Layout#getLineRight] do NOT properly account for paragraph
       * margins on non-centered text, so we need an alternative.
       *
       * To determine the actual bounds of the line, we need the line's direction, leading margin,
       * and extent, but only the first is available directly. The margin is given by either
       * [Layout#getParagraphLeft] or [Layout#getParagraphRight] depending on line direction, and
       * [Layout#getLineMax] gives the extent *plus* the leading margin, so we can figure out the
       * rest from there.
       */
      val rtl = layout.getParagraphDirection(line) == Layout.DIR_RIGHT_TO_LEFT
      left =
          if (rtl) (layout.width - layout.getLineMax(line))
          else layout.getParagraphLeft(line).toFloat()
      right = if (rtl) layout.getParagraphRight(line).toFloat() else layout.getLineMax(line)
    }

    if (layoutX < left || layoutX > right) {
      return -1
    }

    return try {
      layout.getOffsetForHorizontal(line, layoutX.toFloat())
    } catch (e: ArrayIndexOutOfBoundsException) {
      // This happens for bidi text on Android 7-8.
      // See
      // https://android.googlesource.com/platform/frameworks/base/+/821e9bd5cc2be4b3210cb0226e40ba0f42b51aed
      -1
    }
  }

  override fun shouldDelayChildPressedState(): Boolean = false

  override fun dispatchHoverEvent(event: MotionEvent): Boolean = super.dispatchHoverEvent(event)

  override fun onFocusChanged(
      gainFocus: Boolean,
      direction: Int,
      previouslyFocusedRect: Rect?,
  ) {
    if (!gainFocus && selection != null) {
      clearSelection()
    }
    super.onFocusChanged(gainFocus, direction, previouslyFocusedRect)
    val accessibilityDelegateCompat = ViewCompat.getAccessibilityDelegate(this)
    if (
        accessibilityDelegateCompat != null &&
            accessibilityDelegateCompat is ReactTextViewAccessibilityDelegate
    ) {
      accessibilityDelegateCompat.onFocusChanged(gainFocus, direction, previouslyFocusedRect)
    }
  }

  override fun dispatchKeyEvent(event: KeyEvent): Boolean {
    val accessibilityDelegateCompat = ViewCompat.getAccessibilityDelegate(this)
    val delegateHandled =
        accessibilityDelegateCompat is ReactTextViewAccessibilityDelegate &&
            accessibilityDelegateCompat.dispatchKeyEvent(event)

    return delegateHandled || super.dispatchKeyEvent(event)
  }

  // This potentially a lie, to avoid clipping outside of layout bounds when we are translucent, at
  // the cost of incorrect alpha blending.
  // TODO T225199534: Add support for "needsOffscreenAlphaCompositing" to Text
  override fun hasOverlappingRendering(): Boolean = false

  override fun reactTagForTouch(touchX: Float, touchY: Float): Int =
      getSpanInCoords(touchX.roundToInt(), touchY.roundToInt(), ReactFragmentIndexSpan::class.java)
          ?.fragmentIndex
          ?.let { preparedLayout?.reactTags[it] } ?: id

  @RequiresApi(api = Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
  private object Api34Utils {
    private var highlightPaths: List<Path>? = null
    private var highlightPaints: List<Paint>? = null

    @DoNotInline
    fun draw(layout: Layout, canvas: Canvas, selectionPath: Path?, selectionPaint: Paint?) {
      if (selectionPath != null) {
        // Layout#drawHighlights noops when highlightPaths and highlightPaints are nulls
        // Passing empty lists to fix that
        if (highlightPaths == null) {
          highlightPaths = ArrayList()
        }
        if (highlightPaints == null) {
          highlightPaints = ArrayList()
        }
      }
      layout.draw(canvas, highlightPaths, highlightPaints, selectionPath, selectionPaint, 0)
    }
  }

  private class TextSelection(
      var start: Int,
      var end: Int,
      var path: Path,
  )

  private companion object {
    private val selectionPaint = Paint()

    private fun hasClickableSpan(text: CharSequence?): Boolean =
        text is Spanned &&
            text.isNotEmpty() &&
            text.getSpans(0, text.length, ClickableSpan::class.java).isNotEmpty()

    /**
     * If the layout contains [StatefulSpan]s, returns a new [PreparedLayout] whose spannable has
     * independent clones of those spans. Otherwise returns the receiver unchanged.
     */
    private fun PreparedLayout.maybeProxyStatefulSpans(): PreparedLayout {
      val proxyLayout = MutableSpannableLayout.createIfNeeded(layout) ?: return this
      return PreparedLayout(
          proxyLayout,
          maximumNumberOfLines,
          verticalOffset,
          reactTags,
          textBreakStrategy,
          justificationMode,
          baseTextAttributes,
          sourceText,
      )
    }
  }
}

/**
 * A native link by what it opens and where it is in the text rather than by identity, since a new
 * layout of the same text makes new spans.
 */
private class PressedLink(
    private val span: ClickableSpan,
    private val start: Int,
    private val end: Int,
) {
  fun matches(other: ClickableSpan, text: Spanned?): Boolean {
    if (other === span) {
      return true
    }
    if (text == null || other.javaClass != span.javaClass) {
      return false
    }
    if (span is URLSpan && span.url != (other as URLSpan).url) {
      return false
    }
    return text.getSpanStart(other) == start && text.getSpanEnd(other) == end
  }

  companion object {
    fun of(span: ClickableSpan, text: Spanned?): PressedLink =
        PressedLink(span, text?.getSpanStart(span) ?: -1, text?.getSpanEnd(span) ?: -1)
  }
}
