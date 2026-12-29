/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.view

import android.app.Activity
import android.content.Context
import android.graphics.BlendMode
import android.graphics.Canvas
import android.graphics.Paint
import android.view.InputDevice
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.accessibility.AccessibilityEvent
import android.widget.FrameLayout
import com.facebook.react.R
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.HasElevatedDescendantCache
import com.facebook.react.uimanager.PointerEvents
import com.facebook.react.uimanager.ReactStylesDiffMap
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)
class ReactViewGroupTest {

  private lateinit var context: Context

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    context = Robolectric.buildActivity(Activity::class.java).create().get()
  }

  @After
  fun tearDown() {
    @Suppress("DEPRECATION")
    com.facebook.react.config.ReactFeatureFlags.dispatchPointerEvents = false
  }

  @Test
  fun `backfaceVisibility - removing it shows a view that is turned away`() {
    val manager = ReactViewManager()
    val view = ReactViewGroup(context)
    view.rotationY = 180f
    manager.updateProperties(
        view,
        ReactStylesDiffMap(JavaOnlyMap.of("backfaceVisibility", "hidden")),
    )
    assertThat(view.alpha).isEqualTo(0f)

    manager.updateProperties(view, ReactStylesDiffMap(JavaOnlyMap.of("backfaceVisibility", null)))

    assertThat(view.alpha).isEqualTo(1f)
  }

  @Test
  fun `backfaceVisibility - auto shows a view that is turned away`() {
    val manager = ReactViewManager()
    val view = ReactViewGroup(context)
    view.rotationY = 180f
    manager.updateProperties(
        view,
        ReactStylesDiffMap(JavaOnlyMap.of("opacity", 0.5, "backfaceVisibility", "hidden")),
    )
    assertThat(view.alpha).isEqualTo(0f)

    // Props diffing sends "auto" for a removed value
    manager.updateProperties(view, ReactStylesDiffMap(JavaOnlyMap.of("backfaceVisibility", "auto")))

    assertThat(view.alpha).isEqualTo(0.5f)
  }

  @Test
  fun `hover with pointer events - sends accessibility hover enter and exit`() {
    enablePointerEvents()
    val rvg = hoverableView()

    assertThat(rvg.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_ENTER, 10f))).isTrue()
    assertThat(rvg.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_MOVE, 20f))).isTrue()
    assertThat(rvg.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_EXIT, 20f))).isTrue()

    assertThat(rvg.sentAccessibilityEvents)
        .containsExactly(
            AccessibilityEvent.TYPE_VIEW_HOVER_ENTER,
            AccessibilityEvent.TYPE_VIEW_HOVER_EXIT,
        )
  }

  @Test
  fun `hover with pointer events - sends hover exit when the pointer moves out of the view`() {
    enablePointerEvents()
    val rvg = hoverableView()

    rvg.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_MOVE, 10f))
    rvg.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_MOVE, 150f))

    assertThat(rvg.sentAccessibilityEvents)
        .containsExactly(
            AccessibilityEvent.TYPE_VIEW_HOVER_ENTER,
            AccessibilityEvent.TYPE_VIEW_HOVER_EXIT,
        )
  }

  @Test
  fun `hover with pointer events - a hovered child attributes the hover to its accessible parent`() {
    enablePointerEvents()
    val parent = hoverableView()
    val overlay = ReactViewGroup(parent.context)
    parent.addView(overlay)
    overlay.layout(0, 0, 100, 100)

    assertThat(overlay.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_ENTER, 10f))).isTrue()

    assertThat(parent.sentAccessibilityEvents)
        .containsExactly(AccessibilityEvent.TYPE_VIEW_HOVER_ENTER)
  }

  @Test
  fun `hover with pointer events - a child with pointerEvents none does not block the parent hover`() {
    enablePointerEvents()
    val parent = hoverableView()
    val overlay = ReactViewGroup(parent.context).apply { pointerEvents = PointerEvents.NONE }
    parent.addView(overlay)
    overlay.layout(0, 0, 100, 100)

    assertThat(
            parent.dispatchGenericMotionEvent(hoverEvent(MotionEvent.ACTION_HOVER_MOVE, 10f)),
        )
        .isTrue()

    assertThat(parent.sentAccessibilityEvents)
        .containsExactly(AccessibilityEvent.TYPE_VIEW_HOVER_ENTER)
  }

  @Test
  fun `hover with pointer events - a child under the pointer keeps the parent hover silent`() {
    enablePointerEvents()
    val parent = hoverableView()
    val label = View(parent.context)
    parent.addView(label)
    label.layout(0, 0, 50, 50)

    parent.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_MOVE, 10f))
    assertThat(parent.sentAccessibilityEvents).isEmpty()

    parent.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_MOVE, 80f))
    assertThat(parent.sentAccessibilityEvents)
        .containsExactly(AccessibilityEvent.TYPE_VIEW_HOVER_ENTER)
  }

  @Test
  fun `hover with pointer events - a view that cannot be a touch target sends no hover events`() {
    enablePointerEvents()
    val rvg = hoverableView()
    rvg.pointerEvents = PointerEvents.BOX_NONE

    assertThat(rvg.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_ENTER, 10f))).isFalse()

    assertThat(rvg.sentAccessibilityEvents).isEmpty()
  }

  @Test
  fun `hover with pointer events - a view with no accessible ancestor sends enter once it becomes accessible`() {
    enablePointerEvents()
    val rvg = AccessibilityEventRecordingViewGroup(context)
    rvg.layout(0, 0, 100, 100)

    rvg.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_MOVE, 10f))
    assertThat(rvg.sentAccessibilityEvents).isEmpty()

    rvg.contentDescription = "Button"
    rvg.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_MOVE, 20f))
    rvg.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_EXIT, 20f))

    assertThat(rvg.sentAccessibilityEvents)
        .containsExactly(
            AccessibilityEvent.TYPE_VIEW_HOVER_ENTER,
            AccessibilityEvent.TYPE_VIEW_HOVER_EXIT,
        )
  }

  @Test
  fun `hover with pointer events - hover exit goes to the view that got hover enter`() {
    enablePointerEvents()
    val parent = hoverableView()
    val overlay = AccessibilityEventRecordingViewGroup(parent.context)
    parent.addView(overlay)
    overlay.layout(0, 0, 100, 100)

    overlay.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_MOVE, 10f))
    overlay.contentDescription = "Overlay"
    overlay.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_EXIT, 10f))

    assertThat(parent.sentAccessibilityEvents)
        .containsExactly(
            AccessibilityEvent.TYPE_VIEW_HOVER_ENTER,
            AccessibilityEvent.TYPE_VIEW_HOVER_EXIT,
        )
    assertThat(overlay.sentAccessibilityEvents).isEmpty()
  }

  @Test
  fun `hover with pointer events - recycling a hovered view sends the pending hover exit`() {
    enablePointerEvents()
    val parent = hoverableView()
    val overlay = ReactViewGroup(parent.context)
    parent.addView(overlay)
    overlay.layout(0, 0, 100, 100)

    overlay.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_MOVE, 10f))
    overlay.recycleView()

    assertThat(parent.sentAccessibilityEvents)
        .containsExactly(
            AccessibilityEvent.TYPE_VIEW_HOVER_ENTER,
            AccessibilityEvent.TYPE_VIEW_HOVER_EXIT,
        )
  }

  @Test
  fun `hover with pointer events - detaching a hovered view sends the pending hover exit`() {
    enablePointerEvents()
    val parent = hoverableView()
    val overlay = ReactViewGroup(parent.context)
    parent.addView(overlay)
    overlay.layout(0, 0, 100, 100)

    overlay.onHoverEvent(hoverEvent(MotionEvent.ACTION_HOVER_MOVE, 10f))
    parent.removeView(overlay)

    assertThat(parent.sentAccessibilityEvents)
        .containsExactly(
            AccessibilityEvent.TYPE_VIEW_HOVER_ENTER,
            AccessibilityEvent.TYPE_VIEW_HOVER_EXIT,
        )
  }

  @Test
  fun `View clipping - ensure allChildren properly resizes when adding views in sequence`() {
    val rvg = ReactViewGroup(context)
    rvg.left = 0
    rvg.right = 100
    rvg.top = 0
    rvg.bottom = 100
    FrameLayout(context).addView(rvg)
    rvg.removeClippedSubviews = true
    for (i in 0..20) {
      rvg.addViewWithSubviewClippingEnabled(TestView(context, i * 10), i)
    }
    rvg.updateClippingRect()
    assertThat(rvg.childCount).isEqualTo(10)
  }

  @Test
  fun `View clipping - ensure allChildren properly resizes when adding views out of sequence`() {
    val rvg = ReactViewGroup(context)
    rvg.left = 0
    rvg.right = 100
    rvg.top = 0
    rvg.bottom = 100
    FrameLayout(context).addView(rvg)
    rvg.removeClippedSubviews = true
    for (i in 0..10) {
      rvg.addViewWithSubviewClippingEnabled(TestView(context, i * 10), i)
    }
    repeat(10) { rvg.addViewWithSubviewClippingEnabled(TestView(context, 90), 10) }
    rvg.updateClippingRect()
    assertThat(rvg.childCount).isEqualTo(20)
  }

  @Test
  fun `View clipping - removing a later child while clipping one does not crash`() {
    val rvg = clippingViewGroup()
    val clippedByScroll = TestView(context, 0)
    val removed = TestView(context, 200)
    val visible = TestView(context, 10)
    rvg.addViewWithSubviewClippingEnabled(clippedByScroll, 0)
    rvg.addViewWithSubviewClippingEnabled(removed, 1)
    rvg.addViewWithSubviewClippingEnabled(visible, 2)
    rvg.removeChildWhenDetached(detached = clippedByScroll, toRemove = removed)

    clippedByScroll.offsetTopAndBottom(200)
    rvg.updateClippingRect()

    assertThat(rvg.allChildrenCount).isEqualTo(2)
    assertThat(rvg.childCount).isEqualTo(1)
    assertThat(rvg.getChildAt(0)).isSameAs(visible)
  }

  @Test
  fun `View clipping - removing an earlier child while clipping the last one does not crash`() {
    val rvg = clippingViewGroup()
    val removed = TestView(context, 200)
    val clippedByScroll = TestView(context, 0)
    rvg.addViewWithSubviewClippingEnabled(removed, 0)
    rvg.addViewWithSubviewClippingEnabled(clippedByScroll, 1)
    rvg.removeChildWhenDetached(detached = clippedByScroll, toRemove = removed)

    clippedByScroll.offsetTopAndBottom(200)
    rvg.updateClippingRect()

    assertThat(rvg.allChildrenCount).isEqualTo(1)
    assertThat(rvg.childCount).isEqualTo(0)
  }

  @Test
  fun `mix blend mode - drawing a child reads no sibling's blend mode`() {
    fun blendModeReadsPerChild(childCount: Int): Int {
      val rvg = ReactViewGroup(context)
      val children = List(childCount) { BlendModeReadCountingView(context) }
      children.forEach { rvg.addView(it) }
      rvg.layout(0, 0, 100, 100)
      rvg.draw(Canvas())
      return children.maxOf { it.blendModeReads }
    }

    assertThat(blendModeReadsPerChild(20)).isEqualTo(blendModeReadsPerChild(2))
  }

  @Test
  fun `mix blend mode - a child with a blend mode draws into a layer with that blend mode`() {
    val rvg = ReactViewGroup(context)
    rvg.addView(View(context))
    rvg.addView(View(context).apply { setTag(R.id.mix_blend_mode, BlendMode.MULTIPLY) })
    rvg.addView(View(context))
    rvg.layout(0, 0, 100, 100)
    val canvas = LayerRecordingCanvas()
    rvg.draw(canvas)
    assertThat(canvas.layerBlendModes).containsExactly(null, BlendMode.MULTIPLY)
  }

  @Test
  fun `auto offscreen compositing - true when alpha lt 1 and there is an elevated descendant`() {
    val rvg = ReactViewGroup(context)
    mount(rvg, elevatedChild())
    rvg.alpha = 0.5f
    assertThat(rvg.hasOverlappingRendering()).isTrue()
  }

  @Test
  fun `auto offscreen compositing - true even at alpha 1 so the layer is ready for a later alpha change`() {
    // Returning true at full opacity is what bakes the offscreen decision into the RenderNode, so a
    // later alpha change -- including a native-driver opacity animation -- composites uniformly. No
    // layer is actually allocated until alpha < 1, so this costs nothing while opaque.
    val rvg = ReactViewGroup(context)
    mount(rvg, elevatedChild())
    rvg.alpha = 1f
    assertThat(rvg.hasOverlappingRendering()).isTrue()
  }

  @Test
  fun `auto offscreen compositing - false when there is no elevated descendant`() {
    val rvg = ReactViewGroup(context)
    mount(rvg, View(context))
    rvg.alpha = 0.5f
    assertThat(rvg.hasOverlappingRendering()).isFalse()
  }

  @Test
  fun `auto offscreen compositing - detects a nested elevated descendant`() {
    val rvg = ReactViewGroup(context)
    val inner = ReactViewGroup(context)
    inner.addView(elevatedChild())
    mount(rvg, inner)
    rvg.alpha = 0.5f
    assertThat(rvg.hasOverlappingRendering()).isTrue()
  }

  @Test
  fun `auto offscreen compositing - detects an elevated view inside a non-ReactViewGroup container`() {
    val rvg = ReactViewGroup(context)
    val container = FrameLayout(context)
    container.addView(elevatedChild())
    mount(rvg, container)
    rvg.alpha = 0.5f
    assertThat(rvg.hasOverlappingRendering()).isTrue()
  }

  @Test
  fun `auto offscreen compositing - invalidation bubbles through a non-ReactViewGroup ancestor`() {
    val rvg = ReactViewGroup(context)
    val container = FrameLayout(context)
    val inner = ReactViewGroup(context)
    rvg.addView(container)
    container.addView(inner)
    rvg.alpha = 0.5f
    assertThat(rvg.hasOverlappingRendering()).isFalse()
    // An elevated view mounted deep under a non-RVG container must still invalidate the RVG
    // ancestor.
    inner.addView(elevatedChild())
    HasElevatedDescendantCache.invalidateAncestors(inner)
    assertThat(rvg.hasOverlappingRendering()).isTrue()
  }

  @Test
  fun `auto offscreen compositing - reflects an elevated child added after a prior query`() {
    val rvg = ReactViewGroup(context)
    rvg.alpha = 0.5f
    assertThat(rvg.hasOverlappingRendering()).isFalse()
    mount(rvg, elevatedChild())
    assertThat(rvg.hasOverlappingRendering()).isTrue()
  }

  @Test
  fun `auto offscreen compositing - false once the elevated descendant is removed`() {
    val rvg = ReactViewGroup(context)
    val child = elevatedChild()
    mount(rvg, child)
    rvg.alpha = 0.5f
    assertThat(rvg.hasOverlappingRendering()).isTrue()
    unmount(rvg, child)
    assertThat(rvg.hasOverlappingRendering()).isFalse()
  }

  @Test
  fun `needsOffscreenAlphaCompositing forces overlapping rendering`() {
    val rvg = ReactViewGroup(context)
    rvg.setNeedsOffscreenAlphaCompositing(true)
    assertThat(rvg.hasOverlappingRendering()).isTrue()
  }

  @Test
  fun `auto offscreen compositing - recycling a child invalidates the parent`() {
    val rvg = ReactViewGroup(context)
    val inner = ReactViewGroup(context)
    inner.addView(elevatedChild())
    mount(rvg, inner)
    rvg.alpha = 0.5f
    assertThat(rvg.hasOverlappingRendering()).isTrue()
    inner.recycleView()
    assertThat(rvg.hasOverlappingRendering()).isFalse()
  }

  @Test
  fun `auto offscreen compositing - counts an elevated descendant that is currently clipped out`() {
    val rvg = ReactViewGroup(context)
    rvg.left = 0
    rvg.right = 100
    rvg.top = 0
    rvg.bottom = 100
    FrameLayout(context).addView(rvg)
    rvg.removeClippedSubviews = true
    // Elevated child positioned far below the viewport, so it is clipped out (detached, only in
    // allChildren). The logical scan must still count it.
    val elevated =
        View(context).apply {
          elevation = 10f
          left = 0
          right = 100
          top = 1000
          bottom = 1010
        }
    rvg.addViewWithSubviewClippingEnabled(elevated, 0)
    rvg.updateClippingRect()
    HasElevatedDescendantCache.invalidateAncestors(rvg)
    rvg.alpha = 0.5f
    assertThat(rvg.hasOverlappingRendering()).isTrue()
  }

  @Test
  fun `auto offscreen compositing - invalidateAncestors refreshes an outer ReactViewGroup across a nested one`() {
    val outer = ReactViewGroup(context)
    val inner = ReactViewGroup(context)
    mount(outer, inner)
    assertThat(outer.hasOverlappingRendering()).isFalse()

    // Add deep, then invalidate starting from the inner node: the walk must reach and refresh
    // outer.
    inner.addView(elevatedChild())
    HasElevatedDescendantCache.invalidateAncestors(inner)
    assertThat(outer.hasOverlappingRendering()).isTrue()
  }

  @Test
  fun `auto offscreen compositing - invalidateElevatedDescendantCache reports whether it changed state`() {
    val rvg = ReactViewGroup(context)
    rvg.addView(elevatedChild())
    // Prime the cache.
    assertThat(rvg.hasOverlappingRendering()).isTrue()

    // First invalidation clears a valid cache; the second finds it already stale.
    assertThat(rvg.invalidateElevatedDescendantCache()).isTrue()
    assertThat(rvg.invalidateElevatedDescendantCache()).isFalse()
  }

  @Test
  fun `auto offscreen compositing - invalidateAncestors short-circuits at an already-stale node`() {
    val outer = ReactViewGroup(context)
    val inner = ReactViewGroup(context)
    mount(outer, elevatedChild()) // direct elevated child, scanned first
    mount(outer, inner) // nested ReactViewGroup, scanned second

    // Querying outer returns true from its own elevated child and short-circuits before descending
    // inner, so inner's cache is left stale.
    assertThat(outer.hasOverlappingRendering()).isTrue()

    // Invalidating from inner finds inner already stale and stops there; outer's still-correct
    // cached result must be unaffected.
    HasElevatedDescendantCache.invalidateAncestors(inner)
    assertThat(outer.hasOverlappingRendering()).isTrue()
  }

  @Test
  fun `removing a child from a zero-width view invalidates its ancestors`() {
    val root = attachedInvalidationRecordingRoot()
    val group = laidOutGroupWithChildren(root, 0, 91, 0, 149, childCount = 1)

    group.removeViewAt(0)

    assertThat(root.invalidatedTargets).containsExactly(group)
  }

  @Test
  fun `removing a child from a zero-height view invalidates its ancestors`() {
    val root = attachedInvalidationRecordingRoot()
    val group = laidOutGroupWithChildren(root, 0, 91, 200, 91, childCount = 1)

    group.removeViewAt(0)

    assertThat(root.invalidatedTargets).containsExactly(group)
  }

  @Test
  fun `removing all children from an empty-bounds view invalidates its ancestors once per child`() {
    val root = attachedInvalidationRecordingRoot()
    val group = laidOutGroupWithChildren(root, 0, 91, 0, 149, childCount = 2)

    group.removeAllViews()

    assertThat(root.invalidatedTargets).containsExactly(group, group)
  }

  @Test
  fun `removing a child from a laid-out view adds no ancestor invalidation of its own`() {
    val root = attachedInvalidationRecordingRoot()
    val group = laidOutGroupWithChildren(root, 0, 91, 200, 149, childCount = 1)

    group.removeViewAt(0)

    assertThat(root.invalidatedTargets).isEmpty()
  }

  @Test
  fun `touchDelegateTarget - touches anywhere on the view go to the descendant`() {
    val host = touchDelegateHost(width = 200, height = 50)
    val target = touchRecordingView("input")
    host.addView(ReactViewGroup(context).apply { addView(target) })

    host.setTouchDelegateTargetNativeId("input")

    assertThat(touchDelegateTakes(host, 1f, 1f)).isTrue()
    assertThat(touchDelegateTakes(host, 199f, 49f)).isTrue()
    assertThat(touchDelegateTakes(host, 201f, 25f)).isFalse()
    assertThat(target.touchCount).isEqualTo(2)
  }

  @Test
  fun `touchDelegateTarget - the delegate follows the view's size`() {
    val host = touchDelegateHost(width = 100, height = 50)
    host.addView(touchRecordingView("input"))
    host.setTouchDelegateTargetNativeId("input")

    host.layout(0, 0, 300, 50)

    assertThat(touchDelegateTakes(host, 250f, 25f)).isTrue()
  }

  @Test
  fun `touchDelegateTarget - finds a target mounted after the prop is set`() {
    val host = touchDelegateHost(width = 200, height = 50)
    host.setTouchDelegateTargetNativeId("input")
    assertThat(host.touchDelegate).isNull()

    val target = touchRecordingView("input")
    host.addView(target)

    assertThat(touchDelegateTakes(host, 10f, 10f)).isTrue()
    assertThat(target.touchCount).isEqualTo(1)
  }

  @Test
  fun `touchDelegateTarget - follows a replaced target`() {
    val host = touchDelegateHost(width = 200, height = 50)
    val oldTarget = touchRecordingView("input")
    host.addView(oldTarget)
    host.setTouchDelegateTargetNativeId("input")

    host.removeView(oldTarget)
    val newTarget = touchRecordingView("input")
    host.addView(newTarget)

    assertThat(touchDelegateTakes(host, 10f, 10f)).isTrue()
    assertThat(oldTarget.touchCount).isEqualTo(0)
    assertThat(newTarget.touchCount).isEqualTo(1)
  }

  @Test
  fun `touchDelegateTarget - no delegate without a matching descendant or after it is cleared`() {
    val host = touchDelegateHost(width = 200, height = 50)
    host.addView(touchRecordingView("input"))
    host.setTouchDelegateTargetNativeId("missing")
    assertThat(host.touchDelegate).isNull()

    host.setTouchDelegateTargetNativeId("input")
    assertThat(host.touchDelegate).isNotNull()

    host.setTouchDelegateTargetNativeId("")
    assertThat(host.touchDelegate).isNull()

    host.setTouchDelegateTargetNativeId("input")
    host.setTouchDelegateTargetNativeId(null)
    assertThat(host.touchDelegate).isNull()
  }

  @Test
  fun `touchDelegateTarget - never points at the view itself`() {
    val host = touchDelegateHost(width = 200, height = 50)
    host.setTag(R.id.view_tag_native_id, "input")

    host.setTouchDelegateTargetNativeId("input")

    assertThat(host.touchDelegate).isNull()
  }

  @Test
  fun `touchDelegateTarget - recycling the view clears it`() {
    val host = touchDelegateHost(width = 200, height = 50)
    val target = touchRecordingView("input")
    host.addView(target)
    host.setTouchDelegateTargetNativeId("input")

    host.removeView(target)
    host.recycleView()
    host.addView(target)

    assertThat(host.touchDelegate).isNull()
  }

  private fun touchDelegateHost(width: Int, height: Int): ReactViewGroup =
      ReactViewGroup(context).apply { layout(0, 0, width, height) }

  private fun touchRecordingView(nativeId: String): TouchRecordingView =
      TouchRecordingView(context).apply { setTag(R.id.view_tag_native_id, nativeId) }

  private fun touchDelegateTakes(host: ReactViewGroup, x: Float, y: Float): Boolean {
    val delegate = checkNotNull(host.touchDelegate)
    val down = MotionEvent.obtain(0, 0, MotionEvent.ACTION_DOWN, x, y, 0)
    val up = MotionEvent.obtain(0, 0, MotionEvent.ACTION_UP, x, y, 0)
    try {
      val handled = delegate.onTouchEvent(down)
      delegate.onTouchEvent(up)
      return handled
    } finally {
      down.recycle()
      up.recycle()
    }
  }

  private fun attachedInvalidationRecordingRoot(): DescendantInvalidationRecordingLayout {
    val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    val root = DescendantInvalidationRecordingLayout(activity)
    activity.setContentView(root)
    return root
  }

  private fun laidOutGroupWithChildren(
      root: DescendantInvalidationRecordingLayout,
      left: Int,
      top: Int,
      right: Int,
      bottom: Int,
      childCount: Int,
  ): ReactViewGroup {
    val group = ReactViewGroup(root.context)
    root.addView(group)
    group.layout(left, top, right, bottom)
    repeat(childCount) { group.addView(ReactViewGroup(root.context)) }
    root.invalidatedTargets.clear()
    return group
  }

  // Mirrors the ViewManager mount/unmount hooks: attach/detach the child, then refresh the cache.
  private fun mount(parent: ReactViewGroup, child: View) {
    parent.addView(child)
    HasElevatedDescendantCache.invalidateAncestors(parent)
  }

  private fun unmount(parent: ReactViewGroup, child: View) {
    parent.removeView(child)
    HasElevatedDescendantCache.invalidateAncestors(parent)
  }

  private fun elevatedChild(): View = View(context).apply { elevation = 10f }

  private fun clippingViewGroup(): ReactViewGroup {
    val rvg = ReactViewGroup(context)
    rvg.left = 0
    rvg.right = 100
    rvg.top = 0
    rvg.bottom = 100
    FrameLayout(context).addView(rvg)
    rvg.removeClippedSubviews = true
    return rvg
  }

  // Stands in for a mount that runs synchronously while a child is being detached.
  private fun ReactViewGroup.removeChildWhenDetached(detached: View, toRemove: View) {
    setOnHierarchyChangeListener(
        object : ViewGroup.OnHierarchyChangeListener {
          override fun onChildViewAdded(parent: View, child: View) = Unit

          override fun onChildViewRemoved(parent: View, child: View) {
            if (child === detached) {
              removeViewWithSubviewClippingEnabled(toRemove)
            }
          }
        }
    )
  }

  private fun enablePointerEvents() {
    @Suppress("DEPRECATION")
    com.facebook.react.config.ReactFeatureFlags.dispatchPointerEvents = true
  }

  // Accessibility hover events are only sent from views attached to a window.
  private fun hoverableView(): AccessibilityEventRecordingViewGroup {
    val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    val view =
        AccessibilityEventRecordingViewGroup(activity).apply { contentDescription = "Button" }
    activity.setContentView(view)
    view.layout(0, 0, 100, 100)
    return view
  }

  private fun hoverEvent(action: Int, position: Float): MotionEvent =
      MotionEvent.obtain(0, 0, action, position, position, 0).apply {
        source = InputDevice.SOURCE_MOUSE
      }
}

private class AccessibilityEventRecordingViewGroup(context: Context) : ReactViewGroup(context) {
  val sentAccessibilityEvents = mutableListOf<Int>()

  override fun sendAccessibilityEvent(eventType: Int) {
    sentAccessibilityEvents.add(eventType)
    super.sendAccessibilityEvent(eventType)
  }
}

private class DescendantInvalidationRecordingLayout(context: Context) : FrameLayout(context) {
  val invalidatedTargets = mutableListOf<View>()

  override fun onDescendantInvalidated(child: View, target: View) {
    invalidatedTargets.add(target)
    super.onDescendantInvalidated(child, target)
  }
}

class TestView(context: Context, yPos: Int) : View(context) {
  init {
    left = 0
    right = 100
    top = yPos
    bottom = top + 10
  }
}

class TestParent(context: Context) : ViewGroup(context) {
  override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) = Unit
}

private class TouchRecordingView(context: Context) : View(context) {
  var touchCount = 0

  override fun dispatchTouchEvent(event: MotionEvent): Boolean {
    if (event.actionMasked == MotionEvent.ACTION_DOWN) {
      touchCount++
    }
    return true
  }
}

private class BlendModeReadCountingView(context: Context) : View(context) {
  var blendModeReads = 0

  override fun getTag(key: Int): Any? {
    if (key == R.id.mix_blend_mode) {
      blendModeReads++
    }
    return super.getTag(key)
  }
}

private class LayerRecordingCanvas : Canvas() {
  val layerBlendModes = mutableListOf<BlendMode?>()

  override fun saveLayer(left: Float, top: Float, right: Float, bottom: Float, paint: Paint?): Int {
    layerBlendModes.add(paint?.blendMode)
    return super.saveLayer(left, top, right, bottom, paint)
  }
}
