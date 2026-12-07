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
import com.facebook.react.fabric.events.EventEmitterWrapper
import com.facebook.react.fabric.mounting.MountItemDispatcher
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.ViewManagerRegistry
import com.facebook.react.uimanager.events.EventCategoryDef
import com.facebook.testutils.fakes.FakeBatchEventDispatchedListener
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.any
import org.mockito.kotlin.anyOrNull
import org.mockito.kotlin.eq
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.times
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import org.robolectric.util.ReflectionHelpers

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class, ShadowNativeLoader::class])
class FabricUIManagerSynchronousEventsTest {
  private val surfaceId = 1
  private val tag = 42

  private lateinit var underTest: FabricUIManager
  private lateinit var mountingManager: MountingManager
  private lateinit var eventEmitter: EventEmitterWrapper
  private lateinit var dispatcher: MountItemDispatcher

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
  }

  // Feature flags can only be overridden before they are read, so each test creates the
  // FabricUIManager after it overrides them.
  private fun createUnderTest() {
    underTest =
        FabricUIManager(
            BridgeReactContext(RuntimeEnvironment.getApplication()),
            ViewManagerRegistry(emptyList()),
            FakeBatchEventDispatchedListener(),
        )
    eventEmitter = mock()
    mountingManager = mock()
    whenever(mountingManager.getEventEmitter(surfaceId, tag)).thenReturn(eventEmitter)
    dispatcher = mock()
    ReflectionHelpers.setField(underTest, "mMountingManager", mountingManager)
    ReflectionHelpers.setField(underTest, "mMountItemDispatcher", dispatcher)
  }

  @Test
  fun receiveEvent_synchronousEventsThatCannotCoalesce_areAllDispatchedSynchronously() {
    createUnderTest()
    receiveSynchronousEvent(canCoalesce = false)
    receiveSynchronousEvent(canCoalesce = false)

    verify(eventEmitter, times(2)).dispatchEventSynchronously(eq("topChange"), anyOrNull(), any())
    verify(mountingManager, never())
        .dispatchEvent(any(), any(), any(), any(), anyOrNull(), any(), any())
  }

  @Test
  fun receiveEvent_synchronousEventsThatCanCoalesce_onlyFirstIsDispatched() {
    createUnderTest()
    receiveSynchronousEvent(canCoalesce = true)
    receiveSynchronousEvent(canCoalesce = true)

    verify(eventEmitter, times(1)).dispatchEventSynchronously(eq("topChange"), anyOrNull(), any())
    verify(mountingManager, never())
        .dispatchEvent(any(), any(), any(), any(), anyOrNull(), any(), any())
  }

  @Test
  fun dispatchCommand_onUiThread_dispatchesOnlyViewCommands() {
    enableSynchronousTextInputChange()
    createUnderTest()

    underTest.dispatchCommand(surfaceId, tag, "focus", JavaOnlyArray())

    verify(dispatcher).addViewCommandMountItem(any())
    verify(dispatcher).dispatchViewCommandMountItems()
    verify(dispatcher, never()).tryDispatchMountItems()
  }

  @Test
  fun dispatchCommand_withFlagDisabled_doesNotDispatchViewCommands() {
    createUnderTest()
    underTest.dispatchCommand(surfaceId, tag, "focus", JavaOnlyArray())

    verify(dispatcher).addViewCommandMountItem(any())
    verify(dispatcher, never()).dispatchViewCommandMountItems()
  }

  @Test
  fun dispatchCommand_offUiThread_doesNotDispatchViewCommands() {
    enableSynchronousTextInputChange()
    createUnderTest()

    val thread = Thread { underTest.dispatchCommand(surfaceId, tag, "focus", JavaOnlyArray()) }
    thread.start()
    thread.join()

    verify(dispatcher).addViewCommandMountItem(any())
    verify(dispatcher, never()).dispatchViewCommandMountItems()
  }

  @Test
  fun dispatchCommand_afterDestroy_doesNotDispatchViewCommands() {
    enableSynchronousTextInputChange()
    createUnderTest()
    ReflectionHelpers.setField(underTest, "mDestroyed", true)

    underTest.dispatchCommand(surfaceId, tag, "focus", JavaOnlyArray())

    verify(dispatcher, never()).dispatchViewCommandMountItems()
  }

  private fun receiveSynchronousEvent(canCoalesce: Boolean) {
    underTest.receiveEvent(
        surfaceId,
        tag,
        "topChange",
        canCoalesce,
        null,
        EventCategoryDef.DISCRETE,
        true,
        0L,
    )
  }

  private fun enableSynchronousTextInputChange() {
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enableSynchronousTextInputChange(): Boolean = true
        },
    )
  }
}
