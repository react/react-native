/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.virtuallist

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.os.SystemClock
import android.view.Choreographer
import android.view.MotionEvent
import android.view.VelocityTracker
import android.view.View
import android.view.ViewConfiguration
import android.widget.EdgeEffect
import android.widget.OverScroller
import androidx.core.view.NestedScrollingChild3
import androidx.core.view.NestedScrollingChildHelper
import androidx.core.view.ViewCompat
import androidx.core.widget.EdgeEffectCompat
import com.facebook.react.bridge.ReactContext
import com.facebook.react.bridge.WritableNativeMap
import com.facebook.react.fabric.FabricUIManager
import com.facebook.react.uimanager.PixelUtil.dpToPx
import com.facebook.react.uimanager.PixelUtil.pxToDp
import com.facebook.react.uimanager.StateWrapper
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.common.UIManagerType
import com.facebook.react.views.view.ReactViewGroup
import kotlin.math.abs
import kotlin.math.roundToInt

/**
 * Android scrolling container backed by the shared C++ [VirtualListLayoutEngine].
 *
 * Supports vertical and horizontal scrolling, velocity-scaled directional prefetch, blur-fling
 * sync-bind caps, sticky headers, stretch [EdgeEffect] overscroll, and [NestedScrollingChild3] for
 * seamless integration with SwipeRefreshLayout / CoordinatorLayout.
 */
internal class ReactVirtualListView(context: Context) :
    ReactViewGroup(context), NestedScrollingChild3 {
  private val engine = VirtualListLayoutEngine()
  private val scroller = OverScroller(context)
  private val nestedScrollHelper = NestedScrollingChildHelper(this)
  private val startEdgeEffect = EdgeEffect(context)
  private val endEdgeEffect = EdgeEffect(context)

  private val touchSlop = ViewConfiguration.get(context).scaledTouchSlop
  private val minFlingVelocity = ViewConfiguration.get(context).scaledMinimumFlingVelocity
  private val maxFlingVelocity = ViewConfiguration.get(context).scaledMaximumFlingVelocity
  private val blurFlingVelocityPxPerSec = BLUR_FLING_VELOCITY_DP_PER_SEC.dpToPx().toDouble()

  private val slotViews = HashMap<Int, ReactVirtualListSlotView>()

  private var itemCount: Int = 0
  private var slotCount: Int = 20
  private var horizontal: Boolean = false
  private var scrollEnabled: Boolean = true
  private var contentInsetTopPx: Double = 0.0
  private var contentInsetBottomPx: Double = 0.0
  private var endReachedThreshold: Float = 0.5f
  private var startReachedThreshold: Float = 0.5f

  // Reusable primitive buffers for zero-allocation JNI computeLayout calls.
  private var placementBuf = IntArray(slotCount * PLACEMENT_STRIDE)
  private var bindBuf = IntArray(slotCount * 3)
  private val metaBuf = DoubleArray(META_LEN)
  private var bindSlotIndices = IntArray(slotCount)
  private var bindItemIndices = IntArray(slotCount)

  var stateWrapper: StateWrapper? = null

  private var lastScrollOffsetPx: Double = 0.0
  private var lastContentSizePx: Double = 0.0
  private var lastMaxScrollOffsetPx: Double = 0.0
  private var canScrollBackwardCached: Boolean = false
  private var canScrollForwardCached: Boolean = false
  private var lastFirstVisibleIndex: Int = -1
  private var lastLastVisibleIndex: Int = -1
  private var lastStateScrollOffsetDp: Double = Double.NaN
  private var lastStateUpdateMs: Long = 0L
  private var pendingIdleRelayout: Boolean = false
  private var lastEndReachedItemCount: Int = -1
  private var startReachedArmed: Boolean = false
  private var inLayoutPass: Boolean = false

  // Touch, fling, and nested scroll state.
  private var velocityTracker: VelocityTracker? = null
  private var isDragging: Boolean = false
  private var downTouchPrimary: Float = 0f
  private var downTouchCross: Float = 0f
  private var lastTouchPrimary: Float = 0f
  private var lastTouchEventMs: Long = 0L
  private var currentVelocityPxPerSec: Double = 0.0
  private var isFlinging: Boolean = false
  private var flingDirection: Int = 0
  private var lastScrollerPos: Int = 0
  private val scrollConsumed = IntArray(2)
  private val scrollOffset = IntArray(2)

  private val flingFrameCallback =
      object : Choreographer.FrameCallback {
        override fun doFrame(frameTimeNanos: Long) {
          if (!isFlinging) {
            return
          }
          if (scroller.computeScrollOffset()) {
            val currPos = if (horizontal) scroller.currX else scroller.currY
            val delta = (currPos - lastScrollerPos).toDouble()
            lastScrollerPos = currPos

            val rawVel = scroller.currVelocity.toDouble()
            val signedVel =
                if (delta > 0.0) {
                  rawVel
                } else if (delta < 0.0) {
                  -rawVel
                } else {
                  flingDirection * rawVel
                }
            currentVelocityPxPerSec = signedVel
            engine.setScrollVelocity(signedVel)

            val applied = engine.scrollBy(delta)
            val unconsumed = delta - applied
            if (abs(unconsumed) >= 1.0 && abs(applied) < 0.5) {
              val absorbVel = abs(rawVel).roundToInt().coerceAtLeast(1)
              if (unconsumed < 0.0 && startEdgeEffect.isFinished) {
                startEdgeEffect.onAbsorb(absorbVel)
                postInvalidateOnAnimation()
              } else if (unconsumed > 0.0 && endEdgeEffect.isFinished) {
                endEdgeEffect.onAbsorb(absorbVel)
                postInvalidateOnAnimation()
              }
              stopFling(emitMomentumEnd = true)
            } else {
              layoutSlots(allowSyncBind = true)
              dispatchScrollEvent("topScroll", coalescable = true)
              awakenScrollBars()
              Choreographer.getInstance().postFrameCallback(this)
            }
          } else {
            stopFling(emitMomentumEnd = true)
          }
        }
      }

  init {
    overflow = "hidden"
    clipChildren = true
    isVerticalScrollBarEnabled = true
    isHorizontalScrollBarEnabled = false
    setWillNotDraw(false)
    nestedScrollHelper.isNestedScrollingEnabled = true
    engine.setSlotCount(slotCount)
  }

  private fun viewportSizePx(): Int = if (horizontal) width else height

  fun setItemCount(count: Int) {
    val safe = count.coerceAtLeast(0)
    if (safe != itemCount) {
      itemCount = safe
      if (safe != lastEndReachedItemCount) {
        lastEndReachedItemCount = -1
      }
      engine.setItemCount(safe)
      layoutSlots(allowSyncBind = false)
    }
  }

  fun setItemKeys(keys: Array<String>?) {
    engine.setItemKeys(keys)
    if (keys != null && keys.size != itemCount) {
      itemCount = keys.size
      if (itemCount != lastEndReachedItemCount) {
        lastEndReachedItemCount = -1
      }
    }
    layoutSlots(allowSyncBind = false)
  }

  fun setItemTypes(types: IntArray?) {
    engine.setItemTypes(types)
  }

  fun setStickyHeaderIndices(indices: IntArray?) {
    engine.setStickyHeaderIndices(indices)
    layoutSlots(allowSyncBind = false)
  }

  fun setSlotCount(count: Int) {
    val safe = count.coerceAtLeast(1)
    if (safe != slotCount) {
      slotCount = safe
      placementBuf = IntArray(safe * PLACEMENT_STRIDE)
      bindBuf = IntArray(safe * 3)
      bindSlotIndices = IntArray(safe)
      bindItemIndices = IntArray(safe)
      engine.setSlotCount(safe)
      layoutSlots(allowSyncBind = false)
    }
  }

  fun setEstimatedItemHeightDp(heightDp: Float) {
    val px = heightDp.dpToPx().toDouble()
    if (px > 0.0) {
      engine.setEstimatedItemHeight(px)
      layoutSlots(allowSyncBind = false)
    }
  }

  fun setPrefetchDistanceDp(distanceDp: Float) {
    engine.setPrefetchDistance(distanceDp.dpToPx().toDouble())
    layoutSlots(allowSyncBind = false)
  }

  fun setContentInsetTopDp(topDp: Float) {
    contentInsetTopPx = topDp.dpToPx().toDouble()
    engine.setContentInsets(contentInsetTopPx, contentInsetBottomPx)
    layoutSlots(allowSyncBind = false)
  }

  fun setContentInsetBottomDp(bottomDp: Float) {
    contentInsetBottomPx = bottomDp.dpToPx().toDouble()
    engine.setContentInsets(contentInsetTopPx, contentInsetBottomPx)
    layoutSlots(allowSyncBind = false)
  }

  fun setHorizontal(value: Boolean) {
    if (horizontal != value) {
      horizontal = value
      val vp = viewportSizePx()
      if (vp > 0) {
        engine.setViewportHeight(vp.toDouble())
      }
      layoutSlots(allowSyncBind = false)
    }
  }

  fun setScrollEnabled(enabled: Boolean) {
    scrollEnabled = enabled
    if (!enabled) {
      stopFling(emitMomentumEnd = true)
    }
  }

  fun setShowsVerticalScrollIndicator(show: Boolean) {
    isVerticalScrollBarEnabled = show
  }

  fun setShowsHorizontalScrollIndicator(show: Boolean) {
    isHorizontalScrollBarEnabled = show
  }

  fun setEndReachedThreshold(threshold: Float) {
    endReachedThreshold = threshold.coerceAtLeast(0f)
  }

  fun setStartReachedThreshold(threshold: Float) {
    startReachedThreshold = threshold.coerceAtLeast(0f)
  }

  fun scrollToIndex(index: Int, viewPosition: Double, viewOffsetDp: Double, animated: Boolean) {
    stopFling(emitMomentumEnd = false)
    engine.setScrollVelocity(0.0)
    currentVelocityPxPerSec = 0.0
    engine.scrollToIndex(index, viewPosition, viewOffsetDp.dpToPx().toDouble())
    layoutSlots(allowSyncBind = !animated)
    updateShadowScrollOffset(force = true)
    dispatchScrollEvent("topScroll", coalescable = true)
    awakenScrollBars()
  }

  fun scrollToOffset(offsetDp: Double, animated: Boolean) {
    stopFling(emitMomentumEnd = false)
    val targetPx = offsetDp.dpToPx().toDouble()
    if (animated) {
      val delta = (targetPx - lastScrollOffsetPx).roundToInt()
      if (delta != 0) {
        lastScrollerPos = 0
        flingDirection = if (delta > 0) 1 else -1
        if (horizontal) {
          scroller.startScroll(0, 0, delta, 0, 250)
        } else {
          scroller.startScroll(0, 0, 0, delta, 250)
        }
        startFling(emitMomentumBegin = true)
        return
      }
    }
    engine.setScrollVelocity(0.0)
    currentVelocityPxPerSec = 0.0
    engine.scrollToOffset(targetPx)
    layoutSlots(allowSyncBind = true)
    updateShadowScrollOffset(force = true)
    dispatchScrollEvent("topScroll", coalescable = true)
    awakenScrollBars()
  }

  override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
    super.onSizeChanged(w, h, oldw, oldh)
    val newVp = viewportSizePx()
    val oldVp = if (horizontal) oldw else oldh
    if (newVp != oldVp && newVp > 0) {
      engine.setViewportHeight(newVp.toDouble())
      layoutSlots(allowSyncBind = false)
    }
  }

  override fun addView(child: View?, index: Int, params: LayoutParams?) {
    super.addView(child, index, params)
    if (child is ReactVirtualListSlotView && child.slotIndex >= 0) {
      registerSlot(child)
    }
  }

  override fun removeView(view: View?) {
    if (view is ReactVirtualListSlotView) {
      slotViews.remove(view.slotIndex)
    }
    super.removeView(view)
  }

  override fun removeViewAt(index: Int) {
    val child = getChildAt(index)
    if (child is ReactVirtualListSlotView) {
      slotViews.remove(child.slotIndex)
    }
    super.removeViewAt(index)
  }

  override fun onDetachedFromWindow() {
    super.onDetachedFromWindow()
    stopFling(emitMomentumEnd = false)
    recycleVelocityTracker()
    startEdgeEffect.finish()
    endEdgeEffect.finish()
  }

  override fun canScrollVertically(direction: Int): Boolean {
    if (horizontal || !scrollEnabled) {
      return false
    }
    return if (direction < 0) canScrollBackwardCached else canScrollForwardCached
  }

  override fun canScrollHorizontally(direction: Int): Boolean {
    if (!horizontal || !scrollEnabled) {
      return false
    }
    return if (direction < 0) canScrollBackwardCached else canScrollForwardCached
  }

  internal fun onSlotBound(slot: ReactVirtualListSlotView) {
    if (slot.slotIndex < 0) {
      return
    }
    registerSlot(slot)
    engine.onSlotBound(slot.slotIndex, slot.boundItemIndex)
    if (!inLayoutPass) {
      scheduleCoalescedRelayout()
    }
  }

  internal fun onSlotSizeMeasured(slot: ReactVirtualListSlotView, sizePx: Int) {
    val itemIndex = slot.boundItemIndex
    if (itemIndex < 0 || sizePx < 0) {
      return
    }
    if (engine.recordMeasuredHeight(itemIndex, sizePx.toDouble()) && !inLayoutPass) {
      scheduleCoalescedRelayout()
    }
  }

  private fun scheduleCoalescedRelayout() {
    // During an active fling, Choreographer.doFrame() already calls layoutSlots()
    // on the next vsync; when idle/dragging, coalesce multiple slot updates in a
    // single Fabric mount pass into one layoutSlots() pass.
    if (isFlinging || pendingIdleRelayout) {
      return
    }
    pendingIdleRelayout = true
    post {
      pendingIdleRelayout = false
      layoutSlots(allowSyncBind = false)
    }
  }

  private fun registerSlot(slot: ReactVirtualListSlotView) {
    slotViews[slot.slotIndex] = slot
    if (slot.boundItemIndex >= 0) {
      engine.onSlotBound(slot.slotIndex, slot.boundItemIndex)
    }
  }

  override fun onInterceptTouchEvent(event: MotionEvent): Boolean {
    if (!scrollEnabled) {
      return false
    }
    val primary = if (horizontal) event.x else event.y
    val cross = if (horizontal) event.y else event.x
    when (event.actionMasked) {
      MotionEvent.ACTION_DOWN -> {
        downTouchPrimary = primary
        downTouchCross = cross
        lastTouchPrimary = primary
        lastTouchEventMs = event.eventTime
        initOrResetVelocityTracker()
        velocityTracker?.addMovement(event)
        val axes =
            if (horizontal) ViewCompat.SCROLL_AXIS_HORIZONTAL else ViewCompat.SCROLL_AXIS_VERTICAL
        startNestedScroll(axes, ViewCompat.TYPE_TOUCH)
        if (isFlinging) {
          stopFling(emitMomentumEnd = true)
          isDragging = true
          parent?.requestDisallowInterceptTouchEvent(true)
          dispatchScrollEvent("topScrollBeginDrag", coalescable = false)
          return true
        }
        isDragging = false
      }
      MotionEvent.ACTION_MOVE -> {
        val dp = abs(primary - downTouchPrimary)
        val dc = abs(cross - downTouchCross)
        if (dp > touchSlop && dp >= dc) {
          isDragging = true
          lastTouchPrimary = primary
          lastTouchEventMs = event.eventTime
          parent?.requestDisallowInterceptTouchEvent(true)
          dispatchScrollEvent("topScrollBeginDrag", coalescable = false)
          return true
        }
      }
      MotionEvent.ACTION_UP,
      MotionEvent.ACTION_CANCEL -> {
        isDragging = false
        stopNestedScroll(ViewCompat.TYPE_TOUCH)
        recycleVelocityTracker()
      }
    }
    return super.onInterceptTouchEvent(event)
  }

  @SuppressLint("ClickableViewAccessibility")
  override fun onTouchEvent(event: MotionEvent): Boolean {
    if (!scrollEnabled) {
      return false
    }
    initVelocityTrackerIfNotExists()
    val vtev = MotionEvent.obtain(event)
    val primary = if (horizontal) event.x else event.y
    val cross = if (horizontal) event.y else event.x

    when (event.actionMasked) {
      MotionEvent.ACTION_DOWN -> {
        stopFling(emitMomentumEnd = true)
        downTouchPrimary = primary
        downTouchCross = cross
        lastTouchPrimary = primary
        lastTouchEventMs = event.eventTime
        velocityTracker?.addMovement(vtev)
        val axes =
            if (horizontal) ViewCompat.SCROLL_AXIS_HORIZONTAL else ViewCompat.SCROLL_AXIS_VERTICAL
        startNestedScroll(axes, ViewCompat.TYPE_TOUCH)
        vtev.recycle()
        return true
      }
      MotionEvent.ACTION_MOVE -> {
        var delta = (lastTouchPrimary - primary).toDouble()
        lastTouchPrimary = primary

        if (!isDragging && abs(primary - downTouchPrimary) > touchSlop) {
          isDragging = true
          parent?.requestDisallowInterceptTouchEvent(true)
          dispatchScrollEvent("topScrollBeginDrag", coalescable = false)
        }

        if (isDragging && abs(delta) > 0.0) {
          val dx = if (horizontal) delta.roundToInt() else 0
          val dy = if (horizontal) 0 else delta.roundToInt()
          scrollConsumed[0] = 0
          scrollConsumed[1] = 0
          if (
              dispatchNestedPreScroll(dx, dy, scrollConsumed, scrollOffset, ViewCompat.TYPE_TOUCH)
          ) {
            val preConsumed = if (horizontal) scrollConsumed[0] else scrollConsumed[1]
            delta -= preConsumed
            vtev.offsetLocation(scrollOffset[0].toFloat(), scrollOffset[1].toFloat())
            lastTouchPrimary -= (if (horizontal) scrollOffset[0] else scrollOffset[1]).toFloat()
          }

          val dtMs = (event.eventTime - lastTouchEventMs).coerceAtLeast(1L)
          lastTouchEventMs = event.eventTime
          currentVelocityPxPerSec = delta * 1000.0 / dtMs.toDouble()
          engine.setScrollVelocity(currentVelocityPxPerSec)

          // First release any active overscroll stretch before scrolling content.
          val vp = viewportSizePx().coerceAtLeast(1).toFloat()
          val crossSize = (if (horizontal) height else width).coerceAtLeast(1).toFloat()
          val displacement = (cross / crossSize).coerceIn(0f, 1f)
          if (delta > 0.0 && EdgeEffectCompat.getDistance(startEdgeEffect) != 0f) {
            val released =
                EdgeEffectCompat.onPullDistance(
                    startEdgeEffect,
                    (-delta / vp).toFloat(),
                    displacement,
                ) * vp
            delta += released
            postInvalidateOnAnimation()
          } else if (delta < 0.0 && EdgeEffectCompat.getDistance(endEdgeEffect) != 0f) {
            val released =
                EdgeEffectCompat.onPullDistance(
                    endEdgeEffect,
                    (delta / vp).toFloat(),
                    1f - displacement,
                ) * vp
            delta -= released
            postInvalidateOnAnimation()
          }

          val applied = engine.scrollBy(delta)
          val unconsumed = delta - applied

          if (abs(applied) > 0.0) {
            layoutSlots(allowSyncBind = true)
            dispatchScrollEvent("topScroll", coalescable = true)
            awakenScrollBars()
          }

          val dxConsumed = if (horizontal) applied.roundToInt() else 0
          val dyConsumed = if (horizontal) 0 else applied.roundToInt()
          val dxUnconsumed = if (horizontal) unconsumed.roundToInt() else 0
          val dyUnconsumed = if (horizontal) 0 else unconsumed.roundToInt()
          scrollConsumed[0] = 0
          scrollConsumed[1] = 0
          dispatchNestedScroll(
              dxConsumed,
              dyConsumed,
              dxUnconsumed,
              dyUnconsumed,
              scrollOffset,
              ViewCompat.TYPE_TOUCH,
              scrollConsumed,
          )
          val nestedConsumed = if (horizontal) scrollConsumed[0] else scrollConsumed[1]
          val remainingOverscroll = unconsumed - nestedConsumed
          if (abs(remainingOverscroll) > 0.5) {
            if (remainingOverscroll < 0.0) {
              EdgeEffectCompat.onPullDistance(
                  startEdgeEffect,
                  (-remainingOverscroll / vp).toFloat(),
                  displacement,
              )
              postInvalidateOnAnimation()
            } else {
              EdgeEffectCompat.onPullDistance(
                  endEdgeEffect,
                  (remainingOverscroll / vp).toFloat(),
                  1f - displacement,
              )
              postInvalidateOnAnimation()
            }
          }
        }
        velocityTracker?.addMovement(vtev)
        vtev.recycle()
        return true
      }
      MotionEvent.ACTION_UP -> {
        velocityTracker?.addMovement(vtev)
        vtev.recycle()
        var startedFling = false
        val wasDragging = isDragging
        if (wasDragging) {
          dispatchScrollEvent("topScrollEndDrag", coalescable = false)
          val vt = velocityTracker
          if (vt != null) {
            vt.computeCurrentVelocity(1000, maxFlingVelocity.toFloat())
            val vel = (-(if (horizontal) vt.xVelocity else vt.yVelocity)).roundToInt()
            if (abs(vel) >= minFlingVelocity) {
              val vx = if (horizontal) vel.toFloat() else 0f
              val vy = if (horizontal) 0f else vel.toFloat()
              if (!dispatchNestedPreFling(vx, vy)) {
                dispatchNestedFling(vx, vy, true)
                lastScrollerPos = 0
                flingDirection = if (vel > 0) 1 else -1
                currentVelocityPxPerSec = vel.toDouble()
                engine.setScrollVelocity(currentVelocityPxPerSec)
                if (horizontal) {
                  scroller.fling(0, 0, vel, 0, Int.MIN_VALUE / 2, Int.MAX_VALUE / 2, 0, 0)
                } else {
                  scroller.fling(0, 0, 0, vel, 0, 0, Int.MIN_VALUE / 2, Int.MAX_VALUE / 2)
                }
                // Kick off directional fling-start prefetch immediately on release.
                layoutSlots(allowSyncBind = false)
                startFling(emitMomentumBegin = true)
                startedFling = true
              }
            }
          }
        }
        isDragging = false
        releaseEdgeEffects()
        stopNestedScroll(ViewCompat.TYPE_TOUCH)
        recycleVelocityTracker()
        if (!startedFling) {
          currentVelocityPxPerSec = 0.0
          engine.setScrollVelocity(0.0)
          layoutSlots(allowSyncBind = false)
        }
        return true
      }
      MotionEvent.ACTION_CANCEL -> {
        vtev.recycle()
        if (isDragging) {
          dispatchScrollEvent("topScrollEndDrag", coalescable = false)
        }
        isDragging = false
        currentVelocityPxPerSec = 0.0
        engine.setScrollVelocity(0.0)
        releaseEdgeEffects()
        stopNestedScroll(ViewCompat.TYPE_TOUCH)
        recycleVelocityTracker()
        updateShadowScrollOffset(force = true)
        return true
      }
    }
    vtev.recycle()
    return super.onTouchEvent(event)
  }

  private fun releaseEdgeEffects() {
    var needsInvalidate = false
    if (!startEdgeEffect.isFinished) {
      startEdgeEffect.onRelease()
      needsInvalidate = true
    }
    if (!endEdgeEffect.isFinished) {
      endEdgeEffect.onRelease()
      needsInvalidate = true
    }
    if (needsInvalidate) {
      postInvalidateOnAnimation()
    }
  }

  override fun draw(canvas: Canvas) {
    super.draw(canvas)
    var needsInvalidate = false
    if (!startEdgeEffect.isFinished) {
      val save = canvas.save()
      if (horizontal) {
        canvas.rotate(270f)
        canvas.translate(-height.toFloat(), 0f)
        startEdgeEffect.setSize(height, width)
      } else {
        startEdgeEffect.setSize(width, height)
      }
      if (startEdgeEffect.draw(canvas)) {
        needsInvalidate = true
      }
      canvas.restoreToCount(save)
    }
    if (!endEdgeEffect.isFinished) {
      val save = canvas.save()
      if (horizontal) {
        canvas.rotate(90f)
        canvas.translate(0f, -width.toFloat())
        endEdgeEffect.setSize(height, width)
      } else {
        canvas.rotate(180f)
        canvas.translate(-width.toFloat(), -height.toFloat())
        endEdgeEffect.setSize(width, height)
      }
      if (endEdgeEffect.draw(canvas)) {
        needsInvalidate = true
      }
      canvas.restoreToCount(save)
    }
    if (needsInvalidate) {
      postInvalidateOnAnimation()
    }
  }

  private fun startFling(emitMomentumBegin: Boolean) {
    if (!isFlinging) {
      isFlinging = true
      if (emitMomentumBegin) {
        dispatchScrollEvent("topMomentumScrollBegin", coalescable = false)
      }
      Choreographer.getInstance().postFrameCallback(flingFrameCallback)
    }
  }

  private fun stopFling(emitMomentumEnd: Boolean) {
    val wasFlinging = isFlinging
    if (isFlinging) {
      isFlinging = false
      Choreographer.getInstance().removeFrameCallback(flingFrameCallback)
    }
    if (!scroller.isFinished) {
      scroller.abortAnimation()
    }
    flingDirection = 0
    if (wasFlinging) {
      currentVelocityPxPerSec = 0.0
      engine.setScrollVelocity(0.0)
      layoutSlots(allowSyncBind = false)
      if (emitMomentumEnd) {
        dispatchScrollEvent("topMomentumScrollEnd", coalescable = false)
      }
    }
  }

  private fun applyPlacements(placementCount: Int, syncShadowState: Boolean) {
    for (i in 0 until placementCount) {
      val off = i * PLACEMENT_STRIDE
      val slotIdx = placementBuf[off]
      val posPx = placementBuf[off + 2]
      val visible = placementBuf[off + 3] != 0
      val sticky = placementBuf[off + 4] != 0
      val slotView = slotViews[slotIdx] ?: continue
      if (visible) {
        slotView.setDesiredViewportPos(posPx.toFloat(), horizontal)
        slotView.setSticky(sticky)
        if (slotView.visibility != View.VISIBLE) {
          slotView.visibility = View.VISIBLE
        }
      } else {
        slotView.setSticky(false)
        // Use INVISIBLE (never GONE) so hiding/showing slots never triggers
        // Android requestLayout() full-tree measure/layout traversals.
        if (slotView.visibility != View.INVISIBLE) {
          slotView.visibility = View.INVISIBLE
        }
      }
      if (syncShadowState) {
        val contentPosDp =
            if (!visible || posPx <= OFF_SCREEN_THRESHOLD_PX) {
              OFF_SCREEN_STATE_DP
            } else {
              (lastScrollOffsetPx + posPx).toFloat().pxToDp()
            }
        if (horizontal) {
          slotView.updateShadowStateOffsetDp(contentPosDp, 0f)
        } else {
          slotView.updateShadowStateOffsetDp(0f, contentPosDp)
        }
      }
    }
  }

  private fun updateShadowScrollOffset(force: Boolean) {
    val wrapper = stateWrapper ?: return
    val offsetDp = lastScrollOffsetPx.toFloat().pxToDp().toDouble()
    if (!lastStateScrollOffsetDp.isNaN() && abs(offsetDp - lastStateScrollOffsetDp) < 0.5) {
      return
    }
    val now = SystemClock.uptimeMillis()
    if (!force && now - lastStateUpdateMs < STATE_UPDATE_THROTTLE_MS) {
      return
    }
    lastStateScrollOffsetDp = offsetDp
    lastStateUpdateMs = now
    val stateData = WritableNativeMap()
    stateData.putDouble("contentOffsetLeft", if (horizontal) offsetDp else 0.0)
    stateData.putDouble("contentOffsetTop", if (horizontal) 0.0 else offsetDp)
    wrapper.updateState(stateData)
  }

  private fun flushPendingMountItems(): Boolean {
    val reactContext = context as? ReactContext ?: return false
    val uiManager =
        UIManagerHelper.getUIManager(reactContext, UIManagerType.FABRIC) as? FabricUIManager
            ?: return false
    return uiManager.flushPendingMountItemsSynchronously()
  }

  private fun layoutSlots(allowSyncBind: Boolean) {
    val vp = viewportSizePx()
    if (vp <= 0 || itemCount == 0 || inLayoutPass) {
      return
    }
    inLayoutPass = true
    try {
      val isActivelyScrolling = isDragging || isFlinging
      var firstVisibleIndex = -1
      var lastVisibleIndex = -1
      var flushedQueuedMounts = false
      var pass = 0
      while (pass < MAX_SYNC_BIND_PASSES) {
        pass++
        // Reconcile any recycled slots whose new item had the exact same size
        // as the previous item (so Fabric omitted UPDATE_LAYOUT / onLayout).
        for (slotView in slotViews.values) {
          val boundIdx = slotView.boundItemIndex
          if (boundIdx >= 0 && slotView.measuredItemSize == ReactVirtualListSlotView.UNMEASURED_SIZE) {
            val adopted = slotView.adoptCurrentLayoutSizeIfUnmeasured()
            if (adopted >= 0) {
              engine.recordMeasuredHeight(boundIdx, adopted.toDouble())
            }
          }
        }
        val packed = engine.computeLayout(placementBuf, bindBuf, metaBuf)
        val placementCount = (packed ushr 32).toInt()
        val bindCount = (packed and 0xFFFFFFFFL).toInt()

        lastScrollOffsetPx = metaBuf[0]
        lastContentSizePx = metaBuf[1]
        firstVisibleIndex = metaBuf[2].toInt()
        lastVisibleIndex = metaBuf[3].toInt()
        val hasUrgentBinds = metaBuf[4] > 0.5
        lastMaxScrollOffsetPx = metaBuf[5]
        canScrollBackwardCached = metaBuf[6] > 0.5
        canScrollForwardCached = metaBuf[7] > 0.5

        // Before hitting JS synchronously for a visible unbound slot, flush any
        // already-committed async prefetch MountItems sitting in MountItemDispatcher
        // — often the item is already rendered and just waiting for the next vsync!
        if (bindCount > 0 && hasUrgentBinds && allowSyncBind && !flushedQueuedMounts) {
          flushedQueuedMounts = true
          if (flushPendingMountItems()) {
            continue
          }
        }

        val syncAllowedNow = allowSyncBind && hasUrgentBinds && pass < MAX_SYNC_BIND_PASSES
        val willSyncBind = bindCount > 0 && syncAllowedNow
        // Defer ShadowTree state commits until scroll settles so active 60/90/120Hz
        // drags and flings never trigger mid-scroll Yoga relayouts or ShadowTree locks.
        applyPlacements(placementCount, syncShadowState = !isActivelyScrolling && !willSyncBind)

        if (bindCount > 0) {
          if (syncAllowedNow) {
            // Bind urgent visible slots synchronously so fast flings don't blank;
            // only cap at blur-fling speeds (> 2500 dp/s) where overflow spills to async.
            val maxSyncThisPass =
                if (abs(currentVelocityPxPerSec) > blurFlingVelocityPxPerSec) {
                  MAX_BLUR_SYNC_BINDS
                } else {
                  bindCount
                }
            var urgentCount = 0
            var asyncCount = 0
            for (i in 0 until bindCount) {
              val off = i * 3
              val isUrgent = bindBuf[off + 2] != 0
              if (isUrgent && urgentCount < maxSyncThisPass) {
                bindSlotIndices[urgentCount] = bindBuf[off]
                bindItemIndices[urgentCount] = bindBuf[off + 1]
                urgentCount++
              } else {
                asyncCount++
              }
            }
            if (urgentCount > 0) {
              dispatchBindSlotsEvent(urgentCount, synchronous = true)
              flushPendingMountItems()
            }
            if (asyncCount > 0) {
              var idx = 0
              var skippedSync = 0
              for (i in 0 until bindCount) {
                val off = i * 3
                val isUrgent = bindBuf[off + 2] != 0
                if (isUrgent && skippedSync < maxSyncThisPass) {
                  skippedSync++
                  continue
                }
                bindSlotIndices[idx] = bindBuf[off]
                bindItemIndices[idx] = bindBuf[off + 1]
                idx++
              }
              if (idx > 0) {
                dispatchBindSlotsEvent(idx, synchronous = false)
              }
            }
            if (urgentCount > 0) {
              continue
            }
          } else {
            for (i in 0 until bindCount) {
              val off = i * 3
              bindSlotIndices[i] = bindBuf[off]
              bindItemIndices[i] = bindBuf[off + 1]
            }
            dispatchBindSlotsEvent(bindCount, synchronous = false)
          }
        }
        break
      }

      if (!isActivelyScrolling) {
        updateShadowScrollOffset(force = true)
      }

      if (firstVisibleIndex != lastFirstVisibleIndex || lastVisibleIndex != lastLastVisibleIndex) {
        lastFirstVisibleIndex = firstVisibleIndex
        lastLastVisibleIndex = lastVisibleIndex
        dispatchVisibleRangeEvent(firstVisibleIndex, lastVisibleIndex)
      }

      // Trigger onEndReached / onStartReached based on viewport-multiple thresholds.
      val distanceFromEnd = (lastContentSizePx - (lastScrollOffsetPx + vp)).coerceAtLeast(0.0)
      if (
          itemCount > 0 &&
              distanceFromEnd <= vp * endReachedThreshold &&
              lastEndReachedItemCount != itemCount
      ) {
        lastEndReachedItemCount = itemCount
        dispatchEndReachedEvent(distanceFromEnd)
      }

      val distanceFromStart = lastScrollOffsetPx.coerceAtLeast(0.0)
      val startLimit = vp * startReachedThreshold
      if (distanceFromStart > startLimit) {
        startReachedArmed = true
      } else if (startReachedArmed && itemCount > 0) {
        startReachedArmed = false
        dispatchStartReachedEvent(distanceFromStart)
      }
    } finally {
      inLayoutPass = false
    }
  }

  private fun dispatchBindSlotsEvent(count: Int, synchronous: Boolean) {
    val reactContext = context as? ReactContext ?: return
    val surfaceId = UIManagerHelper.getSurfaceId(this)
    UIManagerHelper.getEventDispatcher(reactContext)
        ?.dispatchEvent(
            VirtualListBindSlotsEvent(
                surfaceId,
                id,
                bindSlotIndices.copyOf(count),
                bindItemIndices.copyOf(count),
                count,
                synchronous,
            ),
        )
  }

  private fun dispatchScrollEvent(eventName: String, coalescable: Boolean) {
    val reactContext = context as? ReactContext ?: return
    val surfaceId = UIManagerHelper.getSurfaceId(this)
    val scrollX = if (horizontal) lastScrollOffsetPx else 0.0
    val scrollY = if (horizontal) 0.0 else lastScrollOffsetPx
    val contentW = if (horizontal) lastContentSizePx else width.toDouble()
    val contentH = if (horizontal) height.toDouble() else lastContentSizePx
    UIManagerHelper.getEventDispatcher(reactContext)
        ?.dispatchEvent(
            VirtualListScrollEvent(
                surfaceId,
                id,
                eventName,
                scrollX,
                scrollY,
                contentW,
                contentH,
                width.toDouble(),
                height.toDouble(),
                coalescable,
            ),
        )
  }

  private fun dispatchEndReachedEvent(distanceFromEndPx: Double) {
    val reactContext = context as? ReactContext ?: return
    val surfaceId = UIManagerHelper.getSurfaceId(this)
    UIManagerHelper.getEventDispatcher(reactContext)
        ?.dispatchEvent(VirtualListEndReachedEvent(surfaceId, id, distanceFromEndPx))
  }

  private fun dispatchStartReachedEvent(distanceFromStartPx: Double) {
    val reactContext = context as? ReactContext ?: return
    val surfaceId = UIManagerHelper.getSurfaceId(this)
    UIManagerHelper.getEventDispatcher(reactContext)
        ?.dispatchEvent(VirtualListStartReachedEvent(surfaceId, id, distanceFromStartPx))
  }

  private fun dispatchVisibleRangeEvent(firstVisible: Int, lastVisible: Int) {
    val reactContext = context as? ReactContext ?: return
    val surfaceId = UIManagerHelper.getSurfaceId(this)
    UIManagerHelper.getEventDispatcher(reactContext)
        ?.dispatchEvent(VirtualListVisibleRangeEvent(surfaceId, id, firstVisible, lastVisible))
  }

  override fun computeVerticalScrollRange(): Int =
      if (horizontal) height else lastContentSizePx.roundToInt().coerceAtLeast(height)

  override fun computeVerticalScrollOffset(): Int =
      if (horizontal) 0 else lastScrollOffsetPx.roundToInt().coerceAtLeast(0)

  override fun computeVerticalScrollExtent(): Int = height

  override fun computeHorizontalScrollRange(): Int =
      if (horizontal) lastContentSizePx.roundToInt().coerceAtLeast(width) else width

  override fun computeHorizontalScrollOffset(): Int =
      if (horizontal) lastScrollOffsetPx.roundToInt().coerceAtLeast(0) else 0

  override fun computeHorizontalScrollExtent(): Int = width

  // NestedScrollingChild3 delegation for SwipeRefreshLayout / CoordinatorLayout.
  override fun setNestedScrollingEnabled(enabled: Boolean) {
    nestedScrollHelper.isNestedScrollingEnabled = enabled
  }

  override fun isNestedScrollingEnabled(): Boolean = nestedScrollHelper.isNestedScrollingEnabled

  override fun startNestedScroll(axes: Int): Boolean = nestedScrollHelper.startNestedScroll(axes)

  override fun startNestedScroll(axes: Int, type: Int): Boolean =
      nestedScrollHelper.startNestedScroll(axes, type)

  override fun stopNestedScroll() {
    nestedScrollHelper.stopNestedScroll()
  }

  override fun stopNestedScroll(type: Int) {
    nestedScrollHelper.stopNestedScroll(type)
  }

  override fun hasNestedScrollingParent(): Boolean = nestedScrollHelper.hasNestedScrollingParent()

  override fun hasNestedScrollingParent(type: Int): Boolean =
      nestedScrollHelper.hasNestedScrollingParent(type)

  override fun dispatchNestedScroll(
      dxConsumed: Int,
      dyConsumed: Int,
      dxUnconsumed: Int,
      dyUnconsumed: Int,
      offsetInWindow: IntArray?,
  ): Boolean =
      nestedScrollHelper.dispatchNestedScroll(
          dxConsumed,
          dyConsumed,
          dxUnconsumed,
          dyUnconsumed,
          offsetInWindow,
      )

  override fun dispatchNestedScroll(
      dxConsumed: Int,
      dyConsumed: Int,
      dxUnconsumed: Int,
      dyUnconsumed: Int,
      offsetInWindow: IntArray?,
      type: Int,
  ): Boolean =
      nestedScrollHelper.dispatchNestedScroll(
          dxConsumed,
          dyConsumed,
          dxUnconsumed,
          dyUnconsumed,
          offsetInWindow,
          type,
      )

  override fun dispatchNestedScroll(
      dxConsumed: Int,
      dyConsumed: Int,
      dxUnconsumed: Int,
      dyUnconsumed: Int,
      offsetInWindow: IntArray?,
      type: Int,
      consumed: IntArray,
  ) {
    nestedScrollHelper.dispatchNestedScroll(
        dxConsumed,
        dyConsumed,
        dxUnconsumed,
        dyUnconsumed,
        offsetInWindow,
        type,
        consumed,
    )
  }

  override fun dispatchNestedPreScroll(
      dx: Int,
      dy: Int,
      consumed: IntArray?,
      offsetInWindow: IntArray?,
  ): Boolean = nestedScrollHelper.dispatchNestedPreScroll(dx, dy, consumed, offsetInWindow)

  override fun dispatchNestedPreScroll(
      dx: Int,
      dy: Int,
      consumed: IntArray?,
      offsetInWindow: IntArray?,
      type: Int,
  ): Boolean = nestedScrollHelper.dispatchNestedPreScroll(dx, dy, consumed, offsetInWindow, type)

  override fun dispatchNestedFling(velocityX: Float, velocityY: Float, consumed: Boolean): Boolean =
      nestedScrollHelper.dispatchNestedFling(velocityX, velocityY, consumed)

  override fun dispatchNestedPreFling(velocityX: Float, velocityY: Float): Boolean =
      nestedScrollHelper.dispatchNestedPreFling(velocityX, velocityY)

  private fun initOrResetVelocityTracker() {
    val vt = velocityTracker
    if (vt == null) {
      velocityTracker = VelocityTracker.obtain()
    } else {
      vt.clear()
    }
  }

  private fun initVelocityTrackerIfNotExists() {
    if (velocityTracker == null) {
      velocityTracker = VelocityTracker.obtain()
    }
  }

  private fun recycleVelocityTracker() {
    velocityTracker?.recycle()
    velocityTracker = null
  }

  private companion object {
    const val PLACEMENT_STRIDE: Int = 5
    const val META_LEN: Int = 8
    const val MAX_SYNC_BIND_PASSES: Int = 4
    const val MAX_BLUR_SYNC_BINDS: Int = 2
    const val BLUR_FLING_VELOCITY_DP_PER_SEC: Float = 2500f
    const val OFF_SCREEN_THRESHOLD_PX: Int = -50000
    const val OFF_SCREEN_STATE_DP: Float = -10000f
    const val STATE_UPDATE_THROTTLE_MS: Long = 100L
  }
}
