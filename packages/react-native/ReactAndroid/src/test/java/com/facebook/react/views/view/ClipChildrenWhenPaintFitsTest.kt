/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.view

import android.app.Activity
import android.content.Context
import android.view.View
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.TouchTargetHelper
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)
class ClipChildrenWhenPaintFitsTest {

  private lateinit var context: Context

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    ReactNativeFeatureFlags.dangerouslyForceOverride(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enableClipChildrenWhenPaintFitsAndroid(): Boolean = true
        }
    )
    context = Robolectric.buildActivity(Activity::class.java).create().get()
  }

  @After
  fun tearDown() {
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  private fun child(paintsWithinBounds: Boolean?): View =
      View(context).also { view ->
        paintsWithinBounds?.let { ClipChildrenWhenPaintFits.setPaintsWithinBounds(view, it) }
      }

  @Test
  fun `clips its children only while all of them paint within their bounds`() {
    val parent = ReactViewGroup(context)
    val a = child(paintsWithinBounds = true)
    val b = child(paintsWithinBounds = true)

    parent.addView(a)
    parent.addView(b)
    assertThat(parent.clipChildren).isTrue()

    ClipChildrenWhenPaintFits.setPaintsWithinBounds(b, false)
    assertThat(parent.clipChildren).isFalse()

    ClipChildrenWhenPaintFits.setPaintsWithinBounds(b, true)
    assertThat(parent.clipChildren).isTrue()
  }

  @Test
  fun `does not clip children Fabric has not described`() {
    val parent = ReactViewGroup(context)
    val unknown = child(paintsWithinBounds = null)

    parent.addView(child(paintsWithinBounds = true))
    parent.addView(unknown)
    assertThat(parent.clipChildren).isFalse()

    // Fabric may describe a child only after it is added.
    ClipChildrenWhenPaintFits.setPaintsWithinBounds(unknown, true)
    assertThat(parent.clipChildren).isTrue()
  }

  @Test
  fun `clips again once the child painting outside its bounds is removed`() {
    val parent = ReactViewGroup(context)
    val outside = child(paintsWithinBounds = false)

    parent.addView(child(paintsWithinBounds = true))
    parent.addView(outside)
    assertThat(parent.clipChildren).isFalse()

    parent.removeView(outside)
    assertThat(parent.clipChildren).isTrue()

    // A removed child no longer affects its old parent.
    ClipChildrenWhenPaintFits.setPaintsWithinBounds(outside, true)
    ClipChildrenWhenPaintFits.setPaintsWithinBounds(outside, false)
    assertThat(parent.clipChildren).isTrue()
  }

  @Test
  fun `a child moved to another parent is counted there`() {
    val first = ReactViewGroup(context)
    val second = ReactViewGroup(context)
    val outside = child(paintsWithinBounds = false)

    first.addView(outside)
    first.removeView(outside)
    second.addView(outside)

    assertThat(first.clipChildren).isTrue()
    assertThat(second.clipChildren).isFalse()
  }

  @Test
  fun `a native transform stops the ancestors above its parent from clipping`() {
    val grandparent = ReactViewGroup(context)
    val parent = ReactViewGroup(context)
    val animated = child(paintsWithinBounds = true)
    ClipChildrenWhenPaintFits.setPaintsWithinBounds(parent, true)
    parent.addView(animated)
    grandparent.addView(parent)
    assertThat(grandparent.clipChildren).isTrue()

    ClipChildrenWhenPaintFits.onNativeTransform(animated)

    // The animated view's content moves with it, so its parent may still clip it.
    assertThat(parent.clipChildren).isTrue()
    assertThat(grandparent.clipChildren).isFalse()
  }

  @Test
  fun `a natively transformed subtree keeps its new ancestors from clipping`() {
    val parent = ReactViewGroup(context)
    val animated = child(paintsWithinBounds = true)
    ClipChildrenWhenPaintFits.setPaintsWithinBounds(parent, true)
    parent.addView(animated)
    ClipChildrenWhenPaintFits.onNativeTransform(animated)
    val oldGrandparent = ReactViewGroup(context)
    oldGrandparent.addView(parent)
    assertThat(oldGrandparent.clipChildren).isFalse()

    oldGrandparent.removeView(parent)
    val newGrandparent = ReactViewGroup(context)
    newGrandparent.addView(parent)

    assertThat(newGrandparent.clipChildren).isFalse()
  }

  @Test
  fun `the tags are cleared when a view is dropped`() {
    val view = child(paintsWithinBounds = true)
    ClipChildrenWhenPaintFits.onNativeTransform(view)

    ClipChildrenWhenPaintFits.onViewDropped(view)

    val parent = ReactViewGroup(context)
    parent.addView(view)
    assertThat(parent.clipChildren).isFalse()
  }

  @Test
  fun `touches still reach a child laid out outside its clipping parent`() {
    val root = ReactViewGroup(context).apply { id = 1 }
    val parent = ReactViewGroup(context).apply { id = 2 }
    val child = child(paintsWithinBounds = true).apply { id = 3 }
    ClipChildrenWhenPaintFits.setPaintsWithinBounds(parent, true)
    root.addView(parent)
    parent.addView(child)
    root.layout(0, 0, 200, 200)
    parent.layout(0, 0, 100, 100)
    // Laid out below the parent, which the parent's overflow inset covers.
    child.layout(0, 120, 100, 160)
    parent.setOverflowInset(0, 0, 0, -60)
    assertThat(parent.clipChildren).isTrue()

    assertThat(TouchTargetHelper.findTargetTagForTouch(50f, 140f, root)).isEqualTo(3)
  }

  @Test
  fun `a recycled parent starts again from no children`() {
    val parent = ReactViewGroup(context)
    parent.addView(child(paintsWithinBounds = false))
    parent.addView(child(paintsWithinBounds = false))

    parent.recycleView()
    parent.addView(child(paintsWithinBounds = false))

    assertThat(parent.clipChildren).isFalse()
  }

  @Test
  fun `a view that clips its content stops a native transform from reaching its ancestors`() {
    val root = ReactViewGroup(context)
    val clipping = ReactViewGroup(context).apply { overflow = "hidden" }
    val parent = ReactViewGroup(context)
    val animated = child(paintsWithinBounds = true)
    ClipChildrenWhenPaintFits.setPaintsWithinBounds(clipping, true)
    ClipChildrenWhenPaintFits.setPaintsWithinBounds(parent, true)
    parent.addView(animated)
    clipping.addView(parent)
    root.addView(clipping)

    ClipChildrenWhenPaintFits.onNativeTransform(animated)

    assertThat(clipping.clipChildren).isFalse()
    assertThat(root.clipChildren).isTrue()
  }

  @Test
  fun `a view that stops clipping its content passes a native transform on to its ancestors`() {
    val root = ReactViewGroup(context)
    val clipping = ReactViewGroup(context).apply { overflow = "hidden" }
    val parent = ReactViewGroup(context)
    val animated = child(paintsWithinBounds = true)
    ClipChildrenWhenPaintFits.setPaintsWithinBounds(clipping, true)
    ClipChildrenWhenPaintFits.setPaintsWithinBounds(parent, true)
    parent.addView(animated)
    clipping.addView(parent)
    root.addView(clipping)
    ClipChildrenWhenPaintFits.onNativeTransform(animated)
    assertThat(root.clipChildren).isTrue()

    clipping.overflow = "visible"

    // The transformed view may now paint outside the formerly clipping view.
    assertThat(root.clipChildren).isFalse()
  }

  @Test
  fun `a view that clips again keeps its ancestors from clipping until it is dropped`() {
    val root = ReactViewGroup(context)
    val wrapper = ReactViewGroup(context)
    val animated = child(paintsWithinBounds = true)
    ClipChildrenWhenPaintFits.setPaintsWithinBounds(wrapper, true)
    wrapper.addView(animated)
    root.addView(wrapper)
    ClipChildrenWhenPaintFits.onNativeTransform(animated)
    assertThat(root.clipChildren).isFalse()

    // Turning clipping on only gives up the saving; nothing that may paint outside is clipped.
    wrapper.overflow = "hidden"
    wrapper.overflow = "visible"

    assertThat(root.clipChildren).isFalse()
  }

  @Test
  fun `a view that paints outside its own bounds keeps its parent from clipping`() {
    val parent = ReactViewGroup(context)
    val view = child(paintsWithinBounds = true)
    parent.addView(view)

    ClipChildrenWhenPaintFits.setPaintsOutsideOwnBounds(view, true)
    assertThat(parent.clipChildren).isFalse()

    ClipChildrenWhenPaintFits.setPaintsOutsideOwnBounds(view, false)
    assertThat(parent.clipChildren).isTrue()
  }

  @Test
  fun `changes within a batch are applied at its end`() {
    val parent = ReactViewGroup(context)
    parent.addView(child(paintsWithinBounds = true))
    assertThat(parent.clipChildren).isTrue()

    ClipChildrenWhenPaintFits.beginBatch()
    val added = child(paintsWithinBounds = null)
    parent.addView(added)
    ClipChildrenWhenPaintFits.setPaintsWithinBounds(added, true)
    assertThat(parent.clipChildren).isTrue()
    val outside = child(paintsWithinBounds = false)
    parent.addView(outside)
    assertThat(parent.clipChildren).isTrue()
    ClipChildrenWhenPaintFits.endBatch()

    assertThat(parent.clipChildren).isFalse()
  }

  @Test
  fun `clipping is suspended while a layout animation runs`() {
    val parent = ReactViewGroup(context)
    parent.addView(child(paintsWithinBounds = true))
    assertThat(parent.clipChildren).isTrue()

    ClipChildrenWhenPaintFits.onLayoutAnimationStarted()
    assertThat(parent.clipChildren).isFalse()
    val other = ReactViewGroup(context)
    other.addView(child(paintsWithinBounds = true))
    assertThat(other.clipChildren).isFalse()

    ClipChildrenWhenPaintFits.onAllLayoutAnimationsComplete()
    assertThat(parent.clipChildren).isTrue()
    assertThat(other.clipChildren).isTrue()
  }
}
