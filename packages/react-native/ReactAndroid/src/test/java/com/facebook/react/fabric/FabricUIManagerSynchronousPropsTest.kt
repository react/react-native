/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")
@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.fabric

import android.view.View
import com.facebook.react.ReactRootView
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.fabric.mounting.MountItemDispatcher
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.fabric.mounting.SurfaceMountingManager
import com.facebook.react.fabric.mounting.mountitems.MountItem
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.BinaryPropIds
import com.facebook.react.uimanager.BinaryProps
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.ViewManager
import com.facebook.react.uimanager.ViewManagerRegistry
import com.facebook.react.views.view.ReactViewManager
import com.facebook.testutils.fakes.FakeBatchEventDispatchedListener
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowNativeMap
import com.facebook.testutils.shadows.ShadowPerformanceTracer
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
import org.robolectric.util.ReflectionHelpers

/**
 * Synchronous props updates for a view that doesn't exist yet wait for the next batch of mount
 * items. The view can mount and get a newer update applied directly before that batch runs.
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
            ShadowPerformanceTracer::class,
        ],
)
class FabricUIManagerSynchronousPropsTest {
  private val surfaceId = 1
  private val tag = 42
  private lateinit var themedReactContext: ThemedReactContext
  private lateinit var underTest: FabricUIManager

  private val mountingManager: MountingManager
    get() = ReflectionHelpers.getField(underTest, "mMountingManager")

  private val dispatcher: MountItemDispatcher
    get() = ReflectionHelpers.getField(underTest, "mMountItemDispatcher")

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val reactContext = ReactTestHelper.createTestReactApplicationContext()
    themedReactContext = ThemedReactContext(reactContext, reactContext, null, -1)
    underTest =
        FabricUIManager(
            reactContext,
            ViewManagerRegistry(listOf<ViewManager<*, *>>(ReactViewManager())),
            FakeBatchEventDispatchedListener(),
        )
  }

  private fun mountView(): SurfaceMountingManager {
    mountingManager.startSurface(surfaceId, themedReactContext, ReactRootView(themedReactContext))
    val smm = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")
    smm.preallocateView("RCTView", tag, JavaOnlyMap.of(), null, true)
    smm.addViewAt(surfaceId, tag, 0)
    return smm
  }

  private fun updateViewBatch(opacity: Double) {
    val method =
        FabricUIManager::class
            .java
            .getDeclaredMethod(
                "synchronouslyUpdateViewBatch",
                IntArray::class.java,
                DoubleArray::class.java,
                Array<Any>::class.java,
            )
    method.isAccessible = true
    method.invoke(
        underTest,
        intArrayOf(CMD_START_OF_VIEW, tag, CMD_OPACITY, CMD_END_OF_VIEW),
        doubleArrayOf(opacity),
        arrayOf<Any?>(),
    )
  }

  private fun opacityRecords(value: Float): IntArray =
      intArrayOf(tag, 2, BinaryPropIds.View.OPACITY shl 8 or BinaryProps.FLOAT, value.toRawBits())

  private fun updateViewBinaryBatch(records: IntArray, rawProps: Array<Any?> = emptyArray()) {
    val method =
        FabricUIManager::class
            .java
            .getDeclaredMethod(
                "synchronouslyUpdateViewBinaryBatch",
                IntArray::class.java,
                Array<Any>::class.java,
            )
    method.isAccessible = true
    method.invoke(underTest, records, rawProps)
  }

  @Test
  fun queuedBinaryUpdate_doesNotOverwriteNewerBinaryUpdate() {
    updateViewBinaryBatch(opacityRecords(0.3f))
    val smm = mountView()
    updateViewBinaryBatch(opacityRecords(0.6f))
    dispatcher.tryDispatchMountItems()
    assertThat(smm.getView(tag).alpha).isEqualTo(0.6f)
    smm.updateProps(tag, JavaOnlyMap.of("opacity", 1.0))
    assertThat(smm.getView(tag).alpha).isEqualTo(0.6f)
  }

  @Test
  fun queuedBinaryUpdate_mergesWithNewerMapUpdate() {
    updateViewBinaryBatch(opacityRecords(0.3f))
    val smm = mountView()
    underTest.synchronouslyUpdateViewOnUIThread(tag, JavaOnlyMap.of("opacity", 0.6))
    dispatcher.tryDispatchMountItems()
    assertThat(smm.getView(tag).alpha).isEqualTo(0.6f)
  }

  @Test
  fun queuedBinaryUpdate_mergesWithNewerRawFallback() {
    updateViewBinaryBatch(opacityRecords(0.3f))
    val smm = mountView()
    updateViewBinaryBatch(intArrayOf(tag, -1), arrayOf(JavaOnlyMap.of("opacity", 0.6)))
    dispatcher.tryDispatchMountItems()
    assertThat(smm.getView(tag).alpha).isEqualTo(0.6f)
  }

  @Test
  fun queuedBinaryUpdates_keepOtherKeysAndNullResets() {
    updateViewBinaryBatch(
        intArrayOf(tag, -1),
        arrayOf(
            JavaOnlyMap.of(
                "opacity",
                0.3,
                "transform",
                JavaOnlyArray.of(JavaOnlyMap.of("scale", 2.0)),
            )
        ),
    )
    updateViewBinaryBatch(intArrayOf(tag, 1, BinaryPropIds.View.OPACITY shl 8 or BinaryProps.NULL))
    val smm = mountView()
    dispatcher.tryDispatchMountItems()
    val view = smm.getView(tag)
    assertThat(view.alpha).isEqualTo(1f)
    assertThat(view.scaleX).isEqualTo(2f)
    smm.updateProps(tag, JavaOnlyMap.of("opacity", 0.5))
    assertThat(view.alpha).isEqualTo(0.5f)
  }

  @Test
  fun queuedUpdate_doesNotOverwriteNewerDirectUpdate() {
    underTest.synchronouslyUpdateViewOnUIThread(tag, JavaOnlyMap.of("opacity", 0.3))
    val smm = mountView()
    underTest.synchronouslyUpdateViewOnUIThread(tag, JavaOnlyMap.of("opacity", 0.6))

    dispatcher.tryDispatchMountItems()

    assertThat(smm.getView(tag).alpha).isEqualTo(0.6f)
    // The synchronous mount props override keeps the newer value over a Fabric commit.
    smm.updateProps(tag, JavaOnlyMap.of("opacity", 1.0))
    assertThat(smm.getView(tag).alpha).isEqualTo(0.6f)
  }

  @Test
  fun queuedBatchedUpdate_doesNotOverwriteNewerDirectUpdate() {
    updateViewBatch(opacity = 0.3)
    val smm = mountView()
    updateViewBatch(opacity = 0.6)

    dispatcher.tryDispatchMountItems()

    assertThat(smm.getView(tag).alpha).isEqualTo(0.6f)
    smm.updateProps(tag, JavaOnlyMap.of("opacity", 1.0))
    assertThat(smm.getView(tag).alpha).isEqualTo(0.6f)
  }

  @Test
  fun queuedUpdates_waitForTheMountItemThatCreatesTheView() {
    underTest.synchronouslyUpdateViewOnUIThread(tag, JavaOnlyMap.of("opacity", 0.3))
    lateinit var smm: SurfaceMountingManager
    dispatcher.addMountItem(
        object : MountItem {
          override fun execute(mountingManager: MountingManager) {
            smm = mountView()
          }

          override fun getSurfaceId(): Int = View.NO_ID
        }
    )
    underTest.synchronouslyUpdateViewOnUIThread(tag, JavaOnlyMap.of("opacity", 0.6))

    dispatcher.tryDispatchMountItems()

    assertThat(smm.getView(tag).alpha).isEqualTo(0.6f)
  }

  @Test
  fun queuedUpdates_mergeInOrderAndKeepNullResets() {
    underTest.synchronouslyUpdateViewOnUIThread(
        tag,
        JavaOnlyMap.of("opacity", 0.3, "transform", JavaOnlyArray.of(JavaOnlyMap.of("scale", 2.0))),
    )
    underTest.synchronouslyUpdateViewOnUIThread(tag, JavaOnlyMap.of("opacity", null))
    val smm = mountView()

    dispatcher.tryDispatchMountItems()

    val view = smm.getView(tag)
    assertThat(view.alpha).isEqualTo(1f)
    assertThat(view.scaleX).isEqualTo(2f)
    // The reset also cleared the stored opacity, so a Fabric commit applies its own value.
    smm.updateProps(tag, JavaOnlyMap.of("opacity", 0.5))
    assertThat(view.alpha).isEqualTo(0.5f)
  }

  private companion object {
    // Keep in sync with BatchedAnimatedPropsMountItem.
    const val CMD_START_OF_VIEW = 1
    const val CMD_END_OF_VIEW = 4
    const val CMD_OPACITY = 10
  }
}
