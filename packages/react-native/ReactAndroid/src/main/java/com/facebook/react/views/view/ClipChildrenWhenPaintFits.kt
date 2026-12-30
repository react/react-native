/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.view

import android.view.View
import android.view.ViewGroup
import android.view.ViewParent
import com.facebook.react.R
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.uimanager.ReactOverflowView
import com.facebook.react.uimanager.ReactRoot
import com.facebook.react.uimanager.ViewProps
import java.util.WeakHashMap

/**
 * Lets a [ReactViewGroup] or the root view clip its children when each of them paints inside its
 * own bounds.
 *
 * A ViewGroup with `clipChildren = false`, which React Native sets by default, makes Android treat
 * a change to any child as damage to the whole window, so the whole window is drawn again. With
 * `clipChildren = true`, Android clips each child to the child's own bounds, and only the changed
 * area is drawn again. That is safe only when every child paints inside its bounds, which Fabric
 * computes in `LayoutMetrics::paintsWithinBounds` and sends with the overflow inset.
 *
 * Each such parent counts the children that may paint outside their bounds, and clips its children
 * while the count is 0. A child may paint outside its bounds when Fabric did not say it does not
 * (including views Fabric does not know), or when a native animation transforms one of its
 * descendants, which can move the descendant outside the child without the shadow tree knowing.
 */
internal object ClipChildrenWhenPaintFits {

  /** A view that can find out by itself that it paints outside its own bounds. */
  interface ReportsPaintOutsideOwnBounds {
    /** Calls [setPaintsOutsideOwnBounds] with what the view paints now. */
    fun updatePaintsOutsideOwnBounds()
  }

  /** Whether a parent counts [view], which is only done with the feature flag on. */
  @JvmStatic
  fun isCounted(view: View): Boolean = view.getTag(R.id.counted_as_painting_outside_bounds) != null

  @JvmStatic
  fun isEnabled(): Boolean = ReactNativeFeatureFlags.enableClipChildrenWhenPaintFitsAndroid()

  /**
   * Whether [parent] clips its children with this. Subclasses of [ReactViewGroup] may set
   * `clipChildren` themselves, so only the class itself does.
   */
  @JvmStatic
  fun isEnabled(parent: ReactViewGroup): Boolean =
      parent.javaClass == ReactViewGroup::class.java && isEnabled()

  /** Called with Fabric's `paintsWithinBounds` for [view]. */
  @JvmStatic
  fun setPaintsWithinBounds(view: View, paintsWithinBounds: Boolean) {
    if (view.getTag(R.id.paints_within_bounds) == paintsWithinBounds) {
      return
    }
    view.setTag(R.id.paints_within_bounds, paintsWithinBounds)
    onMayPaintOutsideBoundsChanged(view)
  }

  /**
   * Called by a view that knows its content reaches outside its bounds, which Fabric could not tell
   * from the shadow tree.
   */
  @JvmStatic
  fun setPaintsOutsideOwnBounds(view: View, paintsOutside: Boolean) {
    val tag = if (paintsOutside) true else null
    if (view.getTag(R.id.paints_outside_own_bounds) == tag) {
      return
    }
    view.setTag(R.id.paints_outside_own_bounds, tag)
    onMayPaintOutsideBoundsChanged(view)
  }

  /** Called when a native animation sets the transform of [view]. */
  @JvmStatic
  fun onNativeTransform(view: View) {
    if (view.getTag(R.id.native_transform_applied) == true) {
      return
    }
    view.setTag(R.id.native_transform_applied, true)
    // The view's own content moves with it, so its parent can still clip it; but it may now
    // paint outside its parent, and so on up.
    markContainsNativeTransform(view.parent)
  }

  /** Called when a view is deleted, before its view manager may recycle it. */
  @JvmStatic
  fun onViewDropped(view: View) {
    view.setTag(R.id.paints_within_bounds, null)
    view.setTag(R.id.paints_outside_own_bounds, null)
    view.setTag(R.id.native_transform_applied, null)
    view.setTag(R.id.contains_native_transform, null)
    view.setTag(R.id.clips_native_transform, null)
  }

  /**
   * Called when the `overflow` of [view] changes. A view that stopped a native transform from
   * reaching its ancestors because it clipped its content passes it on once it no longer clips.
   */
  @JvmStatic
  fun onOverflowChanged(view: ViewGroup) {
    if (view.getTag(R.id.clips_native_transform) != true || clipsItsContent(view)) {
      return
    }
    view.setTag(R.id.clips_native_transform, null)
    markContainsNativeTransform(view)
  }

  @JvmStatic
  fun onViewAdded(parent: ViewGroup, child: View) {
    // Counted as painting inside until found otherwise, which also lets the child report itself.
    child.setTag(R.id.counted_as_painting_outside_bounds, false)
    (child as? ReportsPaintOutsideOwnBounds)?.updatePaintsOutsideOwnBounds()
    if (child.getTag(R.id.counted_as_painting_outside_bounds) == false) {
      if (mayPaintOutsideBounds(child)) {
        child.setTag(R.id.counted_as_painting_outside_bounds, true)
        addToCount(parent, 1)
      } else {
        updateClipChildren(parent)
      }
    }
    if (
        child.getTag(R.id.native_transform_applied) == true ||
            child.getTag(R.id.contains_native_transform) == true
    ) {
      markContainsNativeTransform(parent)
    }
  }

  @JvmStatic
  fun onViewRemoved(parent: ViewGroup, child: View) {
    if (child.getTag(R.id.counted_as_painting_outside_bounds) == true) {
      addToCount(parent, -1)
    }
    child.setTag(R.id.counted_as_painting_outside_bounds, null)
  }

  /** Called when [parent] is reset for reuse, after its children are removed. */
  @JvmStatic
  fun onParentReset(parent: ViewGroup) {
    parent.setTag(R.id.children_painting_outside_bounds_count, null)
    parent.clipChildren = false
  }

  private fun addToCount(parent: ViewGroup, delta: Int) {
    val count =
        maxOf(0, (parent.getTag(R.id.children_painting_outside_bounds_count) as? Int ?: 0) + delta)
    parent.setTag(R.id.children_painting_outside_bounds_count, count)
    updateClipChildren(parent)
  }

  private var batchDepth = 0
  private val parentsToUpdate = ArrayList<ViewGroup>()

  /**
   * Defers changes to `clipChildren` until [endBatch], as each change goes over all the children of
   * the parent, and a child is often counted before Fabric describes it in the same batch.
   */
  @JvmStatic
  fun beginBatch() {
    batchDepth++
  }

  @JvmStatic
  fun endBatch() {
    batchDepth--
    if (batchDepth > 0) {
      return
    }
    for (parent in parentsToUpdate) {
      parent.setTag(R.id.clip_children_update_pending, null)
      applyClipChildren(parent)
    }
    parentsToUpdate.clear()
  }

  private fun updateClipChildren(parent: ViewGroup) {
    if (batchDepth == 0) {
      applyClipChildren(parent)
    } else if (parent.getTag(R.id.clip_children_update_pending) != true) {
      parent.setTag(R.id.clip_children_update_pending, true)
      parentsToUpdate.add(parent)
    }
  }

  private fun applyClipChildren(parent: ViewGroup) {
    val count = parent.getTag(R.id.children_painting_outside_bounds_count) as? Int ?: 0
    if (count == 0) {
      parentsWithChildrenInside[parent] = true
    } else {
      parentsWithChildrenInside.remove(parent)
    }
    val clipChildren = count == 0 && !isLayoutAnimationRunning
    if (parent.clipChildren != clipChildren) {
      parent.clipChildren = clipChildren
    }
  }

  // A layout animation moves views between the layouts that `paintsWithinBounds` describes, so
  // clipping is suspended while one runs.
  private var isLayoutAnimationRunning = false
  private val parentsWithChildrenInside = WeakHashMap<ViewGroup, Boolean>()

  @JvmStatic
  fun onLayoutAnimationStarted() {
    if (isLayoutAnimationRunning) {
      return
    }
    isLayoutAnimationRunning = true
    for (parent in parentsWithChildrenInside.keys.toList()) {
      parent.clipChildren = false
    }
  }

  @JvmStatic
  fun onAllLayoutAnimationsComplete() {
    if (!isLayoutAnimationRunning) {
      return
    }
    isLayoutAnimationRunning = false
    for (parent in parentsWithChildrenInside.keys.toList()) {
      applyClipChildren(parent)
    }
  }

  private fun mayPaintOutsideBounds(view: View): Boolean =
      view.getTag(R.id.paints_within_bounds) != true ||
          view.getTag(R.id.paints_outside_own_bounds) == true ||
          view.getTag(R.id.contains_native_transform) == true

  private fun onMayPaintOutsideBoundsChanged(child: View) {
    val parent = child.parent as? ViewGroup ?: return
    // Only children counted by one of the parents above have the tag.
    val counted = child.getTag(R.id.counted_as_painting_outside_bounds) as? Boolean ?: return
    val mayPaintOutside = mayPaintOutsideBounds(child)
    if (counted == mayPaintOutside) {
      return
    }
    child.setTag(R.id.counted_as_painting_outside_bounds, mayPaintOutside)
    addToCount(parent, if (mayPaintOutside) 1 else -1)
  }

  private fun clipsItsContent(view: View): Boolean =
      view is ReactOverflowView && view.overflow.let { it != null && it != ViewProps.VISIBLE }

  private fun markContainsNativeTransform(start: ViewParent?) {
    var current = start
    while (current is View && current !is ReactRoot) {
      if (current.getTag(R.id.contains_native_transform) == true) {
        return
      }
      // A view that clips its content keeps the transformed view inside its bounds, until its
      // overflow changes, see onOverflowChanged.
      if (clipsItsContent(current)) {
        current.setTag(R.id.clips_native_transform, true)
        return
      }
      current.setTag(R.id.contains_native_transform, true)
      onMayPaintOutsideBoundsChanged(current)
      current = current.parent
    }
  }
}
