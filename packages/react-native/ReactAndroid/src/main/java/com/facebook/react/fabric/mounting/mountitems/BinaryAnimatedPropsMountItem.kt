/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.fabric.mounting.mountitems

import com.facebook.react.bridge.ReadableMap
import com.facebook.react.fabric.mounting.MountItemDispatcher
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.uimanager.BinaryProps

internal class BinaryAnimatedPropsMountItem
@JvmOverloads
constructor(
    private val records: IntArray,
    private val rawProps: Array<Any?>,
    private val dispatcher: MountItemDispatcher,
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
        if (props != null) {
          if (!mountingManager.updateAnimatedPropsSynchronously(tag, props)) {
            dispatcher.addMountItem(SynchronousMountItem(tag, props))
          }
        } else if (
            !mountingManager.updateAnimatedPropsFromBinarySynchronously(tag, records, start, i)
        ) {
          dispatcher.addMountItem(
              SynchronousMountItem(tag, BinaryProps.decode(records, start, i, ""))
          )
        }
      } catch (ex: Exception) {
        // Match SynchronousMountItem's handling of view-manager failures.
      }
    }
  }

  override fun getSurfaceId(): Int = -1
}
