/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")
@file:OptIn(UnstableReactNativeAPI::class)

package com.facebook.react.fabric

import android.view.ViewGroup
import com.facebook.react.ReactRootView
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.fabric.mounting.mountitems.IntBufferBatchMountItem
import com.facebook.react.fabric.mounting.mountitems.PreAllocateViewsFromBinaryMountItem
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.BinaryPropIds
import com.facebook.react.uimanager.BinaryProps
import com.facebook.react.uimanager.BinaryPropsLibraryManager
import com.facebook.react.uimanager.BinaryPropsLibraryState
import com.facebook.react.uimanager.BinaryPropsLibraryWire
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ReactStylesDiffMap
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.ViewManager
import com.facebook.react.uimanager.ViewManagerRegistry
import com.facebook.react.views.view.ReactViewGroup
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
class BinaryPropsMountingTest {
  private lateinit var context: ThemedReactContext
  private val surfaceId = 1

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val reactContext = ReactTestHelper.createTestReactApplicationContext()
    context = ThemedReactContext(reactContext, reactContext, null, -1)
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(reactContext)
  }

  private fun startSurface(viewManager: ViewManager<*, *>): MountingManager {
    val mountingManager = MountingManager(ViewManagerRegistry(listOf(viewManager)), {})
    mountingManager.startSurface(surfaceId, context, ReactRootView(context))
    return mountingManager
  }

  private fun opacity(value: Float) =
      intArrayOf(BinaryPropIds.View.OPACITY shl 8 or BinaryProps.FLOAT, value.toRawBits())

  @Test
  fun missingViewSkipsComponentRecordsBeforeDecoding() {
    val mountingManager = startSurface(ReactViewManager())
    val surface = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")
    val records = intArrayOf(512 shl 8 or BinaryProps.INT, 1)
    surface.updatePropsFromBinary(42, records, 0, records.size)
    assertThat(surface.getViewExists(42)).isFalse()
  }

  /** The records follow their instruction in the batch's int buffer, after their number of ints. */
  @Test
  fun batchContinuesAfterTheRecordsOfBinaryInstructions() {
    val mountingManager = startSurface(ReactViewManager())
    val create =
        intArrayOf(IntBufferBatchMountItem.INSTRUCTION_CREATE_BINARY, 0, 42, 1, 2) + opacity(0.4f)
    val insert = intArrayOf(IntBufferBatchMountItem.INSTRUCTION_INSERT, 42, surfaceId, 0)
    val updates =
        intArrayOf(IntBufferBatchMountItem.INSTRUCTION_UPDATE_PROPS_BINARY or 1, 2, 42, 2) +
            opacity(0.5f) +
            intArrayOf(42, 2) +
            opacity(0.7f)

    IntBufferBatchMountItem(surfaceId, create + insert, arrayOf(null, null), arrayOf("RCTView"), 1)
        .execute(mountingManager)
    val view = mountingManager.getSurfaceManagerEnforced(surfaceId, "test").getView(42)
    val inserted = (view.parent as ViewGroup?) != null
    IntBufferBatchMountItem(surfaceId, updates, arrayOf(), arrayOf("RCTView"), 2)
        .execute(mountingManager)

    assertThat(inserted).isTrue()
    assertThat(view.alpha).isEqualTo(0.7f)
  }

  @Test
  fun subtreeCreatesParentsBeforeInsertingDescendants() {
    val mountingManager = startSurface(ReactViewManager())
    val parent =
        intArrayOf(IntBufferBatchMountItem.INSTRUCTION_CREATE_BINARY, 0, 42, 1, 2) + opacity(0.4f)
    val child =
        intArrayOf(IntBufferBatchMountItem.INSTRUCTION_CREATE_BINARY, 0, 43, 1, 2) + opacity(0.6f)
    val insertChild = intArrayOf(IntBufferBatchMountItem.INSTRUCTION_INSERT, 43, 42, 0)
    val insertParent = intArrayOf(IntBufferBatchMountItem.INSTRUCTION_INSERT, 42, surfaceId, 0)

    IntBufferBatchMountItem(
            surfaceId,
            parent + child + insertChild + insertParent,
            arrayOf(null, null, null, null),
            arrayOf("RCTView"),
            1,
        )
        .execute(mountingManager)

    val surface = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")
    val parentView = surface.getView(42) as ViewGroup
    assertThat(parentView.getChildAt(0)).isSameAs(surface.getView(43))
    assertThat(parentView.alpha).isEqualTo(0.4f)
    assertThat(surface.getView(43).alpha).isEqualTo(0.6f)
  }

  /** The pre-mount budget is checked between views, so a batch preallocates one view at a time. */
  @Test
  fun preallocationCreatesOneViewAtATimeFromItsRecords() {
    val mountingManager = startSurface(ReactViewManager())
    val views = intArrayOf(42, 1, 1, 2) + opacity(0.4f) + intArrayOf(43, 1, 1, 2) + opacity(0.6f)
    val item =
        PreAllocateViewsFromBinaryMountItem(
            surfaceId,
            views,
            arrayOf(null, null),
            arrayOf("Unused", "RCTView"),
        )
    val surface = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")

    val remaining = item.preallocateNextView(mountingManager)
    val secondPreallocated = surface.getViewExists(43)
    item.execute(mountingManager)

    assertThat(remaining).isTrue()
    assertThat(secondPreallocated).isFalse()
    assertThat(surface.getView(42).alpha).isEqualTo(0.4f)
    assertThat(surface.getView(43).alpha).isEqualTo(0.6f)
  }

  /** Subclasses may override updateProperties, so they get the records as a map. */
  @Test
  fun subclassedViewManagerGetsTheRecordsAsAMap() {
    val manager = RecordingReactViewManager()
    val mountingManager = startSurface(manager)
    val create =
        intArrayOf(IntBufferBatchMountItem.INSTRUCTION_CREATE_BINARY, 0, 42, 1, 2) + opacity(0.4f)

    IntBufferBatchMountItem(surfaceId, create, arrayOf(null, null), arrayOf("RCTView"), 1)
        .execute(mountingManager)

    assertThat(manager.updatedKeys).containsExactly("opacity")
    val view = mountingManager.getSurfaceManagerEnforced(surfaceId, "test").getView(42)
    assertThat(view.alpha).isEqualTo(0.4f)
  }

  /** Managers without a binary switch get enum strings and single-key transform operations. */
  @Test
  fun recordsDecodeToTheMapPropsTwoSends() {
    val records =
        intArrayOf(
            BinaryPropIds.View.POINTER_EVENTS shl 8 or BinaryProps.INT,
            2,
            BinaryPropIds.View.TRANSFORM shl 8 or BinaryProps.ARRAY,
            4,
            8,
            BinaryProps.INT,
            BinaryPropIds.TransformOperation.TRANSLATE_X,
            BinaryProps.PERCENT,
            50f.toRawBits(),
            BinaryProps.INT,
            BinaryPropIds.TransformOperation.SCALE,
            BinaryProps.FLOAT,
            2f.toRawBits(),
        )

    val props = BinaryProps.decode(records, 0, records.size, "RCTView")
    assertThat(props.getString("pointerEvents")).isEqualTo("box-none")
    val transform = checkNotNull(props.getArray("transform"))
    assertThat(transform.size()).isEqualTo(2)
    assertThat(transform.getMap(0)?.getString("translateX")).isEqualTo("50.0%")
    assertThat(transform.getMap(1)?.getDouble("scale")).isEqualTo(2.0)
  }

  @Test
  fun mapFallbackSkipsAComponentSection() {
    val records =
        opacity(0.5f) +
            intArrayOf(BinaryPropIds.COMPONENT_SECTION shl 8 or BinaryProps.RAW, 2, 7, 8)

    val props = BinaryProps.decode(records, 0, records.size, "RCTView")
    assertThat(props.toHashMap()).isEqualTo(mapOf("opacity" to 0.5))
  }

  @Test
  fun synchronousOpacityOverridePreservesRawSections() {
    val manager = RawSectionManager()
    val mountingManager = startSurface(manager)
    val surface = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")
    surface.createView("RCTView", 42, JavaOnlyMap(), null, null, true)
    val override = JavaOnlyMap.of("opacity", 0.9)
    surface.storeSynchronousMountPropsOverride(42, override)
    val records = opacity(0.2f) + intArrayOf(BinaryProps.RAW, 2, 7, 8)
    surface.updatePropsFromBinary(42, records, 0, records.size)
    assertThat(surface.getView(42).alpha).isEqualTo(0.9f)
    assertThat(manager.sections).containsExactly(listOf(7, 8))
    surface.getView(42).alpha = 0.3f
    val raw = intArrayOf(BinaryProps.RAW, 2, 9, 10)
    surface.updatePropsFromBinary(42, raw, 0, raw.size)
    assertThat(surface.getView(42).alpha).isEqualTo(0.3f)
    assertThat(manager.sections).containsExactly(listOf(7, 8), listOf(9, 10))
  }

  private class RawSectionManager : ReactViewManager() {
    val sections = mutableListOf<List<Int>>()

    override fun experimental_supportsBinaryProps(): Boolean = true

    override fun experimental_updatePropertiesFromBinary(
        view: ReactViewGroup,
        buffer: IntArray,
        start: Int,
        end: Int,
    ) {
      var i = start
      while (i < end) {
        val next = BinaryProps.next(buffer, i)
        if (BinaryProps.tag(buffer, i) == BinaryProps.RAW) {
          sections.add(buffer.slice(i + 2 until next))
        } else {
          super.experimental_updatePropertiesFromBinary(view, buffer, i, next)
        }
        i = next
      }
    }
  }

  @Test
  fun stateHookReceivesPropsOnCreateAndLaterStateUpdates() {
    val manager = PropsReadingManager()
    val mountingManager = startSurface(manager)
    val surface = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")
    val state = org.mockito.kotlin.mock<com.facebook.react.uimanager.StateWrapper>()
    val create =
        intArrayOf(IntBufferBatchMountItem.INSTRUCTION_CREATE_BINARY, 0, 42, 1, 2) + opacity(0.5f)
    IntBufferBatchMountItem(surfaceId, create, arrayOf(state, null), arrayOf("RCTView"), 1)
        .execute(mountingManager)
    surface.updateState(42, state)
    surface.createView(
        "RCTView",
        43,
        com.facebook.react.bridge.JavaOnlyMap.of("opacity", 0.5),
        state,
        null,
        true,
    )
    surface.updateState(43, state)
    assertThat(manager.values).containsExactly(0.5, 0.5, 0.5, 0.5)
    assertThat(manager.experimental_supportsBinaryProps()).isFalse()
  }

  @Test
  fun explicitlyOptedInStateHookUsesTheDirectPath() {
    val manager =
        object : ReactViewManager() {
          var updates = 0

          override fun experimental_supportsBinaryProps() = true

          override fun updateState(
              view: ReactViewGroup,
              props: ReactStylesDiffMap,
              stateWrapper: com.facebook.react.uimanager.StateWrapper,
          ): Any? {
            assertThat(props.toMap()).isEmpty()
            updates++
            return null
          }
        }
    val mountingManager = startSurface(manager)
    val state = org.mockito.kotlin.mock<com.facebook.react.uimanager.StateWrapper>()
    val create =
        intArrayOf(IntBufferBatchMountItem.INSTRUCTION_CREATE_BINARY, 0, 42, 1, 2) + opacity(0.5f)
    IntBufferBatchMountItem(surfaceId, create, arrayOf(state, null), arrayOf("RCTView"), 1)
        .execute(mountingManager)
    val surface = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")
    surface.updateState(42, state)
    assertThat(surface.getView(42).alpha).isEqualTo(0.5f)
    assertThat(manager.updates).isEqualTo(2)
  }

  private class PropsReadingManager : ReactViewManager() {
    val values = mutableListOf<Double>()

    override fun updateState(
        view: ReactViewGroup,
        props: ReactStylesDiffMap,
        stateWrapper: com.facebook.react.uimanager.StateWrapper,
    ): Any? {
      values.add(props.getDouble("opacity", -1.0))
      return null
    }
  }

  private class RecordingReactViewManager : ReactViewManager() {
    val updatedKeys = mutableListOf<String>()

    override fun updateProperties(viewToUpdate: ReactViewGroup, props: ReactStylesDiffMap) {
      updatedKeys.addAll(props.toMap().keys)
      super.updateProperties(viewToUpdate, props)
    }
  }

  @Test
  fun libraryCreationPreallocationAndStateUpdatesKeepTheBinarySentinelAndOwnedProps() {
    for (group in listOf(false, true)) {
      val manager = BinaryPropsLibraryManager(group)
      val mounting = startSurface(manager)
      val surface = mounting.getSurfaceManagerEnforced(surfaceId, "library")
      val first = BinaryPropsLibraryState("first")
      val records =
          BinaryPropsLibraryWire.raw(mapOf("label" to "created")) +
              BinaryPropsLibraryWire.point(7) +
              opacity(.4f)
      surface.preallocateViewFromBinary("BinaryLibrary", 42, records, 0, records.size, first, true)
      val view = surface.getView(42)
      val values = manager.values(view)
      val sentinel = values.lastStateProps
      assertThat(sentinel).isNotNull()
      assertThat(values.composed).isEqualTo("created:first:7:null")
      assertThat(values.extra).isEqualTo(values.composed)
      assertThat(values.afterCount).isEqualTo(1)
      surface.createViewFromBinary("BinaryLibrary", 42, records, 0, records.size, null, null, true)
      assertThat(values.afterCount).isEqualTo(1)
      records.fill(0)
      assertThat(values.data?.getInt("x")).isEqualTo(7)
      val update =
          BinaryPropsLibraryWire.raw(mapOf("label" to "updated")) + BinaryPropsLibraryWire.point(11)
      surface.updatePropsFromBinary(42, update, 0, update.size)
      assertThat(values.composed).isEqualTo("updated:first:11:null")
      assertThat(values.afterCount).isEqualTo(2)
      val second = BinaryPropsLibraryState("second")
      surface.updateState(42, second)
      assertThat(values.lastStateProps).isSameAs(sentinel)
      assertThat(values.state).isSameAs(second)
      assertThat(values.extra).isEqualTo("updated:second:11:null")
      assertThat(first.destroyed).isEqualTo(1)
      assertThat(values.afterCount).isEqualTo(2)
      val malformed = intArrayOf(512 shl 8 or 11, -1)
      surface.updatePropsFromBinary(99, malformed, 0, malformed.size)
      assertThat(values.afterCount).isEqualTo(2)
      mounting.stopSurface(surfaceId)
      assertThat(second.destroyed).isEqualTo(1)
    }
  }

  @Test
  fun aLibraryWithoutBinaryOptInReceivesItsMapHookAndBaseValues() {
    val manager = BinaryPropsLibraryManager(binary = false)
    val mounting = startSurface(manager)
    val surface = mounting.getSurfaceManagerEnforced(surfaceId, "library-map")
    val records = BinaryPropsLibraryWire.raw(mapOf("label" to "private")) + opacity(.3f)
    surface.createViewFromBinary("BinaryLibrary", 42, records, 0, records.size, null, null, true)
    val view = surface.getView(42)
    assertThat(view.alpha).isEqualTo(.3f)
    assertThat(manager.values(view).mapCount).isEqualTo(1)
    assertThat(manager.values(view).afterCount).isEqualTo(1)
    assertThat(manager.values(view).label).isNull()
    mounting.stopSurface(surfaceId)
  }
}
