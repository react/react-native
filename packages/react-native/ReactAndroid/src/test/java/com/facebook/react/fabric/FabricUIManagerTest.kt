/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")

package com.facebook.react.fabric

import com.facebook.react.bridge.BridgeReactContext
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.fabric.events.EventEmitterWrapper
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.modules.core.ReactChoreographer
import com.facebook.react.uimanager.ViewManager
import com.facebook.react.uimanager.ViewManagerRegistry
import com.facebook.react.uimanager.ViewManagerResolver
import com.facebook.react.uimanager.events.BatchEventDispatchedListener
import com.facebook.react.uimanager.events.EventCategoryDef
import com.facebook.react.views.text.TextLayoutManager
import com.facebook.testutils.fakes.FakeBatchEventDispatchedListener
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.any
import org.mockito.kotlin.eq
import org.mockito.kotlin.mock
import org.mockito.kotlin.times
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import org.robolectric.util.ReflectionHelpers

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class, ShadowNativeLoader::class])
class FabricUIManagerTest {

  private lateinit var reactContext: ReactApplicationContext
  private lateinit var viewManagerRegistry: ViewManagerRegistry
  private lateinit var batchEventDispatchedListener: BatchEventDispatchedListener
  private lateinit var underTest: FabricUIManager

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()
    reactContext = BridgeReactContext(RuntimeEnvironment.getApplication())
    viewManagerRegistry = ViewManagerRegistry(emptyList())
    batchEventDispatchedListener = FakeBatchEventDispatchedListener()
    underTest = FabricUIManager(reactContext, viewManagerRegistry, batchEventDispatchedListener)
  }

  @Test
  fun createDispatchCommandMountItemForInterop_withValidString_returnsStringEvent() {
    val command =
        underTest.createDispatchCommandMountItemForInterop(11, 1, "anEvent", JavaOnlyArray())

    // DispatchStringCommandMountItem is package private so we can `as` check it.
    val className = command::class.java.name.substringAfterLast(".")
    assertThat(className).isEqualTo("DispatchStringCommandMountItem")
  }

  @Test
  fun createDispatchCommandMountItemForInterop_withValidInt_returnsIntEvent() {
    val command = underTest.createDispatchCommandMountItemForInterop(11, 1, "42", JavaOnlyArray())

    // DispatchIntCommandMountItem is package private so we can `as` check it.
    val className = command::class.java.name.substringAfterLast(".")
    assertThat(className).isEqualTo("DispatchIntCommandMountItem")
  }

  @Test
  fun hasViewManager_withRegisteredViewManager_returnsTrue() {
    assertThat(hasViewManager("LegacyView", registeredNames = setOf("LegacyView"))).isTrue()
  }

  @Test
  fun hasViewManager_withRCTPrefixedViewManager_returnsTrue() {
    // C++ strips the "RCT" prefix from component names before looking them up.
    assertThat(hasViewManager("LegacyView", registeredNames = setOf("RCTLegacyView"))).isTrue()
  }

  @Test
  fun hasViewManager_withMissingViewManager_returnsFalse() {
    assertThat(hasViewManager("MissingView", registeredNames = setOf("LegacyView"))).isFalse()
  }

  /**
   * Calls the private method that C++ uses to choose between the legacy interop descriptor and the
   * fallback descriptor. Checks both eagerly registered and lazily resolved view managers.
   */
  private fun hasViewManager(componentName: String, registeredNames: Set<String>): Boolean {
    val viewManagers = registeredNames.associateWith { mock<ViewManager<*, *>>() }
    val resolver =
        object : ViewManagerResolver {
          override fun getViewManager(viewManagerName: String): ViewManager<*, *>? =
              viewManagers[viewManagerName]

          override fun getViewManagerNames(): Collection<String> = viewManagers.keys
        }

    val results =
        listOf(ViewManagerRegistry(viewManagers), ViewManagerRegistry(resolver)).map { registry ->
          ReflectionHelpers.callInstanceMethod<Boolean>(
              FabricUIManager(reactContext, registry, batchEventDispatchedListener),
              "hasViewManager",
              ReflectionHelpers.ClassParameter.from(String::class.java, componentName),
          )
        }
    assertThat(results.distinct()).hasSize(1)
    return results.first()
  }

  @Test
  fun initializeAndInvalidate_createAndDestroySpannableCache() {
    val originalChoreographer = ReactChoreographer.overrideInstanceForTest(mock())
    try {
      underTest.initialize()
      assertThat(TextLayoutManager.getSpannableCache(reactContext)).isNotNull()

      underTest.invalidate()
      assertThat(TextLayoutManager.getSpannableCache(reactContext)).isNull()
    } finally {
      ReactChoreographer.overrideInstanceForTest(originalChoreographer)
    }
  }

  @Test
  fun receiveEvent_coalescableSynchronousEvents_deduplicatesWithinSameFrame() {
    val mountingManager = mock<MountingManager>()
    val eventEmitter = mock<EventEmitterWrapper>()
    whenever(mountingManager.getEventEmitter(1, 10)).thenReturn(eventEmitter)
    ReflectionHelpers.setField(underTest, "mMountingManager", mountingManager)

    underTest.receiveEvent(
        1,
        10,
        "topScroll",
        true,
        JavaOnlyMap.of("offset", 1),
        EventCategoryDef.CONTINUOUS,
        true,
        100L,
    )
    underTest.receiveEvent(
        1,
        10,
        "topScroll",
        true,
        JavaOnlyMap.of("offset", 2),
        EventCategoryDef.CONTINUOUS,
        true,
        101L,
    )

    verify(eventEmitter, times(1)).dispatchEventSynchronously(eq("topScroll"), any(), any())
  }

  @Test
  fun receiveEvent_nonCoalescableSynchronousEvents_dispatchesEveryEventInSameFrame() {
    val mountingManager = mock<MountingManager>()
    val eventEmitter = mock<EventEmitterWrapper>()
    whenever(mountingManager.getEventEmitter(1, 10)).thenReturn(eventEmitter)
    ReflectionHelpers.setField(underTest, "mMountingManager", mountingManager)

    val firstPayload = JavaOnlyMap.of("slot", 0)
    val secondPayload = JavaOnlyMap.of("slot", 1)
    underTest.receiveEvent(
        1,
        10,
        "topCustomSync",
        false,
        firstPayload,
        EventCategoryDef.DISCRETE,
        true,
        100L,
    )
    underTest.receiveEvent(
        1,
        10,
        "topCustomSync",
        false,
        secondPayload,
        EventCategoryDef.DISCRETE,
        true,
        101L,
    )

    verify(eventEmitter, times(1)).dispatchEventSynchronously("topCustomSync", firstPayload, 100L)
    verify(eventEmitter, times(1)).dispatchEventSynchronously("topCustomSync", secondPayload, 101L)
  }
}
