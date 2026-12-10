/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.fastlist

import android.content.Context
import android.os.Build
import android.view.View
import com.facebook.react.views.view.ReactViewGroup

/**
 * A recycled item slot managed by [ReactFastListView].
 *
 * Fabric lays out each slot independently at (0, 0, listWidth, itemHeight) using absolute
 * positioning, while [ReactFastListView] positions visible slots on the GPU via [translationY] and
 * skips drawing offscreen slots.
 */
public class ReactFastListSlotView(context: Context) : ReactViewGroup(context) {
  internal var slotIndex: Int = UNSET_SLOT_INDEX
  internal var itemIndex: Int = INVALID_ITEM_INDEX
  internal var measuredSlotHeight: Int = UNMEASURED_HEIGHT
  internal var isSlotVisible: Boolean = false
  internal var hasPendingOffscreenInvalidation: Boolean = false

  init {
    translationY = OFFSCREEN_TRANSLATION_Y
  }

  override fun onDescendantInvalidated(child: View, target: View) {
    if (!isSlotVisible) {
      // Do not propagate invalidations from offscreen prefetched slots up to ReactFastListView /
      // ViewRootImpl; mark pending so we invalidate once when this slot actually enters the
      // viewport. This decouples offscreen mount frames from Record View#draw() spikes.
      hasPendingOffscreenInvalidation = true
      return
    }
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
      super.onDescendantInvalidated(child, target)
    }
  }

  internal fun flushOffscreenInvalidationIfNeeded() {
    if (hasPendingOffscreenInvalidation) {
      hasPendingOffscreenInvalidation = false
      invalidate()
    }
  }

  override fun onLayout(changed: Boolean, left: Int, top: Int, right: Int, bottom: Int) {
    super.onLayout(changed, left, top, right, bottom)
    val newHeight = bottom - top
    if (newHeight != measuredSlotHeight || changed) {
      measuredSlotHeight = newHeight
      (parent as? ReactFastListView)?.onSlotMeasured(this, slotIndex, itemIndex, newHeight)
    }
  }

  override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
    super.onSizeChanged(w, h, oldw, oldh)
    if (h != measuredSlotHeight) {
      measuredSlotHeight = h
      (parent as? ReactFastListView)?.onSlotMeasured(this, slotIndex, itemIndex, h)
    }
  }

  internal fun notifyBindingUpdated() {
    (parent as? ReactFastListView)?.onSlotBindingUpdated(this, slotIndex, itemIndex)
  }

  override fun recycleView() {
    super.recycleView()
    slotIndex = UNSET_SLOT_INDEX
    itemIndex = INVALID_ITEM_INDEX
    measuredSlotHeight = UNMEASURED_HEIGHT
    isSlotVisible = false
    hasPendingOffscreenInvalidation = false
    translationY = OFFSCREEN_TRANSLATION_Y
    visibility = VISIBLE
  }

  public companion object {
    public const val UNSET_SLOT_INDEX: Int = -99
    public const val INVALID_ITEM_INDEX: Int = -1
    public const val INVALID_INDEX: Int = -1
    public const val UNMEASURED_HEIGHT: Int = -1
    public const val HEADER_SLOT_INDEX: Int = -1
    public const val FOOTER_SLOT_INDEX: Int = -2
    private const val OFFSCREEN_TRANSLATION_Y: Float = -100000f
  }
}
