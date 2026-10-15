/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.fabric.mounting.mountitems

import com.facebook.common.logging.FLog
import com.facebook.react.fabric.FabricUIManager
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.fabric.mounting.mountitems.FabricNameComponentMapping.getFabricComponentName
import com.facebook.react.uimanager.StateWrapper

/**
 * [PreAllocateViewMountItem] for the views of one surface with binary props, see
 * [com.facebook.react.uimanager.BinaryProps]. [buffer] holds per view its tag, isLayoutable, the
 * index of its component name in [objects], the number of its record ints and the records.
 * [objects] holds [namesCount] component names, then one state per view.
 */
internal class PreAllocateViewsFromBinaryMountItem(
    private val surfaceId: Int,
    private val buffer: IntArray,
    private val objects: Array<Any?>,
    private val namesCount: Int,
) : MountItem {
  override fun getSurfaceId(): Int = surfaceId

  private var nextView = 0
  private var nextState = namesCount

  override fun execute(mountingManager: MountingManager) {
    while (preallocateNextView(mountingManager)) {}
  }

  /**
   * Preallocates the next view, so that the pre-mount budget is checked between views as for
   * [PreAllocateViewMountItem]s. Returns whether views remain.
   */
  fun preallocateNextView(mountingManager: MountingManager): Boolean {
    if (nextView == buffer.size) {
      return false
    }
    val surfaceMountingManager = mountingManager.getSurfaceManager(surfaceId)
    if (surfaceMountingManager == null) {
      FLog.e(
          FabricUIManager.TAG,
          "Skipping View PreAllocation; no SurfaceMountingManager found for [$surfaceId]",
      )
      nextView = buffer.size
      return false
    }
    val i = nextView
    val recordsEnd = i + 4 + buffer[i + 3]
    surfaceMountingManager.preallocateViewFromBinary(
        getFabricComponentName(objects[buffer[i + 2]] as String),
        buffer[i],
        buffer,
        i + 4,
        recordsEnd,
        objects[nextState++] as StateWrapper?,
        buffer[i + 1] == 1,
    )
    nextView = recordsEnd
    return nextView < buffer.size
  }

  override fun toString(): String =
      "PreAllocateViewsFromBinaryMountItem - surfaceId: $surfaceId views: ${objects.size - namesCount}"
}
