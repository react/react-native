/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.fabric.mounting.mountitems

import com.facebook.react.bridge.ReadableMap
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.fabric.mounting.PendingSynchronousProps
import com.facebook.react.uimanager.BinaryProps

internal class BinaryAnimatedPropsMountItem
@JvmOverloads
constructor(
    private val records: IntArray,
    private val rawProps: Array<Any?>,
    private val pendingProps: PendingSynchronousProps,
    private val size: Int = records.size,
) : MountItem {
  override fun execute(mountingManager: MountingManager) {
    var i = 0
    var rawIndex = 0
    while (i < size) {
      val tag = records[i++]
      val size = records[i++]
      val start = i
      val props = if (size < 0) rawProps[rawIndex++] as ReadableMap else null
      if (size >= 0) i += size
      try {
        val pending = pendingProps.hasPending(tag)
        if (props != null || pending) {
          val update = props ?: BinaryProps.decode(records, start, i, "")
          val effectiveProps =
              if (pending && mountingManager.getViewExists(tag)) {
                pendingProps.takeMergedWith(tag, update)
              } else {
                update
              }
          if (!mountingManager.updateAnimatedPropsSynchronously(tag, effectiveProps)) {
            pendingProps.add(tag, update)
          }
        } else if (
            !mountingManager.updateAnimatedPropsFromBinarySynchronously(tag, records, start, i)
        ) {
          pendingProps.add(tag, BinaryProps.decode(records, start, i, ""))
        }
      } catch (ex: Exception) {
        // Match SynchronousMountItem's handling of view-manager failures.
      }
    }
  }

  override fun getSurfaceId(): Int = -1
}
