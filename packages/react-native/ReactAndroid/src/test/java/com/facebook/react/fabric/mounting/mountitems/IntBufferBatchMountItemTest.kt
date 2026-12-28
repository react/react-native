/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")

package com.facebook.react.fabric.mounting.mountitems

import com.facebook.react.ReactRootView
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.fabric.mounting.MountingManager.MountItemExecutor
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

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class IntBufferBatchMountItemTest {
  private lateinit var themedReactContext: ThemedReactContext
  private lateinit var mountingManager: MountingManager
  private val surfaceId = 1

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val reactContext = ReactTestHelper.createTestReactApplicationContext()
    themedReactContext = ThemedReactContext(reactContext, reactContext, null, surfaceId)
    mountingManager =
        MountingManager(
            ViewManagerRegistry(listOf<ViewManager<*, *>>(ReactViewManager())),
            MountItemExecutor {},
        )
    mountingManager.startSurface(surfaceId, themedReactContext, ReactRootView(themedReactContext))
  }

  @Test
  fun executeAndToString_readCreateComponentNameFromTableAndKeepBuffersAligned() {
    val intBuffer =
        intArrayOf(
            IntBufferBatchMountItem.INSTRUCTION_CREATE,
            1,
            42,
            1,
            IntBufferBatchMountItem.INSTRUCTION_INSERT,
            42,
            surfaceId,
            0,
            IntBufferBatchMountItem.INSTRUCTION_UPDATE_PROPS,
            42,
        )
    val objBuffer = arrayOf<Any?>(JavaOnlyMap.of(), null, null, JavaOnlyMap.of("opacity", 0.5))
    val componentNames = arrayOf("RCTText", "RCTView")
    val batch = IntBufferBatchMountItem(surfaceId, intBuffer, objBuffer, componentNames, 1)

    assertThat(batch.toString())
        .contains("CREATE [42] - layoutable:1 - RCTView\n")
        .contains("INSERT [42]->[$surfaceId] @0\n")
        .contains("UPDATE PROPS [42]: ")

    batch.execute(mountingManager)

    val smm = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")
    assertThat(smm.getViewExists(42)).isTrue()
    assertThat(smm.getView(42).alpha).isEqualTo(0.5f)
  }
}
