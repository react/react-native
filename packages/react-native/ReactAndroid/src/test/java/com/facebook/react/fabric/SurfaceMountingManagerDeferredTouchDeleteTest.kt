/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")

package com.facebook.react.fabric

import android.view.ViewGroup
import com.facebook.react.ReactRootView
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.fabric.mounting.MountingManager.MountItemExecutor
import com.facebook.react.fabric.mounting.SurfaceMountingManager
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.ViewManager
import com.facebook.react.uimanager.ViewManagerRegistry
import com.facebook.react.views.view.ReactViewManager
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/**
 * Tests for views that are deleted while touched, which [SurfaceMountingManager] defers until the
 * touch ends, and then created again with the same tag before the touch ends.
 */
@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class SurfaceMountingManagerDeferredTouchDeleteTest {
  private lateinit var mountingManager: MountingManager
  private lateinit var themedReactContext: ThemedReactContext
  private val surfaceId = 1

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val reactContext = ReactTestHelper.createTestReactApplicationContext()
    themedReactContext = ThemedReactContext(reactContext, reactContext, null, -1)
    mountingManager =
        MountingManager(
            ViewManagerRegistry(listOf<ViewManager<*, *>>(ReactViewManager())),
            MountItemExecutor {},
        )
  }

  @Test
  fun createView_recreatedTouchedViewSurvivesTheEndOfTheTouch() {
    val smm = startSurface()
    smm.createViews(GRANDPARENT, PARENT, TOUCHED, SIBLING)
    smm.addViewAt(surfaceId, GRANDPARENT, 0)
    smm.addViewAt(GRANDPARENT, PARENT, 0)
    smm.addViewAt(PARENT, TOUCHED, 0)
    smm.addViewAt(PARENT, SIBLING, 1)
    smm.markActiveTouchForTag(TOUCHED)

    smm.removeViewAt(TOUCHED, PARENT, 0)
    smm.deleteView(TOUCHED)
    smm.createViews(TOUCHED)
    smm.addViewAt(PARENT, TOUCHED, 0)
    smm.sweepActiveTouchForTag(TOUCHED)
    assertThat(smm.getViewExists(TOUCHED)).isTrue()

    smm.removeViewAt(SIBLING, PARENT, 1)
    smm.removeViewAt(TOUCHED, PARENT, 0)
    smm.removeViewAt(PARENT, GRANDPARENT, 0)
    smm.deleteView(PARENT)
    smm.addViewAt(GRANDPARENT, TOUCHED, 0)
    smm.addViewAt(GRANDPARENT, SIBLING, 1)

    val grandparent = smm.viewGroup(GRANDPARENT)
    assertThat(grandparent.childCount).isEqualTo(2)
    assertThat(grandparent.getChildAt(0)).isSameAs(smm.getView(TOUCHED))
    assertThat(grandparent.getChildAt(1)).isSameAs(smm.getView(SIBLING))
  }

  @Test
  fun deleteView_deletesTouchedViewWhenTheTouchEnds() {
    val smm = startSurface()
    smm.createViews(PARENT, TOUCHED)
    smm.addViewAt(surfaceId, PARENT, 0)
    smm.addViewAt(PARENT, TOUCHED, 0)
    smm.markActiveTouchForTag(TOUCHED)

    smm.removeViewAt(TOUCHED, PARENT, 0)
    smm.deleteView(TOUCHED)
    assertThat(smm.getViewExists(TOUCHED)).isTrue()

    smm.sweepActiveTouchForTag(TOUCHED)
    assertThat(smm.getViewExists(TOUCHED)).isFalse()
  }

  @Test
  fun deleteView_defersDeletingRecreatedViewThatIsStillTouched() {
    val smm = startSurface()
    smm.createViews(PARENT, TOUCHED)
    smm.addViewAt(surfaceId, PARENT, 0)
    smm.addViewAt(PARENT, TOUCHED, 0)
    smm.markActiveTouchForTag(TOUCHED)

    smm.removeViewAt(TOUCHED, PARENT, 0)
    smm.deleteView(TOUCHED)
    smm.createViews(TOUCHED)
    smm.addViewAt(PARENT, TOUCHED, 0)
    smm.removeViewAt(TOUCHED, PARENT, 0)
    smm.deleteView(TOUCHED)
    assertThat(smm.getViewExists(TOUCHED)).isTrue()

    smm.sweepActiveTouchForTag(TOUCHED)
    assertThat(smm.getViewExists(TOUCHED)).isFalse()
  }

  private fun startSurface(): SurfaceMountingManager {
    val rootView = ReactRootView(themedReactContext)
    mountingManager.startSurface(surfaceId, themedReactContext, rootView)
    return mountingManager.getSurfaceManagerEnforced(surfaceId, "test")
  }

  private fun SurfaceMountingManager.createViews(vararg tags: Int) {
    for (tag in tags) {
      createView("RCTView", tag, JavaOnlyMap.of(), null, null, true)
    }
  }

  private fun SurfaceMountingManager.viewGroup(tag: Int): ViewGroup = getView(tag) as ViewGroup

  private companion object {
    const val GRANDPARENT = 10
    const val PARENT = 11
    const val TOUCHED = 12
    const val SIBLING = 13
  }
}
