/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.virtuallist

import android.content.Context
import com.facebook.react.views.view.ReactViewGroup

/** Lightweight recycled slot container inside [ReactVirtualListView]. */
internal class ReactVirtualListSlotView(context: Context) : ReactViewGroup(context) {
  var slotIndex: Int = -1
  var boundItemIndex: Int = -1
  var measuredItemHeight: Int = UNMEASURED_HEIGHT
    private set

  override fun onLayout(changed: Boolean, left: Int, top: Int, right: Int, bottom: Int) {
    super.onLayout(changed, left, top, right, bottom)
    val newHeight = bottom - top
    if (newHeight != measuredItemHeight) {
      measuredItemHeight = newHeight
      (parent as? ReactVirtualListView)?.onSlotHeightMeasured(this, newHeight)
    }
  }

  internal fun resetMeasuredHeight() {
    measuredItemHeight = UNMEASURED_HEIGHT
  }

  internal fun notifyBindingUpdated() {
    (parent as? ReactVirtualListView)?.onSlotBound(this)
  }

  companion object {
    const val UNMEASURED_HEIGHT: Int = -1
  }
}
