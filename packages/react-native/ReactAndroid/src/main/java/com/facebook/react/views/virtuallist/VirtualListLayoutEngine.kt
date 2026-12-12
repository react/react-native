/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.virtuallist

import com.facebook.jni.HybridData
import com.facebook.proguard.annotations.DoNotStrip
import com.facebook.react.fabric.FabricSoLoader

/**
 * Thin JNI wrapper around the shared C++ `VirtualListLayoutEngine`. All anchor-relative math,
 * viewport fill, and slot recycling live in C++ so Android and iOS stay in lockstep.
 */
@DoNotStrip
internal class VirtualListLayoutEngine {
  @DoNotStrip private val mHybridData: HybridData = initHybrid()

  external fun setItemCount(count: Int)

  external fun setItemKeys(keys: Array<String>?)

  external fun setItemTypes(types: IntArray?)

  external fun setStickyHeaderIndices(indices: IntArray?)

  external fun setSlotCount(count: Int)

  external fun setViewportHeight(height: Double)

  external fun setEstimatedItemHeight(height: Double)

  external fun setPrefetchDistance(distance: Double)

  external fun setContentInsets(top: Double, bottom: Double)

  external fun setScrollVelocity(velocityPerSec: Double)

  external fun onSlotBound(slotIndex: Int, boundItemIndex: Int)

  external fun recordMeasuredHeight(itemIndex: Int, height: Double): Boolean

  external fun scrollBy(deltaY: Double): Double

  external fun scrollToIndex(index: Int, viewPosition: Double, viewOffset: Double)

  external fun scrollToOffset(offset: Double)

  external fun computeLayout(
      outPlacements: IntArray,
      outBinds: IntArray,
      outMeta: DoubleArray,
  ): Long

  private companion object {
    init {
      FabricSoLoader.staticInit()
    }

    @JvmStatic private external fun initHybrid(): HybridData
  }
}
