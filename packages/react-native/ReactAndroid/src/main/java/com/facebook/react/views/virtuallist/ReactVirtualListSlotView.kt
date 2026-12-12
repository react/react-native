/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.virtuallist

import android.content.Context
import com.facebook.react.bridge.WritableNativeMap
import com.facebook.react.uimanager.StateWrapper
import com.facebook.react.views.view.ReactViewGroup
import kotlin.math.abs

/** Lightweight recycled slot container inside [ReactVirtualListView]. */
internal class ReactVirtualListSlotView(context: Context) : ReactViewGroup(context) {
  var slotIndex: Int = -1
  var boundItemIndex: Int = -1
  var horizontal: Boolean = false
  var stateWrapper: StateWrapper? = null
  var measuredItemSize: Int = UNMEASURED_SIZE
    private set

  private var desiredViewportPos: Float = Float.NaN
  private var lastStateOffsetXDp: Float = Float.NaN
  private var lastStateOffsetYDp: Float = Float.NaN
  private var isStickySlot: Boolean = false

  override fun onLayout(changed: Boolean, left: Int, top: Int, right: Int, bottom: Int) {
    super.onLayout(changed, left, top, right, bottom)
    if (!desiredViewportPos.isNaN()) {
      if (horizontal) {
        translationX = desiredViewportPos - left
        translationY = 0f
      } else {
        translationX = 0f
        translationY = desiredViewportPos - top
      }
    }
    val newSize = if (horizontal) right - left else bottom - top
    if (newSize != measuredItemSize) {
      measuredItemSize = newSize
      (parent as? ReactVirtualListView)?.onSlotSizeMeasured(this, newSize)
    }
  }

  internal fun setDesiredViewportPos(posPx: Float, isHorizontal: Boolean) {
    if (horizontal == isHorizontal && desiredViewportPos == posPx) {
      return
    }
    horizontal = isHorizontal
    desiredViewportPos = posPx
    if (isHorizontal) {
      val tx = posPx - left
      if (translationX != tx) {
        translationX = tx
      }
      if (translationY != 0f) {
        translationY = 0f
      }
    } else {
      if (translationX != 0f) {
        translationX = 0f
      }
      val ty = posPx - top
      if (translationY != ty) {
        translationY = ty
      }
    }
  }

  internal fun setSticky(sticky: Boolean) {
    if (isStickySlot != sticky) {
      isStickySlot = sticky
      translationZ = if (sticky) STICKY_TRANSLATION_Z else 0f
    }
  }

  internal fun updateShadowStateOffsetDp(offsetXDp: Float, offsetYDp: Float) {
    val wrapper = stateWrapper ?: return
    val xSame = !lastStateOffsetXDp.isNaN() && abs(offsetXDp - lastStateOffsetXDp) < 0.5f
    val ySame = !lastStateOffsetYDp.isNaN() && abs(offsetYDp - lastStateOffsetYDp) < 0.5f
    if (xSame && ySame) {
      return
    }
    lastStateOffsetXDp = offsetXDp
    lastStateOffsetYDp = offsetYDp
    val stateData = WritableNativeMap()
    stateData.putDouble("offsetX", offsetXDp.toDouble())
    stateData.putDouble("offsetY", offsetYDp.toDouble())
    wrapper.updateState(stateData)
  }

  internal fun resetMeasuredSize() {
    measuredItemSize = UNMEASURED_SIZE
  }

  /**
   * When a recycled slot is rebound to a new item whose measured size matches
   * the previous item's size, Fabric skips `UPDATE_LAYOUT` (and Android skips
   * `onLayout`), leaving [measuredItemSize] at [UNMEASURED_SIZE]. Adopt the
   * view's existing laid-out size once the mount transaction completes so the
   * engine never falls back to `estimatedItemHeight` and leaves a blank gap.
   */
  internal fun adoptCurrentLayoutSizeIfUnmeasured(): Int {
    if (measuredItemSize != UNMEASURED_SIZE) {
      return UNMEASURED_SIZE
    }
    val existing = if (horizontal) width else height
    if (existing > 0) {
      measuredItemSize = existing
      return existing
    }
    return UNMEASURED_SIZE
  }

  internal fun notifyBindingUpdated() {
    (parent as? ReactVirtualListView)?.onSlotBound(this)
  }

  companion object {
    const val UNMEASURED_SIZE: Int = -1
    private const val STICKY_TRANSLATION_Z: Float = 8f
  }
}
