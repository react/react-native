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
  init {
    require(size in 0..records.size) { "Invalid binary animation used length" }
  }

  override fun execute(mountingManager: MountingManager) {
    var i = 0
    var rawIndex = 0
    while (i < size) {
      require(size - i >= 2) { "Truncated binary animation view header" }
      val tag = records[i++]
      val length = records[i++]
      require(length >= -1 && (length < 0 || length <= size - i)) {
        "Invalid binary animation view length"
      }
      val start = i
      val props =
          if (length < 0)
              requireNotNull(rawProps.getOrNull(rawIndex++) as? ReadableMap) {
                "Missing binary animation map"
              }
          else null
      if (length >= 0) i += length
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
