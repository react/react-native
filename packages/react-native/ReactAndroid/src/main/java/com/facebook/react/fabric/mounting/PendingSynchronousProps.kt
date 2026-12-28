/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.fabric.mounting

import android.view.View
import androidx.annotation.UiThread
import androidx.collection.SparseArrayCompat
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.fabric.mounting.mountitems.MountItem
import com.facebook.react.fabric.mounting.mountitems.SynchronousMountItem

/**
 * Synchronous props updates for views that don't exist yet. Updates for the same view merge into
 * one map: a newer value wins, and a newer null resets the prop. Applying the merged map once gives
 * the same result as applying the updates in order.
 */
internal class PendingSynchronousProps(private val mountItemDispatcher: MountItemDispatcher) {
  private val pendingByTag = SparseArrayCompat<Pending>()

  /** Returns true if props are pending for the view. */
  @UiThread fun hasPending(reactTag: Int): Boolean = pendingByTag.containsKey(reactTag)

  /**
   * Keeps [props] until the view mounts, and queues a mount item behind the pending mount items
   * that applies everything pending for the view. Only the item queued for the newest update
   * applies them, so they also wait for mount items queued after an earlier update, such as the one
   * that creates the view.
   */
  @UiThread
  fun add(reactTag: Int, props: ReadableMap) {
    val applyItem = ApplyPendingPropsMountItem(reactTag)
    val pending = pendingByTag[reactTag]
    if (pending == null) {
      pendingByTag.put(reactTag, Pending(JavaOnlyMap.deepClone(props), applyItem))
    } else {
      pending.props.merge(JavaOnlyMap.deepClone(props))
      pending.applyItem = applyItem
    }
    mountItemDispatcher.addMountItem(applyItem)
  }

  /** Returns the props pending for the view with [props] merged over them, and clears them. */
  @UiThread
  fun takeMergedWith(reactTag: Int, props: ReadableMap): ReadableMap {
    val pending = pendingByTag[reactTag] ?: return props
    pendingByTag.remove(reactTag)
    pending.props.merge(JavaOnlyMap.deepClone(props))
    return pending.props
  }

  private class Pending(val props: JavaOnlyMap, var applyItem: MountItem)

  private inner class ApplyPendingPropsMountItem(private val reactTag: Int) : MountItem {
    override fun execute(mountingManager: MountingManager) {
      // Nothing to do if an update applied directly already took the props, or if a newer update
      // queued a later item. If the view still doesn't exist, the props are dropped.
      val pending = pendingByTag[reactTag]
      if (pending == null || pending.applyItem !== this) {
        return
      }
      pendingByTag.remove(reactTag)
      SynchronousMountItem(reactTag, pending.props).execute(mountingManager)
    }

    override fun getSurfaceId(): Int = View.NO_ID

    override fun toString(): String = "SYNC UPDATE PENDING PROPS [$reactTag]"
  }
}
