/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.fabric.mounting.mountitems

import com.facebook.react.fabric.mounting.MountingManager

/** Stops re-applying [propNames] from earlier synchronous updates, without changing the view. */
internal class ClearSynchronousMountPropsOverrideMountItem(
    private val surfaceId: Int,
    private val reactTag: Int,
    private val propNames: Array<String>,
) : MountItem {

  override fun execute(mountingManager: MountingManager) {
    mountingManager.clearSynchronousMountPropsOverride(reactTag, propNames)
  }

  override fun getSurfaceId(): Int = surfaceId

  override fun toString(): String =
      "CLEAR_SYNCHRONOUS_MOUNT_PROPS_OVERRIDE [$reactTag] - ${propNames.joinToString()}"
}
