/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")

package com.facebook.react.fabric

import com.facebook.react.ReactRootView
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.fabric.mounting.SurfaceMountingManager
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.ViewManager
import com.facebook.react.uimanager.ViewManagerRegistry
import com.facebook.react.views.view.ReactViewManager
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowNativeMap
import com.facebook.testutils.shadows.ShadowReadableNativeArray
import com.facebook.testutils.shadows.ShadowReadableNativeMap
import com.facebook.testutils.shadows.ShadowSoLoader
import com.facebook.testutils.shadows.ShadowWritableNativeArray
import com.facebook.testutils.shadows.ShadowWritableNativeMap
import org.assertj.core.api.Assertions.assertThat
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/**
 * Tests that the typed animated props path in [SurfaceMountingManager] keeps the synchronous mount
 * override semantics of the props map path: later values win per prop, in either order, and a React
 * update reads them.
 */
@RunWith(RobolectricTestRunner::class)
@Config(
    shadows =
        [
            ShadowSoLoader::class,
            ShadowNativeLoader::class,
            ShadowNativeMap::class,
            ShadowWritableNativeMap::class,
            ShadowReadableNativeMap::class,
            ShadowWritableNativeArray::class,
            ShadowReadableNativeArray::class,
        ],
)
class SurfaceMountingManagerTypedAnimatedPropsTest {
  private lateinit var mountingManager: MountingManager
  private lateinit var themedReactContext: ThemedReactContext
  private val surfaceId = 1
  private val tag = 42

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val reactContext = ReactTestHelper.createTestReactApplicationContext()
    themedReactContext = ThemedReactContext(reactContext, reactContext, null, -1)
    mountingManager =
        MountingManager(
            ViewManagerRegistry(
                listOf<ViewManager<*, *>>(ReactViewManager(), UncoveredViewManager())
            ),
            {},
        )
  }

  private fun startSurfaceWithView(componentName: String = "RCTView"): SurfaceMountingManager {
    mountingManager.startSurface(surfaceId, themedReactContext, ReactRootView(themedReactContext))
    val smm = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")
    smm.preallocateView(componentName, tag, JavaOnlyMap.of(), null, true)
    smm.addViewAt(surfaceId, tag, 0)
    return smm
  }

  /** A subclass of the View manager: not covered by the typed path. */
  private class UncoveredViewManager : ReactViewManager() {
    override fun getName(): String = "UncoveredView"
  }

  @Test
  fun appliesOpacityAndOverridesAStaleUpdate() {
    val smm = startSurfaceWithView()

    assertThat(smm.updateAnimatedPropsTyped(tag, true, 0.3, null)).isTrue()
    assertThat(smm.getView(tag).alpha).isEqualTo(0.3f)

    smm.updateProps(tag, JavaOnlyMap.of("opacity", 1.0))
    assertThat(smm.getView(tag).alpha).isEqualTo(0.3f)
  }

  @Test
  fun typedValueAfterAMapValueWins() {
    val smm = startSurfaceWithView()

    smm.storeSynchronousMountPropsOverride(tag, JavaOnlyMap.of("opacity", 0.3))
    smm.updateAnimatedPropsTyped(tag, true, 0.7, null)
    smm.updateProps(tag, JavaOnlyMap.of("opacity", 1.0))

    assertThat(smm.getView(tag).alpha).isEqualTo(0.7f)
  }

  @Test
  fun mapValueAfterATypedValueWins() {
    val smm = startSurfaceWithView()

    smm.updateAnimatedPropsTyped(tag, true, 0.7, null)
    smm.storeSynchronousMountPropsOverride(tag, JavaOnlyMap.of("opacity", 0.3))
    smm.updateProps(tag, JavaOnlyMap.of("opacity", 1.0))

    assertThat(smm.getView(tag).alpha).isEqualTo(0.3f)
  }

  @Test
  fun nullUpdateClearsATypedOverride() {
    val smm = startSurfaceWithView()

    smm.updateAnimatedPropsTyped(tag, true, 0.3, null)
    smm.storeSynchronousMountPropsOverride(tag, JavaOnlyMap.of("opacity", null))
    smm.updateProps(tag, JavaOnlyMap.of("opacity", 1.0))

    assertThat(smm.getView(tag).alpha).isEqualTo(1.0f)
  }

  @Test
  fun deletingTheViewDropsItsTypedOverride() {
    val smm = startSurfaceWithView()

    smm.updateAnimatedPropsTyped(tag, true, 0.3, null)
    smm.removeViewAt(tag, surfaceId, 0)
    smm.deleteView(tag)
    smm.preallocateView("RCTView", tag, JavaOnlyMap.of(), null, true)
    smm.addViewAt(surfaceId, tag, 0)
    smm.updateProps(tag, JavaOnlyMap.of("opacity", 1.0))

    assertThat(smm.getView(tag).alpha).isEqualTo(1.0f)
  }

  @Test
  fun clearingTheOverrideDropsATypedOverride() {
    val smm = startSurfaceWithView()

    smm.updateAnimatedPropsTyped(tag, true, 0.2, null)
    smm.clearSynchronousMountPropsOverride(tag, arrayOf("opacity"))
    smm.updateProps(tag, JavaOnlyMap.of("opacity", 0.6))

    assertThat(smm.getView(tag).alpha).isEqualTo(0.6f)
  }

  @Test
  fun declinesViewsItDoesNotCover() {
    val smm = startSurfaceWithView("UncoveredView")

    assertThat(smm.updateAnimatedPropsTyped(tag, true, 0.3, null)).isFalse()
    assertThat(smm.getView(tag).alpha).isEqualTo(1.0f)
    assertThat(smm.updateAnimatedPropsTyped(tag + 1, true, 0.3, null)).isFalse()
  }
}
