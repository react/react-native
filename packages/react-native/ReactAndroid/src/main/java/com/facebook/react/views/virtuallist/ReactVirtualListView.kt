/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.virtuallist

import android.annotation.SuppressLint
import android.content.Context
import android.view.Choreographer
import android.view.MotionEvent
import android.view.VelocityTracker
import android.view.View
import android.view.ViewConfiguration
import android.widget.OverScroller
import com.facebook.react.bridge.ReactContext
import com.facebook.react.uimanager.PixelUtil.dpToPx
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.views.view.ReactViewGroup
import kotlin.math.abs
import kotlin.math.roundToInt

/**
 * Thin Android scrolling container backed by the shared C++ [VirtualListLayoutEngine].
 *
 * Owns only touch/fling input, scrollbar chrome, and applying slot translations; all anchor-based
 * layout, clamping, and slot recycling math is delegated to C++.
 */
internal class ReactVirtualListView(context: Context) : ReactViewGroup(context) {
  private val engine = VirtualListLayoutEngine()
  private val scroller = OverScroller(context)
  private val touchSlop = ViewConfiguration.get(context).scaledTouchSlop
  private val minFlingVelocity = ViewConfiguration.get(context).scaledMinimumFlingVelocity
  private val maxFlingVelocity = ViewConfiguration.get(context).scaledMaximumFlingVelocity

  private val slotViews = HashMap<Int, ReactVirtualListSlotView>()

  private var itemCount: Int = 0
  private var slotCount: Int = 20
  private var contentInsetTopPx: Double = 0.0
  private var contentInsetBottomPx: Double = 0.0

  // Reusable primitive buffers for zero-allocation JNI computeLayout calls.
  private var placementBuf = IntArray(slotCount * 4)
  private var bindBuf = IntArray(slotCount * 3)
  private val metaBuf = DoubleArray(5)
  private var bindSlotIndices = IntArray(slotCount)
  private var bindItemIndices = IntArray(slotCount)

  private var lastScrollOffsetPx: Double = 0.0
  private var lastContentHeightPx: Double = 0.0
  private var lastEndReachedItemCount: Int = -1
  private var inLayoutPass: Boolean = false

  // Touch & fling state.
  private var velocityTracker: VelocityTracker? = null
  private var isDragging: Boolean = false
  private var lastTouchY: Float = 0f
  private var downTouchY: Float = 0f
  private var isFlinging: Boolean = false
  private var lastScrollerY: Int = 0

  private val flingFrameCallback =
      object : Choreographer.FrameCallback {
        override fun doFrame(frameTimeNanos: Long) {
          if (!isFlinging) {
            return
          }
          if (scroller.computeScrollOffset()) {
            val currY = scroller.currY
            val dy = (currY - lastScrollerY).toDouble()
            lastScrollerY = currY
            val applied = engine.scrollBy(dy)
            if (abs(applied) < 0.5 && abs(dy) >= 1.0) {
              stopFling()
            } else {
              layoutSlots(allowSyncBind = true)
              dispatchScrollEvent()
              awakenScrollBars()
              Choreographer.getInstance().postFrameCallback(this)
            }
          } else {
            stopFling()
          }
        }
      }

  init {
    overflow = "hidden"
    clipChildren = true
    isVerticalScrollBarEnabled = true
    engine.setSlotCount(slotCount)
  }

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

  fun setSlotCount(count: Int) {
    val safe = count.coerceAtLeast(1)
    if (safe != slotCount) {
      slotCount = safe
      placementBuf = IntArray(safe * 4)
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

  fun setShowsVerticalScrollIndicator(show: Boolean) {
    isVerticalScrollBarEnabled = show
  }

  fun scrollToIndex(index: Int, animated: Boolean) {
    stopFling()
    engine.scrollToIndex(index)
    layoutSlots(allowSyncBind = !animated)
    dispatchScrollEvent()
    awakenScrollBars()
  }

  fun scrollToOffset(offsetDp: Double, animated: Boolean) {
    stopFling()
    val targetPx = offsetDp.dpToPx().toDouble()
    if (animated) {
      val delta = (targetPx - lastScrollOffsetPx).roundToInt()
      if (delta != 0) {
        lastScrollerY = 0
        scroller.startScroll(0, 0, 0, delta, 250)
        startFling()
        return
      }
    }
    engine.scrollToOffset(targetPx)
    layoutSlots(allowSyncBind = true)
    dispatchScrollEvent()
    awakenScrollBars()
  }

  override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
    super.onSizeChanged(w, h, oldw, oldh)
    if (h != oldh && h > 0) {
      engine.setViewportHeight(h.toDouble())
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
    stopFling()
    recycleVelocityTracker()
  }

  internal fun onSlotBound(slot: ReactVirtualListSlotView) {
    if (slot.slotIndex < 0) {
      return
    }
    registerSlot(slot)
    engine.onSlotBound(slot.slotIndex, slot.boundItemIndex)
    if (!inLayoutPass) {
      layoutSlots(allowSyncBind = false)
    }
  }

  internal fun onSlotHeightMeasured(slot: ReactVirtualListSlotView, heightPx: Int) {
    val itemIndex = slot.boundItemIndex
    if (itemIndex < 0 || heightPx < 0) {
      return
    }
    if (engine.recordMeasuredHeight(itemIndex, heightPx.toDouble()) && !inLayoutPass) {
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
    when (event.actionMasked) {
      MotionEvent.ACTION_DOWN -> {
        downTouchY = event.y
        lastTouchY = event.y
        initOrResetVelocityTracker()
        velocityTracker?.addMovement(event)
        if (isFlinging) {
          stopFling()
          isDragging = true
          parent?.requestDisallowInterceptTouchEvent(true)
          return true
        }
        isDragging = false
      }
      MotionEvent.ACTION_MOVE -> {
        val dy = abs(event.y - downTouchY)
        if (dy > touchSlop) {
          isDragging = true
          lastTouchY = event.y
          parent?.requestDisallowInterceptTouchEvent(true)
          return true
        }
      }
      MotionEvent.ACTION_UP,
      MotionEvent.ACTION_CANCEL -> {
        isDragging = false
        recycleVelocityTracker()
      }
    }
    return super.onInterceptTouchEvent(event)
  }

  @SuppressLint("ClickableViewAccessibility")
  override fun onTouchEvent(event: MotionEvent): Boolean {
    initVelocityTrackerIfNotExists()
    velocityTracker?.addMovement(event)

    when (event.actionMasked) {
      MotionEvent.ACTION_DOWN -> {
        stopFling()
        downTouchY = event.y
        lastTouchY = event.y
        return true
      }
      MotionEvent.ACTION_MOVE -> {
        val y = event.y
        val deltaY = (lastTouchY - y).toDouble()
        lastTouchY = y
        if (!isDragging && abs(y - downTouchY) > touchSlop) {
          isDragging = true
          parent?.requestDisallowInterceptTouchEvent(true)
        }
        if (isDragging && abs(deltaY) > 0.0) {
          val applied = engine.scrollBy(deltaY)
          if (abs(applied) > 0.0) {
            layoutSlots(allowSyncBind = true)
            dispatchScrollEvent()
            awakenScrollBars()
          }
        }
        return true
      }
      MotionEvent.ACTION_UP -> {
        if (isDragging) {
          val vt = velocityTracker
          if (vt != null) {
            vt.computeCurrentVelocity(1000, maxFlingVelocity.toFloat())
            val vy = (-vt.yVelocity).roundToInt()
            if (abs(vy) >= minFlingVelocity) {
              lastScrollerY = 0
              scroller.fling(0, 0, 0, vy, 0, 0, Int.MIN_VALUE / 2, Int.MAX_VALUE / 2)
              startFling()
            }
          }
        }
        isDragging = false
        recycleVelocityTracker()
        return true
      }
      MotionEvent.ACTION_CANCEL -> {
        isDragging = false
        recycleVelocityTracker()
        return true
      }
    }
    return super.onTouchEvent(event)
  }

  private fun startFling() {
    if (!isFlinging) {
      isFlinging = true
      Choreographer.getInstance().postFrameCallback(flingFrameCallback)
    }
  }

  private fun stopFling() {
    if (isFlinging) {
      isFlinging = false
      Choreographer.getInstance().removeFrameCallback(flingFrameCallback)
    }
    if (!scroller.isFinished) {
      scroller.abortAnimation()
    }
  }

  private fun layoutSlots(allowSyncBind: Boolean) {
    if (height <= 0 || itemCount == 0 || inLayoutPass) {
      return
    }
    inLayoutPass = true
    try {
      val packed = engine.computeLayout(placementBuf, bindBuf, metaBuf)
      val placementCount = (packed ushr 32).toInt()
      val bindCount = (packed and 0xFFFFFFFFL).toInt()

      lastScrollOffsetPx = metaBuf[0]
      lastContentHeightPx = metaBuf[1]
      val lastVisibleIndex = metaBuf[3].toInt()
      val hasUrgentBinds = metaBuf[4] > 0.5

      for (i in 0 until placementCount) {
        val off = i * 4
        val slotIdx = placementBuf[off]
        val yPx = placementBuf[off + 2]
        val visible = placementBuf[off + 3] != 0
        val slotView = slotViews[slotIdx] ?: continue
        slotView.translationY = yPx.toFloat()
        val desiredVis = if (visible) View.VISIBLE else View.INVISIBLE
        if (slotView.visibility != desiredVis) {
          slotView.visibility = desiredVis
        }
      }

      if (bindCount > 0) {
        val sync = hasUrgentBinds && allowSyncBind
        for (i in 0 until bindCount) {
          val off = i * 3
          bindSlotIndices[i] = bindBuf[off]
          bindItemIndices[i] = bindBuf[off + 1]
        }
        dispatchBindSlotsEvent(bindCount, sync)
        if (sync) {
          // Re-position any slots that just synchronously committed.
          val postPacked = engine.computeLayout(placementBuf, bindBuf, metaBuf)
          val postCount = (postPacked ushr 32).toInt()
          for (i in 0 until postCount) {
            val off = i * 4
            val slotIdx = placementBuf[off]
            val yPx = placementBuf[off + 2]
            val visible = placementBuf[off + 3] != 0
            val slotView = slotViews[slotIdx] ?: continue
            slotView.translationY = yPx.toFloat()
            val desiredVis = if (visible) View.VISIBLE else View.INVISIBLE
            if (slotView.visibility != desiredVis) {
              slotView.visibility = desiredVis
            }
          }
        }
      }

      // Trigger onEndReached when approaching the end of the list.
      if (
          lastVisibleIndex >= 0 &&
              itemCount > 0 &&
              lastVisibleIndex >= itemCount - 3 &&
              lastEndReachedItemCount != itemCount
      ) {
        lastEndReachedItemCount = itemCount
        val distanceFromEnd =
            (lastContentHeightPx - (lastScrollOffsetPx + height)).coerceAtLeast(0.0)
        dispatchEndReachedEvent(distanceFromEnd)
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

  private fun dispatchScrollEvent() {
    val reactContext = context as? ReactContext ?: return
    val surfaceId = UIManagerHelper.getSurfaceId(this)
    UIManagerHelper.getEventDispatcher(reactContext)
        ?.dispatchEvent(
            VirtualListScrollEvent(
                surfaceId,
                id,
                lastScrollOffsetPx,
                width.toDouble(),
                lastContentHeightPx,
                width.toDouble(),
                height.toDouble(),
            ),
        )
  }

  private fun dispatchEndReachedEvent(distanceFromEndPx: Double) {
    val reactContext = context as? ReactContext ?: return
    val surfaceId = UIManagerHelper.getSurfaceId(this)
    UIManagerHelper.getEventDispatcher(reactContext)
        ?.dispatchEvent(VirtualListEndReachedEvent(surfaceId, id, distanceFromEndPx))
  }

  override fun computeVerticalScrollRange(): Int =
      lastContentHeightPx.roundToInt().coerceAtLeast(height)

  override fun computeVerticalScrollOffset(): Int = lastScrollOffsetPx.roundToInt().coerceAtLeast(0)

  override fun computeVerticalScrollExtent(): Int = height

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
}
