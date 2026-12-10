/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.fastlist

import android.content.Context
import android.graphics.Canvas
import android.os.SystemClock
import android.util.SparseIntArray
import android.view.MotionEvent
import android.view.VelocityTracker
import android.view.View
import android.view.ViewConfiguration
import android.view.ViewGroup
import android.view.animation.Interpolator
import android.widget.EdgeEffect
import android.widget.OverScroller
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.ReactContext
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.WritableMap
import com.facebook.react.fabric.FabricUIManager
import com.facebook.react.uimanager.PixelUtil
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.common.UIManagerType
import com.facebook.react.uimanager.events.Event
import com.facebook.react.uimanager.events.FabricEventDispatcher
import com.facebook.react.uimanager.events.NativeGestureUtil
import com.facebook.react.views.scroll.ScrollEvent
import com.facebook.react.views.scroll.ScrollEventType
import com.facebook.react.views.view.ReactViewGroup
import com.facebook.systrace.Systrace
import kotlin.math.abs
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt

/**
 * High-performance native virtualizing list container for Android Fabric.
 *
 * Mirrors Android RecyclerView's anchor-based layout and ViewFlinger architecture:
 * - Scrolls smoothly across the full [itemCount] using measured heights + running average, so fast
 *   flings never hit a wall at the end of rendered cells.
 * - Prefetches items ahead of the scroll direction asynchronously on the JS thread so most frames
 *   require zero UI-thread JS work.
 * - Falls back to same-frame synchronous binding (`dispatchEventSynchronously`) whenever a fast
 *   fling catches up to an unmounted visible item, guaranteeing zero blank frames.
 * - Positions recycled [ReactFastListSlotView] children via GPU [translationY] and skips drawing
 *   offscreen slots.
 */
public class ReactFastListView(context: Context) : ReactViewGroup(context) {

  private var itemCount: Int = 0
  private var poolSize: Int = DEFAULT_POOL_SIZE
  private var contentPaddingTopPx: Int = 0
  private var contentPaddingBottomPx: Int = 0
  private var scrollEnabled: Boolean = true
  private var hasHeader: Boolean = false
  private var hasFooter: Boolean = false
  private var hasJsScrollListener: Boolean = false
  private var scrollEventThrottleMs: Int = 1

  // Per-item measured heights in pixels (-1 = unmeasured yet; 0 is a valid measured height).
  private var measuredHeights: IntArray = IntArray(0)
  private var measuredSum: Long = 0L
  private var measuredCount: Int = 0
  private var measuredPositiveCount: Int = 0
  private var estimatedItemHeightPx: Int = PixelUtil.toPixelFromDIP(200f).roundToInt()

  // Slot pool tracking.
  private var slots: Array<ReactFastListSlotView?> = arrayOfNulls(DEFAULT_POOL_SIZE)
  private var slotBoundItem: IntArray = IntArray(DEFAULT_POOL_SIZE) { INVALID_INDEX }
  private var slotMountedItem: IntArray = IntArray(DEFAULT_POOL_SIZE) { INVALID_INDEX }
  private var slotPendingBind: BooleanArray = BooleanArray(DEFAULT_POOL_SIZE)
  private var slotLastType: IntArray = IntArray(DEFAULT_POOL_SIZE) { INVALID_TYPE }
  private var itemTypes: IntArray = IntArray(0)
  private var prevSlotVisible: BooleanArray = BooleanArray(DEFAULT_POOL_SIZE)
  private val itemToSlot: SparseIntArray = SparseIntArray(DEFAULT_POOL_SIZE * 2)
  private var headerSlot: ReactFastListSlotView? = null
  private var footerSlot: ReactFastListSlotView? = null
  private var headerHeightPx: Int = 0
  private var footerHeightPx: Int = 0

  // Anchor-based viewport position (invariant to height changes above the viewport).
  private var anchorIndex: Int = 0
  private var anchorTop: Int = 0
  private var cumulativeScrollY: Double = 0.0
  private var lastScrollDir: Int = 1 // +1 down, -1 up
  private var lastVisibleFirst: Int = 0
  private var lastVisibleLast: Int = -1
  private var lastNotifiedVisibleFirst: Int = -1
  private var lastNotifiedVisibleLast: Int = -1

  // Re-entrancy & async prefetch throttling.
  private var isInLayoutPass: Boolean = false
  private var isInSyncBind: Boolean = false
  private var lastScrollEventTimeMs: Long = 0L
  private var lastJsScrollEventTimeMs: Long = 0L
  private var lastScrollBarAwakenMs: Long = 0L
  private var isMomentumActive: Boolean = false
  private var initializedTopOffset: Boolean = false

  // Touch & fling physics (matches RecyclerView's quintic interpolator + OverScroller).
  private val touchSlop: Int
  private val minFlingVelocity: Int
  private val maxFlingVelocity: Int
  private val scroller: OverScroller
  private val topGlow: EdgeEffect
  private val bottomGlow: EdgeEffect
  private var velocityTracker: VelocityTracker? = null
  private var activePointerId: Int = MotionEvent.INVALID_POINTER_ID
  private var initialTouchY: Float = 0f
  private var initialTouchX: Float = 0f
  private var lastTouchY: Float = 0f
  private var isDragging: Boolean = false
  private var nativeGestureActive: Boolean = false
  private var lastFlingY: Int = 0
  private var isFlingPosted: Boolean = false
  private var lastVelocityY: Float = 0f

  private val viewFlinger =
      object : Runnable {
        override fun run() {
          isFlingPosted = false
          if (!isAttachedToWindow) {
            finishMomentumIfNeeded()
            return
          }
          if (scroller.computeScrollOffset()) {
            val currY = scroller.currY
            val dy = currY - lastFlingY
            lastFlingY = currY
            val velocitySign = if (dy >= 0) 1f else -1f
            lastVelocityY = scroller.currVelocity * velocitySign

            if (dy != 0) {
              val consumed = scrollByInternal(dy, allowSyncBind = true)
              if (consumed == 0 && !scroller.isFinished) {
                scroller.abortAnimation()
                if (dy < 0 && topGlow.isFinished) {
                  topGlow.onAbsorb(scroller.currVelocity.roundToInt().coerceAtLeast(100))
                } else if (dy > 0 && bottomGlow.isFinished) {
                  bottomGlow.onAbsorb(scroller.currVelocity.roundToInt().coerceAtLeast(100))
                }
                postInvalidateOnAnimation()
              }
            }

            if (!scroller.isFinished) {
              postFling()
            } else {
              lastVelocityY = 0f
              finishMomentumIfNeeded()
            }
          } else {
            lastVelocityY = 0f
            finishMomentumIfNeeded()
          }
        }
      }

  init {
    val vc = ViewConfiguration.get(context)
    touchSlop = vc.scaledTouchSlop
    minFlingVelocity = vc.scaledMinimumFlingVelocity
    maxFlingVelocity = vc.scaledMaximumFlingVelocity
    scroller = OverScroller(context, QUINTIC_INTERPOLATOR)
    topGlow = EdgeEffect(context)
    bottomGlow = EdgeEffect(context)
    isVerticalScrollBarEnabled = true
    scrollBarStyle = SCROLLBARS_OUTSIDE_OVERLAY
    setWillNotDraw(false)
    clipToPadding = false
    clipChildren = true
  }

  public fun setItemCount(count: Int) {
    val safeCount = max(0, count)
    if (safeCount == itemCount) {
      return
    }
    val oldHeights = measuredHeights
    val newHeights = IntArray(safeCount) { INVALID_HEIGHT }
    val copyLen = min(oldHeights.size, safeCount)
    if (copyLen > 0) {
      System.arraycopy(oldHeights, 0, newHeights, 0, copyLen)
    }
    measuredHeights = newHeights
    itemCount = safeCount

    // Recompute running average over valid items.
    var sum = 0L
    var cnt = 0
    var posCnt = 0
    for (i in 0 until safeCount) {
      val h = newHeights[i]
      if (h >= 0) {
        cnt++
        if (h > 0) {
          sum += h
          posCnt++
        }
      }
    }
    measuredSum = sum
    measuredCount = cnt
    measuredPositiveCount = posCnt
    if (posCnt > 0) {
      estimatedItemHeightPx = (sum / posCnt).toInt().coerceIn(MIN_ESTIMATE_PX, MAX_ESTIMATE_PX)
    }

    if (itemCount == 0) {
      anchorIndex = 0
      anchorTop = contentPaddingTopPx + headerHeightPx
      cumulativeScrollY = 0.0
    } else if (anchorIndex >= itemCount) {
      anchorIndex = itemCount - 1
      anchorTop = 0
    }
    // Re-sync any slots registered before itemCount was set (or when itemCount grows).
    for (s in 0 until poolSize) {
      val slot = slots[s] ?: continue
      val itemIdx = slot.itemIndex
      if (itemIdx in 0 until itemCount) {
        slotMountedItem[s] = itemIdx
        if (slotBoundItem[s] == INVALID_INDEX) {
          slotBoundItem[s] = itemIdx
          itemToSlot.put(itemIdx, s)
        }
        if (slot.measuredSlotHeight >= 0) {
          recordMeasuredHeight(itemIdx, slot.measuredSlotHeight)
        }
      }
    }
    if (height > 0 && !isInLayoutPass) {
      layoutSlotsAndFill(allowSyncBind = false)
    }
  }

  public fun setItemTypes(types: ReadableArray?) {
    if (types == null || types.size() == 0) {
      itemTypes = IntArray(0)
      return
    }
    val size = types.size()
    val arr = if (itemTypes.size == size) itemTypes else IntArray(size)
    for (i in 0 until size) {
      arr[i] = types.getInt(i)
    }
    itemTypes = arr
    for (s in 0 until poolSize) {
      val bound = slotBoundItem[s]
      if (bound in 0 until size) {
        slotLastType[s] = arr[bound]
      }
    }
  }

  private fun getItemType(index: Int): Int =
      if (index in itemTypes.indices) itemTypes[index] else INVALID_TYPE

  public fun setEstimatedItemSize(sizeDp: Float) {
    if (sizeDp > 0f && measuredCount == 0) {
      estimatedItemHeightPx =
          PixelUtil.toPixelFromDIP(sizeDp).roundToInt().coerceIn(MIN_ESTIMATE_PX, MAX_ESTIMATE_PX)
    }
  }

  public fun setPoolSize(size: Int) {
    val clamped = size.coerceIn(8, 64)
    if (clamped == poolSize) {
      return
    }
    val newSlots = arrayOfNulls<ReactFastListSlotView>(clamped)
    val newBound = IntArray(clamped) { INVALID_INDEX }
    val newMounted = IntArray(clamped) { INVALID_INDEX }
    val newPending = BooleanArray(clamped)
    val newTypes = IntArray(clamped) { INVALID_TYPE }
    val copy = min(poolSize, clamped)
    for (i in 0 until copy) {
      newSlots[i] = slots[i]
      newBound[i] = slotBoundItem[i]
      newMounted[i] = slotMountedItem[i]
      newPending[i] = slotPendingBind[i]
      newTypes[i] = slotLastType[i]
    }
    slots = newSlots
    slotBoundItem = newBound
    slotMountedItem = newMounted
    slotPendingBind = newPending
    slotLastType = newTypes
    prevSlotVisible = BooleanArray(clamped)
    poolSize = clamped
  }

  public fun setContentPaddingTop(dp: Float) {
    val px = PixelUtil.toPixelFromDIP(dp).roundToInt().coerceAtLeast(0)
    if (px != contentPaddingTopPx) {
      val delta = px - contentPaddingTopPx
      contentPaddingTopPx = px
      if (!initializedTopOffset || (anchorIndex == 0 && cumulativeScrollY <= 1.0)) {
        anchorTop += delta
      }
      if (height > 0 && !isInLayoutPass) {
        layoutSlotsAndFill(allowSyncBind = false)
      }
    }
  }

  public fun setContentPaddingBottom(dp: Float) {
    val px = PixelUtil.toPixelFromDIP(dp).roundToInt().coerceAtLeast(0)
    if (px != contentPaddingBottomPx) {
      contentPaddingBottomPx = px
      if (height > 0 && !isInLayoutPass) {
        layoutSlotsAndFill(allowSyncBind = false)
      }
    }
  }

  public fun setShowsVerticalScrollIndicator(show: Boolean) {
    isVerticalScrollBarEnabled = show
  }

  public fun setScrollEnabled(enabled: Boolean) {
    scrollEnabled = enabled
    if (!enabled) {
      stopFling()
    }
  }

  public fun setHasHeader(has: Boolean) {
    hasHeader = has
    if (!has) {
      headerHeightPx = 0
    }
  }

  public fun setHasFooter(has: Boolean) {
    hasFooter = has
    if (!has) {
      footerHeightPx = 0
    }
  }

  public fun setHasJsScrollListener(hasListener: Boolean) {
    hasJsScrollListener = hasListener
  }

  public fun setScrollEventThrottle(throttleMs: Int) {
    scrollEventThrottleMs = max(0, throttleMs)
  }

  public fun scrollToOffset(offsetDp: Float, animated: Boolean) {
    stopFling()
    val targetPx = PixelUtil.toPixelFromDIP(offsetDp).roundToInt().coerceAtLeast(0)
    val delta = targetPx - cumulativeScrollY.roundToInt()
    if (delta == 0) {
      return
    }
    if (animated) {
      lastFlingY = 0
      scroller.startScroll(0, 0, 0, delta, 250)
      startMomentumIfNeeded()
      postFling()
    } else {
      scrollByInternal(delta, allowSyncBind = !isInLayoutPass)
    }
  }

  public fun scrollToIndex(index: Int, viewPosition: Float, viewOffsetDp: Float, animated: Boolean) {
    if (itemCount <= 0) {
      return
    }
    stopFling()
    val targetIdx = index.coerceIn(0, itemCount - 1)
    val viewOffsetPx = PixelUtil.toPixelFromDIP(viewOffsetDp).roundToInt()
    val itemH = getItemHeight(targetIdx)
    val desiredTop =
        ((height - itemH) * viewPosition).roundToInt() + viewOffsetPx +
            (if (targetIdx == 0) contentPaddingTopPx else 0)
    if (!animated) {
      anchorIndex = targetIdx
      anchorTop = desiredTop
      normalizeAnchor()
      clampAnchor()
      recomputeApproxScrollY()
      layoutSlotsAndFill(allowSyncBind = !isInLayoutPass)
      emitScrollEvent(ScrollEventType.SCROLL, force = true)
    } else {
      val targetOffset = computeApproxOffsetOf(targetIdx) - desiredTop
      val delta = targetOffset - cumulativeScrollY.roundToInt()
      lastFlingY = 0
      scroller.startScroll(0, 0, 0, delta, 250)
      startMomentumIfNeeded()
      postFling()
    }
  }

  public fun flashScrollIndicators() {
    awakenScrollBars()
  }

  override fun addView(child: View, index: Int, params: ViewGroup.LayoutParams?) {
    super.addView(child, index, params)
    if (child is ReactFastListSlotView) {
      registerSlot(child)
    }
  }

  override fun removeView(view: View) {
    if (view is ReactFastListSlotView) {
      unregisterSlot(view)
    }
    super.removeView(view)
  }

  override fun removeViewAt(index: Int) {
    val child = getChildAt(index)
    if (child is ReactFastListSlotView) {
      unregisterSlot(child)
    }
    super.removeViewAt(index)
  }

  private fun registerSlot(slot: ReactFastListSlotView) {
    val sIdx = slot.slotIndex
    when {
      sIdx == ReactFastListSlotView.HEADER_SLOT_INDEX -> {
        headerSlot = slot
        headerHeightPx = max(0, slot.measuredSlotHeight)
      }
      sIdx == ReactFastListSlotView.FOOTER_SLOT_INDEX -> {
        footerSlot = slot
        footerHeightPx = max(0, slot.measuredSlotHeight)
      }
      sIdx in 0 until 64 -> {
        if (sIdx >= poolSize) {
          setPoolSize(sIdx + 1)
        }
        slots[sIdx] = slot
        val itemIdx = slot.itemIndex
        if (itemIdx >= 0) {
          slotMountedItem[sIdx] = itemIdx
          if (slotBoundItem[sIdx] == INVALID_INDEX) {
            slotBoundItem[sIdx] = itemIdx
            itemToSlot.put(itemIdx, sIdx)
          }
          if (itemIdx < itemCount && slot.measuredSlotHeight >= 0) {
            recordMeasuredHeight(itemIdx, slot.measuredSlotHeight)
          }
        }
      }
    }
  }

  private fun unregisterSlot(slot: ReactFastListSlotView) {
    val sIdx = slot.slotIndex
    when {
      sIdx == ReactFastListSlotView.HEADER_SLOT_INDEX -> {
        if (headerSlot === slot) headerSlot = null
      }
      sIdx == ReactFastListSlotView.FOOTER_SLOT_INDEX -> {
        if (footerSlot === slot) footerSlot = null
      }
      sIdx in 0 until poolSize -> {
        if (slots[sIdx] === slot) {
          val bound = slotBoundItem[sIdx]
          if (bound >= 0 && itemToSlot.get(bound, INVALID_INDEX) == sIdx) {
            itemToSlot.delete(bound)
          }
          slots[sIdx] = null
          slotBoundItem[sIdx] = INVALID_INDEX
          slotMountedItem[sIdx] = INVALID_INDEX
          slotPendingBind[sIdx] = false
        }
      }
    }
  }

  internal fun onSlotBindingUpdated(slot: ReactFastListSlotView, slotIndex: Int, itemIndex: Int) {
    when {
      slotIndex == ReactFastListSlotView.HEADER_SLOT_INDEX -> {
        headerSlot = slot
        headerHeightPx = max(0, slot.measuredSlotHeight)
      }
      slotIndex == ReactFastListSlotView.FOOTER_SLOT_INDEX -> {
        footerSlot = slot
        footerHeightPx = max(0, slot.measuredSlotHeight)
      }
      slotIndex in 0 until poolSize -> {
        slots[slotIndex] = slot
        slotMountedItem[slotIndex] = itemIndex
        if (itemIndex in 0 until itemCount) {
          if (slotBoundItem[slotIndex] == itemIndex) {
            slotPendingBind[slotIndex] = false
          } else if (slotBoundItem[slotIndex] == INVALID_INDEX) {
            slotBoundItem[slotIndex] = itemIndex
            slotPendingBind[slotIndex] = false
            itemToSlot.put(itemIndex, slotIndex)
          }
        } else {
          slotPendingBind[slotIndex] = false
        }
        if (!isInSyncBind && height > 0) {
          if (itemIndex in lastVisibleFirst..lastVisibleLast || lastVisibleLast < anchorIndex) {
            if (!isInLayoutPass) {
              layoutSlotsAndFill(allowSyncBind = false)
            } else {
              positionVisibleSlotsOnly()
            }
          } else {
            maybePrefetchAsync()
          }
        }
      }
    }
  }

  internal fun onSlotMeasured(
      slot: ReactFastListSlotView,
      slotIndex: Int,
      itemIndex: Int,
      newHeight: Int,
  ) {
    var heightChanged = false
    var affectsVisible = false
    when {
      slotIndex == ReactFastListSlotView.HEADER_SLOT_INDEX -> {
        val delta = newHeight - headerHeightPx
        headerHeightPx = newHeight
        if (anchorIndex == 0 && cumulativeScrollY <= 1.0 && delta != 0) {
          anchorTop = contentPaddingTopPx + headerHeightPx
        }
        heightChanged = delta != 0
        affectsVisible = true
      }
      slotIndex == ReactFastListSlotView.FOOTER_SLOT_INDEX -> {
        heightChanged = newHeight != footerHeightPx
        footerHeightPx = newHeight
        affectsVisible = true
      }
      slotIndex in 0 until poolSize && itemIndex in 0 until itemCount && newHeight >= 0 -> {
        val oldH = getItemHeight(itemIndex)
        val changed = recordMeasuredHeight(itemIndex, newHeight)
        if (changed) {
          // If scrolling UP and the anchor item just got its true height, pin its bottom edge so
          // visible content below it doesn't shift, then normalize & clamp so anchorTop never
          // drifts past index 0 or leaves a gap above the viewport.
          if (lastScrollDir < 0 && itemIndex == anchorIndex && anchorTop < 0) {
            anchorTop -= (newHeight - oldH)
            normalizeAnchor()
            clampAnchor()
          }
        }
        heightChanged = changed
        affectsVisible =
            itemIndex in lastVisibleFirst..lastVisibleLast || lastVisibleLast < anchorIndex
      }
    }
    if (!isInSyncBind && height > 0 && affectsVisible) {
      if (heightChanged && !isInLayoutPass) {
        layoutSlotsAndFill(allowSyncBind = false)
      } else {
        positionVisibleSlotsOnly()
      }
    }
  }

  private fun recordMeasuredHeight(itemIndex: Int, heightPx: Int): Boolean {
    if (itemIndex !in 0 until itemCount || heightPx < 0) {
      return false
    }
    val prev = measuredHeights[itemIndex]
    if (prev == heightPx) {
      return false
    }
    if (prev < 0) {
      measuredCount++
      if (heightPx > 0) {
        measuredSum += heightPx
        measuredPositiveCount++
      }
    } else {
      if (prev > 0) {
        measuredSum -= prev
        measuredPositiveCount--
      }
      if (heightPx > 0) {
        measuredSum += heightPx
        measuredPositiveCount++
      }
    }
    measuredHeights[itemIndex] = heightPx
    if (measuredPositiveCount > 0) {
      estimatedItemHeightPx =
          (measuredSum / measuredPositiveCount).toInt().coerceIn(MIN_ESTIMATE_PX, MAX_ESTIMATE_PX)
    }
    return true
  }

  private fun getItemHeight(index: Int): Int {
    if (index !in 0 until itemCount) {
      return estimatedItemHeightPx
    }
    val h = measuredHeights[index]
    return if (h >= 0) h else estimatedItemHeightPx
  }

  override fun onLayout(changed: Boolean, left: Int, top: Int, right: Int, bottom: Int) {
    isInLayoutPass = true
    try {
      super.onLayout(changed, left, top, right, bottom)
      if (!initializedTopOffset && bottom > top) {
        initializedTopOffset = true
        anchorIndex = 0
        anchorTop = contentPaddingTopPx + headerHeightPx
        cumulativeScrollY = 0.0
      }
      if (bottom > top) {
        topGlow.setSize(right - left, bottom - top)
        bottomGlow.setSize(right - left, bottom - top)
        layoutSlotsAndFill(allowSyncBind = false)
      }
    } finally {
      isInLayoutPass = false
    }
  }

  override fun onDetachedFromWindow() {
    super.onDetachedFromWindow()
    stopFling()
    velocityTracker?.recycle()
    velocityTracker = null
  }

  override fun canScrollVertically(direction: Int): Boolean {
    if (!scrollEnabled || itemCount <= 0 || height <= 0) {
      return false
    }
    return if (direction < 0) {
      anchorIndex > 0 || anchorTop < contentPaddingTopPx + headerHeightPx
    } else {
      !isAtBottom()
    }
  }

  private fun isAtBottom(): Boolean {
    if (itemCount <= 0) return true
    var y = anchorTop
    var idx = anchorIndex
    while (idx < itemCount && y < height) {
      y += getItemHeight(idx)
      idx++
    }
    if (idx < itemCount) return false
    val totalBottom = y + footerHeightPx + contentPaddingBottomPx
    return totalBottom <= height
  }

  override fun onInterceptTouchEvent(ev: MotionEvent): Boolean {
    if (!scrollEnabled) return false

    when (ev.actionMasked) {
      MotionEvent.ACTION_DOWN -> {
        activePointerId = ev.getPointerId(0)
        initialTouchX = ev.x
        initialTouchY = ev.y
        lastTouchY = ev.y
        velocityTracker?.clear() ?: run { velocityTracker = VelocityTracker.obtain() }
        velocityTracker?.addMovement(ev)

        if (!scroller.isFinished) {
          stopFling()
          startDrag(ev)
          return true
        }
        isDragging = false
      }
      MotionEvent.ACTION_MOVE -> {
        val ptrIdx = ev.findPointerIndex(activePointerId)
        if (ptrIdx < 0) return false
        val x = ev.getX(ptrIdx)
        val y = ev.getY(ptrIdx)
        val dx = abs(x - initialTouchX)
        val dy = abs(y - initialTouchY)
        if (dy > touchSlop && dy >= dx) {
          lastTouchY = y
          startDrag(ev)
          return true
        }
      }
      MotionEvent.ACTION_UP,
      MotionEvent.ACTION_CANCEL -> {
        activePointerId = MotionEvent.INVALID_POINTER_ID
        isDragging = false
      }
    }
    return false
  }

  private fun startDrag(ev: MotionEvent) {
    if (!isDragging) {
      isDragging = true
      parent?.requestDisallowInterceptTouchEvent(true)
      NativeGestureUtil.notifyNativeGestureStarted(this, ev)
      nativeGestureActive = true
      emitScrollEvent(ScrollEventType.BEGIN_DRAG, force = true)
    }
  }

  override fun onTouchEvent(ev: MotionEvent): Boolean {
    if (!scrollEnabled) return false

    if (velocityTracker == null) {
      velocityTracker = VelocityTracker.obtain()
    }
    velocityTracker?.addMovement(ev)

    when (ev.actionMasked) {
      MotionEvent.ACTION_DOWN -> {
        activePointerId = ev.getPointerId(0)
        initialTouchX = ev.x
        initialTouchY = ev.y
        lastTouchY = ev.y
        if (!scroller.isFinished) {
          stopFling()
        }
        return true
      }
      MotionEvent.ACTION_POINTER_DOWN -> {
        val actionIdx = ev.actionIndex
        activePointerId = ev.getPointerId(actionIdx)
        lastTouchY = ev.getY(actionIdx)
      }
      MotionEvent.ACTION_POINTER_UP -> {
        val actionIdx = ev.actionIndex
        if (ev.getPointerId(actionIdx) == activePointerId) {
          val newIdx = if (actionIdx == 0) 1 else 0
          activePointerId = ev.getPointerId(newIdx)
          lastTouchY = ev.getY(newIdx)
        }
      }
      MotionEvent.ACTION_MOVE -> {
        val ptrIdx = ev.findPointerIndex(activePointerId)
        if (ptrIdx < 0) return true
        val y = ev.getY(ptrIdx)
        val dy = (lastTouchY - y).roundToInt()
        if (!isDragging && abs(y - initialTouchY) > touchSlop) {
          startDrag(ev)
        }
        if (isDragging && dy != 0) {
          lastTouchY = y
          val consumed = scrollByInternal(dy, allowSyncBind = true)
          val unconsumed = dy - consumed
          if (unconsumed < 0) {
            topGlow.onPull(-unconsumed.toFloat() / max(1, height), ev.getX(ptrIdx) / max(1, width))
            postInvalidateOnAnimation()
          } else if (unconsumed > 0) {
            bottomGlow.onPull(
                unconsumed.toFloat() / max(1, height),
                1f - ev.getX(ptrIdx) / max(1, width),
            )
            postInvalidateOnAnimation()
          }
        }
      }
      MotionEvent.ACTION_UP -> {
        val vt = velocityTracker
        var vy = 0f
        if (vt != null) {
          vt.computeCurrentVelocity(1000, maxFlingVelocity.toFloat())
          vy =
              if (activePointerId != MotionEvent.INVALID_POINTER_ID) {
                vt.getYVelocity(activePointerId)
              } else {
                0f
              }
          vt.recycle()
          velocityTracker = null
        }
        releaseEdgeEffects()
        if (isDragging) {
          lastVelocityY = -vy
          emitScrollEvent(ScrollEventType.END_DRAG, force = true)
        }
        if (nativeGestureActive) {
          NativeGestureUtil.notifyNativeGestureEnded(this, ev)
          nativeGestureActive = false
        }
        isDragging = false
        activePointerId = MotionEvent.INVALID_POINTER_ID

        val flingVy = (-vy).roundToInt()
        if (abs(flingVy) >= minFlingVelocity) {
          fling(flingVy)
        }
      }
      MotionEvent.ACTION_CANCEL -> {
        velocityTracker?.recycle()
        velocityTracker = null
        releaseEdgeEffects()
        if (nativeGestureActive) {
          NativeGestureUtil.notifyNativeGestureEnded(this, ev)
          nativeGestureActive = false
        }
        isDragging = false
        activePointerId = MotionEvent.INVALID_POINTER_ID
      }
    }
    return true
  }

  private fun releaseEdgeEffects() {
    var needsInvalidate = false
    if (!topGlow.isFinished) {
      topGlow.onRelease()
      needsInvalidate = true
    }
    if (!bottomGlow.isFinished) {
      bottomGlow.onRelease()
      needsInvalidate = true
    }
    if (needsInvalidate) {
      postInvalidateOnAnimation()
    }
  }

  private fun fling(velocityY: Int) {
    lastFlingY = 0
    lastScrollDir = if (velocityY >= 0) 1 else -1
    lastVelocityY = velocityY.toFloat()
    scroller.fling(
        0,
        0,
        0,
        velocityY,
        0,
        0,
        Int.MIN_VALUE / 2,
        Int.MAX_VALUE / 2,
    )
    startMomentumIfNeeded()
    maybePrefetchAsync()
    postFling()
  }

  private fun postFling() {
    if (!isFlingPosted) {
      isFlingPosted = true
      postOnAnimation(viewFlinger)
    }
  }

  private fun stopFling() {
    if (!scroller.isFinished) {
      scroller.abortAnimation()
    }
    if (isFlingPosted) {
      removeCallbacks(viewFlinger)
      isFlingPosted = false
    }
    lastVelocityY = 0f
    finishMomentumIfNeeded()
  }

  private fun startMomentumIfNeeded() {
    if (!isMomentumActive) {
      isMomentumActive = true
      emitScrollEvent(ScrollEventType.MOMENTUM_BEGIN, force = true)
    }
  }

  private fun finishMomentumIfNeeded() {
    if (isMomentumActive) {
      isMomentumActive = false
      emitScrollEvent(ScrollEventType.MOMENTUM_END, force = true)
    }
  }

  private fun scrollByInternal(dy: Int, allowSyncBind: Boolean): Int {
    if (itemCount <= 0 || height <= 0 || dy == 0) {
      return 0
    }
    Systrace.beginSection(Systrace.TRACE_TAG_REACT, "ReactFastListView.scrollBy")
    try {
      lastScrollDir = if (dy > 0) 1 else -1

      val prevAnchorIdx = anchorIndex
      val prevAnchorTop = anchorTop

      anchorTop -= dy
      normalizeAnchor()
      val clampedDelta = clampAnchor()

      val actualDy = dy - clampedDelta
      if (actualDy == 0 && prevAnchorIdx == anchorIndex && prevAnchorTop == anchorTop) {
        return 0
      }

      if (anchorIndex == 0 && anchorTop >= contentPaddingTopPx + headerHeightPx) {
        cumulativeScrollY = 0.0
      } else {
        cumulativeScrollY = max(0.0, cumulativeScrollY + actualDy)
      }

      layoutSlotsAndFill(allowSyncBind = allowSyncBind)
      val nowMs = SystemClock.uptimeMillis()
      if (nowMs - lastScrollBarAwakenMs >= SCROLLBAR_AWAKEN_INTERVAL_MS) {
        lastScrollBarAwakenMs = nowMs
        awakenScrollBars()
      }
      emitScrollEvent(ScrollEventType.SCROLL, force = false)
      return actualDy
    } finally {
      Systrace.endSection(Systrace.TRACE_TAG_REACT)
    }
  }

  private fun normalizeAnchor() {
    if (itemCount <= 0) {
      anchorIndex = 0
      anchorTop = contentPaddingTopPx + headerHeightPx
      return
    }
    while (anchorIndex < itemCount - 1) {
      val h = getItemHeight(anchorIndex)
      if (anchorTop + h <= 0) {
        anchorTop += h
        anchorIndex++
      } else {
        break
      }
    }
    while (anchorIndex > 0 && anchorTop > 0) {
      anchorIndex--
      anchorTop -= getItemHeight(anchorIndex)
    }
  }

  /**
   * Clamps the anchor strictly to the true top (index 0) or true bottom (index itemCount - 1).
   * Returns any unconsumed overshoot in pixels (negative at top, positive at bottom).
   */
  private fun clampAnchor(): Int {
    if (itemCount <= 0 || height <= 0) return 0

    // Top clamp: item 0 starts at contentPaddingTopPx + headerHeightPx.
    val topOrigin = contentPaddingTopPx + headerHeightPx
    if (anchorIndex == 0 && anchorTop > topOrigin) {
      val overshoot = topOrigin - anchorTop // negative
      anchorTop = topOrigin
      return overshoot
    }

    // Bottom clamp: check if we reached the very last item (itemCount - 1).
    var y = anchorTop
    var idx = anchorIndex
    while (idx < itemCount && y < height) {
      y += getItemHeight(idx)
      idx++
    }
    if (idx == itemCount) {
      val totalBottom = y + footerHeightPx + contentPaddingBottomPx
      if (totalBottom < height) {
        // Check if total list content is shorter than the viewport -> pin to top!
        val shiftDown = height - totalBottom
        val prevTop = anchorTop
        anchorTop += shiftDown
        normalizeAnchor()
        if (anchorIndex == 0 && anchorTop > topOrigin) {
          anchorTop = topOrigin
          return shiftDown - (anchorTop - prevTop)
        }
        return shiftDown
      }
    }
    return 0
  }

  /**
   * Core layout & binding pass:
   * 1. Computes visible range [visFirst..visLast].
   * 2. If any visible item is not yet mounted and [allowSyncBind] is true, binds all missing
   *    visible items SYNCHRONOUSLY in this frame before draw (0% blanks!).
   * 3. Updates [translationY] and [visibility] for every slot.
   * 4. Dispatches non-blocking async prefetch for items ahead of the scroll direction.
   */
  private fun layoutSlotsAndFill(allowSyncBind: Boolean) {
    if (itemCount <= 0 || height <= 0) {
      hideAllItemSlots()
      return
    }

    Systrace.beginSection(Systrace.TRACE_TAG_REACT, "ReactFastListView.layoutSlotsAndFill")
    try {
      val syncBudgetStartNs = System.nanoTime()
      var pass = 0
      while (pass < 4) {
        pass++
        val (visFirst, visLast) = computeVisibleRange()
        lastVisibleFirst = visFirst
        lastVisibleLast = visLast

        // Find visible items that are not yet mounted in their slot.
        var missingSyncSlots: ArrayList<Long>? = null
        for (idx in visFirst..visLast) {
          val existingSlot = itemToSlot.get(idx, INVALID_INDEX)
          val isMounted =
              existingSlot in 0 until poolSize &&
                  slotBoundItem[existingSlot] == idx &&
                  slotMountedItem[existingSlot] == idx
          if (!isMounted) {
            val targetSlot =
                if (existingSlot in 0 until poolSize && slotBoundItem[existingSlot] == idx) {
                  existingSlot
                } else {
                  allocateSlotForItem(idx, visFirst, visLast)
                }
            if (targetSlot >= 0) {
              if (missingSyncSlots == null) {
                missingSyncSlots = ArrayList(4)
              }
              missingSyncSlots.add(packAssignment(targetSlot, idx))
            }
          }
        }

        if (missingSyncSlots != null && missingSyncSlots.isNotEmpty()) {
          val syncElapsedNs = System.nanoTime() - syncBudgetStartNs
          val withinSyncBudget = pass == 1 || syncElapsedNs < MAX_SYNC_BIND_BUDGET_NS
          if (allowSyncBind && withinSyncBudget && !isInSyncBind && !isInLayoutPass && isAttachedToWindow) {
            // First flush any paused/deferred async mount items on the UI thread before hitting JS
            // synchronously — often the visible item is already committed and half-created!
            val reactContext = context as? ReactContext
            val fabricUiManager =
                reactContext?.let { UIManagerHelper.getUIManager(it, UIManagerType.FABRIC) }
                    as? FabricUIManager
            if (fabricUiManager != null) {
              isInSyncBind = true
              try {
                fabricUiManager.flushPendingMountItemsSynchronously()
              } finally {
                isInSyncBind = false
              }
              // Filter out slots that just finished mounting during the flush!
              var writeIdx = 0
              for (k in missingSyncSlots.indices) {
                val packed = missingSyncSlots[k]
                val s = (packed ushr 32).toInt()
                val itemIdx = (packed and 0xFFFFFFFFL).toInt()
                if (s !in 0 until poolSize || slotMountedItem[s] != itemIdx) {
                  missingSyncSlots[writeIdx++] = packed
                }
              }
              while (missingSyncSlots.size > writeIdx) {
                missingSyncSlots.removeAt(missingSyncSlots.size - 1)
              }
              if (missingSyncSlots.isEmpty()) {
                normalizeAnchor()
                clampAnchor()
                continue
              }
            }
            // During extreme blur-speed flings, cap same-frame sync binds to 2 slots so we don't
            // freeze the UI thread mounting 4+ heavy posts at once; dispatch the rest
            // asynchronously so the next frame fills immediately.
            val maxSyncPerPass =
                if (abs(lastVelocityY) > BLUR_FLING_VELOCITY_PX_S) 2 else missingSyncSlots.size
            val syncBatch =
                if (missingSyncSlots.size > maxSyncPerPass) {
                  missingSyncSlots.subList(0, maxSyncPerPass)
                } else {
                  missingSyncSlots
                }
            val asyncOverflow =
                if (missingSyncSlots.size > maxSyncPerPass) {
                  ArrayList(missingSyncSlots.subList(maxSyncPerPass, missingSyncSlots.size))
                } else {
                  null
                }
            isInSyncBind = true
            try {
              dispatchBindSlotsEvent(syncBatch, visFirst, visLast, synchronous = true)
              fabricUiManager?.flushPendingMountItemsSynchronously()
            } finally {
              isInSyncBind = false
            }
            if (asyncOverflow != null && asyncOverflow.isNotEmpty()) {
              for (k in asyncOverflow.indices) {
                val s = (asyncOverflow[k] ushr 32).toInt()
                if (s in 0 until poolSize) {
                  slotPendingBind[s] = true
                }
              }
              dispatchBindSlotsEvent(asyncOverflow, visFirst, visLast, synchronous = false)
              normalizeAnchor()
              clampAnchor()
              break
            }
            // Newly mounted slots may have updated measuredHeights — clamp & re-check once.
            normalizeAnchor()
            clampAnchor()
            continue
          } else {
            for (k in missingSyncSlots.indices) {
              val s = (missingSyncSlots[k] ushr 32).toInt()
              if (s in 0 until poolSize) {
                slotPendingBind[s] = true
              }
            }
            dispatchBindSlotsEvent(missingSyncSlots, visFirst, visLast, synchronous = false)
          }
        }
        break
      }

      positionVisibleSlotsOnly()
      maybePrefetchAsync()
      if (lastVisibleFirst != lastNotifiedVisibleFirst ||
          lastVisibleLast != lastNotifiedVisibleLast) {
        dispatchBindSlotsEvent(emptyList(), lastVisibleFirst, lastVisibleLast, synchronous = false)
      }
    } finally {
      Systrace.endSection(Systrace.TRACE_TAG_REACT)
    }
  }

  private fun computeVisibleRange(): Pair<Int, Int> {
    var y = anchorTop
    var idx = anchorIndex
    val first = idx
    while (idx < itemCount - 1 && y + getItemHeight(idx) < height) {
      y += getItemHeight(idx)
      idx++
    }
    return Pair(first.coerceIn(0, itemCount - 1), idx.coerceIn(0, itemCount - 1))
  }

  private fun positionVisibleSlotsOnly() {
    if (itemCount <= 0 || height <= 0) {
      hideAllItemSlots()
      return
    }

    var visibilityChanged = false

    val prevVisible = prevSlotVisible
    for (s in 0 until poolSize) {
      val slot = slots[s] ?: continue
      prevVisible[s] = slot.isSlotVisible
      slot.isSlotVisible = false
    }

    // Position header if visible at top (GPU translationY only, no visibility flips).
    val hSlot = headerSlot
    if (hSlot != null) {
      val prevH = hSlot.isSlotVisible
      if (hasHeader && anchorIndex == 0 && anchorTop > 0) {
        val headerY = anchorTop - headerHeightPx
        val vis = headerY + headerHeightPx > 0 && headerY < height
        hSlot.isSlotVisible = vis
        val targetY = if (vis) headerY.toFloat() else OFFSCREEN_TRANSLATION_Y
        if (hSlot.translationY != targetY) {
          hSlot.translationY = targetY
        }
      } else {
        hSlot.isSlotVisible = false
        if (hSlot.translationY != OFFSCREEN_TRANSLATION_Y) {
          hSlot.translationY = OFFSCREEN_TRANSLATION_Y
        }
      }
      if (prevH != hSlot.isSlotVisible) {
        visibilityChanged = true
      }
    }

    var y = anchorTop
    var idx = anchorIndex
    while (idx < itemCount && y < height) {
      val itemH = getItemHeight(idx)
      val sIdx = itemToSlot.get(idx, INVALID_INDEX)
      if (sIdx in 0 until poolSize && slotMountedItem[sIdx] == idx) {
        val slot = slots[sIdx]
        if (slot != null) {
          slot.isSlotVisible = true
          val targetY = y.toFloat()
          if (slot.translationY != targetY) {
            slot.translationY = targetY
          }
        }
      }
      y += itemH
      idx++
    }

    // Position footer if visible after the last item.
    val fSlot = footerSlot
    if (fSlot != null) {
      val prevF = fSlot.isSlotVisible
      if (hasFooter && idx == itemCount && y < height) {
        fSlot.isSlotVisible = true
        val targetY = y.toFloat()
        if (fSlot.translationY != targetY) {
          fSlot.translationY = targetY
        }
      } else {
        fSlot.isSlotVisible = false
        if (fSlot.translationY != OFFSCREEN_TRANSLATION_Y) {
          fSlot.translationY = OFFSCREEN_TRANSLATION_Y
        }
      }
      if (prevF != fSlot.isSlotVisible) {
        visibilityChanged = true
      }
    }

    for (s in 0 until poolSize) {
      val slot = slots[s] ?: continue
      if (prevVisible[s] != slot.isSlotVisible) {
        visibilityChanged = true
        if (slot.isSlotVisible) {
          slot.flushOffscreenInvalidationIfNeeded()
        }
      }
      if (!slot.isSlotVisible && slot.translationY != OFFSCREEN_TRANSLATION_Y) {
        slot.translationY = OFFSCREEN_TRANSLATION_Y
      }
    }

    // Only invalidate ReactFastListView when the set of visible slots actually changes so
    // drawChild() includes newly entering slots while 90%+ of scroll frames stay pure GPU
    // translationY updates with zero display-list re-recording.
    if (visibilityChanged) {
      invalidate()
    }
  }

  private fun hideAllItemSlots() {
    var changed = false
    for (s in 0 until poolSize) {
      val slot = slots[s] ?: continue
      if (slot.isSlotVisible) {
        slot.isSlotVisible = false
        changed = true
      }
      if (slot.translationY != OFFSCREEN_TRANSLATION_Y) {
        slot.translationY = OFFSCREEN_TRANSLATION_Y
      }
    }
    if (changed) {
      invalidate()
    }
  }

  private fun countPendingAsyncBinds(): Int {
    var count = 0
    for (s in 0 until poolSize) {
      if (slotPendingBind[s]) count++
    }
    return count
  }

  private fun countReadyAhead(visFirst: Int, visLast: Int): Int {
    var ready = 0
    if (lastScrollDir >= 0) {
      val end = min(itemCount - 1, visLast + 16)
      for (idx in (visLast + 1)..end) {
        val s = itemToSlot.get(idx, INVALID_INDEX)
        if (s in 0 until poolSize && slotMountedItem[s] == idx) ready++ else break
      }
    } else {
      val start = max(0, visFirst - 16)
      for (idx in (visFirst - 1) downTo start) {
        val s = itemToSlot.get(idx, INVALID_INDEX)
        if (s in 0 until poolSize && slotMountedItem[s] == idx) ready++ else break
      }
    }
    return ready
  }

  private fun maybePrefetchAsync() {
    if (itemCount <= 0 || isInSyncBind) {
      return
    }
    val (visFirst, visLast) = computeVisibleRange()
    val pendingNow = countPendingAsyncBinds()
    val readyAhead = countReadyAhead(visFirst, visLast)
    val isFastFling = abs(lastVelocityY) > FAST_FLING_VELOCITY_PX_S
    // Scale prefetch pipeline depth and batch size dynamically with fling velocity and runway.
    val maxPending =
        when {
          readyAhead < 4 -> 6
          isFastFling || readyAhead < 8 -> 4
          else -> MAX_PENDING_ASYNC_BINDS
        }
    if (pendingNow >= maxPending) {
      return
    }
    val desiredBatch = if (readyAhead < 5 || isFastFling) 2 else PREFETCH_BATCH_SIZE
    val batchLimit = min(desiredBatch, maxPending - pendingNow)
    if (batchLimit <= 0) {
      return
    }
    val prefetchBatch = ArrayList<Long>(batchLimit)

    val targetAhead = if (isFastFling) PREFETCH_AHEAD_FAST else PREFETCH_AHEAD
    val keepBehind = if (isFastFling) KEEP_BEHIND_FAST else KEEP_BEHIND
    val aheadCount = min(targetAhead, max(4, poolSize - (visLast - visFirst + 1) - keepBehind))
    if (lastScrollDir >= 0) {
      // Scrolling down: prefetch ahead below viewport, then small buffer above.
      val end = min(itemCount - 1, visLast + aheadCount)
      for (idx in (visLast + 1)..end) {
        if (prefetchBatch.size >= batchLimit) break
        if (itemToSlot.get(idx, INVALID_INDEX) == INVALID_INDEX) {
          val slot = allocateSlotForItem(idx, visFirst, visLast)
          if (slot >= 0) {
            slotPendingBind[slot] = true
            prefetchBatch.add(packAssignment(slot, idx))
          }
        }
      }
      if (prefetchBatch.isEmpty()) {
        val start = max(0, visFirst - KEEP_BEHIND)
        for (idx in (visFirst - 1) downTo start) {
          if (prefetchBatch.size >= batchLimit) break
          if (itemToSlot.get(idx, INVALID_INDEX) == INVALID_INDEX) {
            val slot = allocateSlotForItem(idx, visFirst, visLast)
            if (slot >= 0) {
              slotPendingBind[slot] = true
              prefetchBatch.add(packAssignment(slot, idx))
            }
          }
        }
      }
    } else {
      // Scrolling up: prefetch ahead above viewport, then small buffer below.
      val start = max(0, visFirst - aheadCount)
      for (idx in (visFirst - 1) downTo start) {
        if (prefetchBatch.size >= batchLimit) break
        if (itemToSlot.get(idx, INVALID_INDEX) == INVALID_INDEX) {
          val slot = allocateSlotForItem(idx, visFirst, visLast)
          if (slot >= 0) {
            slotPendingBind[slot] = true
            prefetchBatch.add(packAssignment(slot, idx))
          }
        }
      }
      if (prefetchBatch.isEmpty()) {
        val end = min(itemCount - 1, visLast + KEEP_BEHIND)
        for (idx in (visLast + 1)..end) {
          if (prefetchBatch.size >= batchLimit) break
          if (itemToSlot.get(idx, INVALID_INDEX) == INVALID_INDEX) {
            val slot = allocateSlotForItem(idx, visFirst, visLast)
            if (slot >= 0) {
              slotPendingBind[slot] = true
              prefetchBatch.add(packAssignment(slot, idx))
            }
          }
        }
      }
    }

    if (prefetchBatch.isNotEmpty()) {
      dispatchBindSlotsEvent(prefetchBatch, visFirst, visLast, synchronous = false)
    }
  }

  private fun allocateSlotForItem(itemIndex: Int, visFirst: Int, visLast: Int): Int {
    val wantedType = getItemType(itemIndex)
    // 1. Prefer an unused slot.
    for (s in 0 until poolSize) {
      if (slotBoundItem[s] == INVALID_INDEX) {
        bindSlotMapping(s, itemIndex)
        return s
      }
    }

    // 2. Evict an offscreen slot with strict priority:
    //    (a) Never cannibalize prefetched slots AHEAD of scroll direction when behind slots exist.
    //    (b) Avoid evicting in-flight async binds.
    //    (c) Among behind-direction slots past the KEEP_BEHIND back-buffer, prefer matching type.
    //    (d) Tie-break by distance from viewport.
    var bestSlot = INVALID_INDEX
    var bestScore = Int.MIN_VALUE
    for (s in 0 until poolSize) {
      val bound = slotBoundItem[s]
      if (bound in visFirst..visLast) {
        continue // Never evict a currently visible item!
      }
      val dist = if (bound < visFirst) visFirst - bound else bound - visLast
      val isBehindDir = (lastScrollDir >= 0 && bound < visFirst) || (lastScrollDir < 0 && bound > visLast)
      val typeMatch = wantedType != INVALID_TYPE && slotLastType[s] == wantedType
      var score = dist * 2
      if (isBehindDir) {
        score += 100000
      }
      if (slotPendingBind[s]) {
        score -= 50000
      }
      if (typeMatch && isBehindDir && dist > KEEP_BEHIND) {
        score += 10000
      }
      if (score > bestScore) {
        bestScore = score
        bestSlot = s
      }
    }
    if (bestSlot >= 0) {
      bindSlotMapping(bestSlot, itemIndex)
    }
    return bestSlot
  }

  private fun bindSlotMapping(slotIndex: Int, newItemIndex: Int) {
    val oldItem = slotBoundItem[slotIndex]
    if (oldItem >= 0 && itemToSlot.get(oldItem, INVALID_INDEX) == slotIndex) {
      itemToSlot.delete(oldItem)
    }
    slotBoundItem[slotIndex] = newItemIndex
    slotPendingBind[slotIndex] = false
    val t = getItemType(newItemIndex)
    if (t != INVALID_TYPE) {
      slotLastType[slotIndex] = t
    }
    itemToSlot.put(newItemIndex, slotIndex)
  }

  private fun dispatchBindSlotsEvent(
      packedAssignments: List<Long>,
      visibleFirst: Int,
      visibleLast: Int,
      synchronous: Boolean,
  ) {
    val reactContext = context as? ReactContext ?: return
    val dispatcher = UIManagerHelper.getEventDispatcherForReactTag(reactContext, id) ?: return
    val surfaceId = UIManagerHelper.getSurfaceId(this)
    lastNotifiedVisibleFirst = visibleFirst
    lastNotifiedVisibleLast = visibleLast
    dispatcher.dispatchEvent(
        BindSlotsEvent(surfaceId, id, packedAssignments, visibleFirst, visibleLast, synchronous),
    )
  }

  private fun computeTotalEstimatedContentHeight(): Int {
    val unmeasured = max(0, itemCount - measuredCount)
    val itemsTotal = measuredSum + unmeasured.toLong() * estimatedItemHeightPx.toLong()
    return (contentPaddingTopPx + headerHeightPx + itemsTotal + footerHeightPx + contentPaddingBottomPx)
        .coerceAtMost(Int.MAX_VALUE.toLong())
        .toInt()
  }

  private fun computeApproxOffsetOf(index: Int): Int {
    var sum = contentPaddingTopPx + headerHeightPx
    val clamped = index.coerceIn(0, itemCount)
    for (i in 0 until clamped) {
      sum += getItemHeight(i)
    }
    return sum
  }

  private fun recomputeApproxScrollY() {
    cumulativeScrollY = max(0.0, (computeApproxOffsetOf(anchorIndex) - anchorTop).toDouble())
  }

  private fun emitScrollEvent(type: ScrollEventType, force: Boolean) {
    val now = SystemClock.uptimeMillis()
    if (!force && type == ScrollEventType.SCROLL && now - lastScrollEventTimeMs < scrollEventThrottleMs) {
      return
    }
    lastScrollEventTimeMs = now
    val reactContext = context as? ReactContext ?: return
    val dispatcher = UIManagerHelper.getEventDispatcherForReactTag(reactContext, id) ?: return
    val surfaceId = UIManagerHelper.getSurfaceId(this)
    val totalHeight = computeTotalEstimatedContentHeight()
    val event =
        ScrollEvent.obtain(
            surfaceId,
            id,
            type,
            0f,
            cumulativeScrollY.toFloat(),
            0f,
            lastVelocityY / 1000f,
            width,
            totalHeight,
            width,
            height,
        )
    if (type == ScrollEventType.SCROLL && dispatcher is FabricEventDispatcher) {
      val jsThrottle = max(scrollEventThrottleMs, JS_SCROLL_MIN_INTERVAL_MS)
      val shouldNotifyJs =
          hasJsScrollListener && (force || now - lastJsScrollEventTimeMs >= jsThrottle)
      if (shouldNotifyJs) {
        lastJsScrollEventTimeMs = now
        dispatcher.dispatchEvent(event)
      } else {
        dispatcher.dispatchEventToNativeListenersOnly(event)
      }
    } else {
      dispatcher.dispatchEvent(event)
    }
  }

  // Native Android vertical scrollbar integration.
  override fun computeVerticalScrollRange(): Int = computeTotalEstimatedContentHeight()

  override fun computeVerticalScrollOffset(): Int =
      cumulativeScrollY.roundToInt().coerceIn(0, max(0, computeVerticalScrollRange() - height))

  override fun computeVerticalScrollExtent(): Int = height

  override fun drawChild(canvas: Canvas, child: View, drawingTime: Long): Boolean {
    if (child is ReactFastListSlotView && !child.isSlotVisible) {
      return false
    }
    return super.drawChild(canvas, child, drawingTime)
  }

  override fun draw(canvas: Canvas) {
    super.draw(canvas)
    var needsInvalidate = false
    if (!topGlow.isFinished) {
      val restore = canvas.save()
      topGlow.setSize(width, height)
      if (topGlow.draw(canvas)) {
        needsInvalidate = true
      }
      canvas.restoreToCount(restore)
    }
    if (!bottomGlow.isFinished) {
      val restore = canvas.save()
      canvas.translate(-width.toFloat(), height.toFloat())
      canvas.rotate(180f, width.toFloat(), 0f)
      bottomGlow.setSize(width, height)
      if (bottomGlow.draw(canvas)) {
        needsInvalidate = true
      }
      canvas.restoreToCount(restore)
    }
    if (needsInvalidate) {
      postInvalidateOnAnimation()
    }
  }

  private class BindSlotsEvent(
      surfaceId: Int,
      viewTag: Int,
      private val packedAssignments: List<Long>,
      private val visibleFirst: Int,
      private val visibleLast: Int,
      private val synchronous: Boolean,
  ) : Event<BindSlotsEvent>(surfaceId, viewTag) {
    override fun getEventName(): String = "topBindSlots"

    override fun canCoalesce(): Boolean = false

    override fun experimental_isSynchronous(): Boolean = synchronous

    override fun getEventData(): WritableMap {
      val slotIndices = Arguments.createArray()
      val itemIndices = Arguments.createArray()
      for (i in packedAssignments.indices) {
        val packed = packedAssignments[i]
        slotIndices.pushInt((packed ushr 32).toInt())
        itemIndices.pushInt((packed and 0xFFFFFFFFL).toInt())
      }
      val map = Arguments.createMap()
      map.putArray("slotIndices", slotIndices)
      map.putArray("itemIndices", itemIndices)
      map.putInt("visibleFirst", visibleFirst)
      map.putInt("visibleLast", visibleLast)
      map.putBoolean("synchronous", synchronous)
      return map
    }
  }

  private companion object {
    private const val INVALID_INDEX = -1
    private const val INVALID_TYPE = -1
    private const val INVALID_HEIGHT = -1
    private const val DEFAULT_POOL_SIZE = 44
    private const val MIN_ESTIMATE_PX = 60
    private const val MAX_ESTIMATE_PX = 1400
    private const val PREFETCH_AHEAD = 18
    private const val PREFETCH_AHEAD_FAST = 28
    private const val KEEP_BEHIND = 6
    private const val KEEP_BEHIND_FAST = 5
    private const val FAST_FLING_VELOCITY_PX_S = 2200f
    private const val BLUR_FLING_VELOCITY_PX_S = 5000f
    private const val MAX_SYNC_BIND_BUDGET_NS = 10_000_000L
    private const val PREFETCH_BATCH_SIZE = 1
    private const val MAX_PENDING_ASYNC_BINDS = 2
    private const val OFFSCREEN_TRANSLATION_Y = -100000f
    private const val SCROLLBAR_AWAKEN_INTERVAL_MS = 120L
    private const val JS_SCROLL_MIN_INTERVAL_MS = 32

    // RecyclerView's quintic ease-out fling interpolator.
    private val QUINTIC_INTERPOLATOR = Interpolator { t ->
      val f = t - 1.0f
      f * f * f * f * f + 1.0f
    }

    private fun packAssignment(slotIndex: Int, itemIndex: Int): Long =
        (slotIndex.toLong() shl 32) or (itemIndex.toLong() and 0xFFFFFFFFL)
  }
}
