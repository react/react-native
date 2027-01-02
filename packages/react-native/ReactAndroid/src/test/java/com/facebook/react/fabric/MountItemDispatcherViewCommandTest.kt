/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.fabric

import com.facebook.react.ReactRootView
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.fabric.mounting.MountItemDispatcher
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.fabric.mounting.SurfaceMountingManager
import com.facebook.react.fabric.mounting.mountitems.MountItem
import com.facebook.react.fabric.mounting.mountitems.MountItemFactory
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.ViewManager
import com.facebook.react.uimanager.ViewManagerRegistry
import com.facebook.react.views.scroll.ReactScrollViewManager
import com.facebook.react.views.view.ReactViewManager
import com.facebook.testutils.shadows.ShadowPerformanceTracer
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.shadows.ShadowLog

@RunWith(RobolectricTestRunner::class)
@Config(
    shadows =
        [
            ShadowSoLoader::class,
            ShadowPerformanceTracer::class,
        ],
)
class MountItemDispatcherViewCommandTest {
  private val surfaceId = 11
  private val tag = 42
  private lateinit var dispatcher: MountItemDispatcher
  private lateinit var surfaceMountingManager: SurfaceMountingManager

  // With no ReactSoftExceptionListener registered, soft exceptions are written to FLog with this
  // message.
  private val softExceptions: List<ShadowLog.LogItem>
    get() = ShadowLog.getLogs().filter { it.msg == "Unhandled SoftException" }

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val reactContext = ReactTestHelper.createTestReactApplicationContext()
    val themedReactContext = ThemedReactContext(reactContext, reactContext, null, -1)
    val mountingManager =
        MountingManager(
            ViewManagerRegistry(
                listOf<ViewManager<*, *>>(ReactViewManager(), ReactScrollViewManager()),
            ),
            MountingManager.MountItemExecutor {},
        )
    mountingManager.startSurface(surfaceId, themedReactContext, ReactRootView(themedReactContext))
    surfaceMountingManager = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")
    dispatcher = MountItemDispatcher(mountingManager, NoopItemDispatchListener())
    ShadowLog.clear()
  }

  @After
  fun tearDown() {
    ShadowLog.clear()
  }

  @Test
  fun viewCommand_onLiveView_isApplied() {
    surfaceMountingManager.createView("RCTView", tag, JavaOnlyMap.of(), null, null, true)

    dispatchSetPressed(true)
    dispatcher.tryDispatchMountItems()

    assertThat(surfaceMountingManager.getView(tag).isPressed).isTrue()
    assertThat(softExceptions).isEmpty()
  }

  @Test
  fun viewCommand_onDeletedView_isDroppedWithoutSoftException() {
    surfaceMountingManager.createView("RCTView", tag, JavaOnlyMap.of(), null, null, true)
    dispatchSetPressed(true)
    dispatcher.tryDispatchMountItems()
    surfaceMountingManager.deleteView(tag)

    dispatchSetPressed(false)
    // The first attempt fails and re-queues the command; the retry fails as well.
    dispatcher.tryDispatchMountItems()
    dispatcher.tryDispatchMountItems()
    dispatcher.tryDispatchMountItems()

    assertThat(surfaceMountingManager.getViewExists(tag)).isFalse()
    assertThat(softExceptions).isEmpty()
    assertThat(ShadowLog.getLogsForTag("MountItemDispatcher")).anyMatch {
      it.msg.startsWith("Dropping ViewCommand for a view that no longer exists")
    }
  }

  @Test
  fun retryableFailure_onLiveView_isReportedAsSoftException() {
    surfaceMountingManager.createView("RCTScrollView", tag, JavaOnlyMap.of(), null, null, true)

    // scrollToEnd on a ScrollView without a child throws RetryableMountingLayerException.
    dispatchCommand(surfaceId, "scrollToEnd", false)
    dispatcher.tryDispatchMountItems()
    dispatcher.tryDispatchMountItems()

    assertThat(surfaceMountingManager.getViewExists(tag)).isTrue()
    assertThat(softExceptions).hasSize(1)
  }

  @Test
  fun retryableFailure_onMissingSurface_isReportedAsSoftException() {
    dispatchCommand(surfaceId + 1, "setPressed", true)
    dispatcher.tryDispatchMountItems()
    dispatcher.tryDispatchMountItems()

    assertThat(softExceptions).hasSize(1)
  }

  @Test
  fun viewCommand_createdBeforeRetry_isApplied() {
    dispatchSetPressed(true)
    dispatcher.tryDispatchMountItems()
    surfaceMountingManager.createView("RCTView", tag, JavaOnlyMap.of(), null, null, true)

    dispatcher.tryDispatchMountItems()

    assertThat(surfaceMountingManager.getView(tag).isPressed).isTrue()
    assertThat(softExceptions).isEmpty()
  }

  private fun dispatchSetPressed(pressed: Boolean) {
    dispatchCommand(surfaceId, "setPressed", pressed)
  }

  private fun dispatchCommand(surfaceId: Int, commandId: String, vararg args: Any) {
    dispatcher.addViewCommandMountItem(
        MountItemFactory.createDispatchCommandMountItem(
            surfaceId,
            tag,
            commandId,
            JavaOnlyArray.of(*args),
        ),
    )
  }

  private class NoopItemDispatchListener : MountItemDispatcher.ItemDispatchListener {
    override fun willMountItems(mountItems: List<MountItem>?) = Unit

    override fun didMountItems(mountItems: List<MountItem>?) = Unit

    override fun didDispatchMountItems() = Unit

    override fun pullTransaction(surfaceId: Int) = Unit

    override fun onItemsQueued() = Unit
  }
}
