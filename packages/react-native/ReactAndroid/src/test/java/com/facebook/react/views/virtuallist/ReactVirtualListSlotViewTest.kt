/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.virtuallist

import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ReactVirtualListSlotViewTest {

  private lateinit var themedContext: ThemedReactContext
  private val slotManager = ReactVirtualListSlotViewManager()
  private val listManager = ReactVirtualListViewManager()

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val context = createTestReactApplicationContext(RuntimeEnvironment.getApplication())
    themedContext = ThemedReactContext(context, context, null, -1)
  }

  @Test
  fun verticalSlot_maintainsViewportYInvariantAcrossShadowTopUpdates() {
    val slot = ReactVirtualListSlotView(themedContext)
    slot.layout(0, 0, 360, 120)
    assertThat(slot.measuredItemSize).isEqualTo(120)

    slot.setDesiredViewportPos(250f, isHorizontal = false)
    assertThat(slot.top + slot.translationY).isEqualTo(250f)

    // Fabric commits content-space top = 5000px from RNVirtualListSlotState.
    // onLayout must adjust translationY so rendered Y stays at 250px (no double offset).
    slot.layout(0, 5000, 360, 5120)
    assertThat(slot.translationY).isEqualTo(-4750f)
    assertThat(slot.top + slot.translationY).isEqualTo(250f)
  }

  @Test
  fun horizontalSlot_measuresWidthAndMaintainsViewportXInvariant() {
    val slot = ReactVirtualListSlotView(themedContext)
    slotManager.setHorizontal(slot, true)
    slot.layout(0, 0, 180, 200)
    assertThat(slot.measuredItemSize).isEqualTo(180)

    slot.setDesiredViewportPos(90f, isHorizontal = true)
    assertThat(slot.left + slot.translationX).isEqualTo(90f)
    assertThat(slot.translationY).isEqualTo(0f)

    slot.layout(1200, 0, 1380, 200)
    assertThat(slot.translationX).isEqualTo(-1110f)
    assertThat(slot.left + slot.translationX).isEqualTo(90f)
  }

  @Test
  fun rebindingSlot_resetsMeasuredSizeToAvoidStaleHeights() {
    val slot = ReactVirtualListSlotView(themedContext)
    slotManager.setSlotIndex(slot, 0)
    slotManager.setBoundItemIndex(slot, 5)
    slot.layout(0, 0, 360, 240)
    assertThat(slot.measuredItemSize).isEqualTo(240)

    // Rebinding to a new item index must reset measuredItemSize until re-laid out.
    slotManager.setBoundItemIndex(slot, 12)
    assertThat(slot.measuredItemSize).isEqualTo(ReactVirtualListSlotView.UNMEASURED_SIZE)

    slot.layout(0, 0, 360, 95)
    assertThat(slot.measuredItemSize).isEqualTo(95)
  }

  @Test
  fun stickySlot_togglesTranslationZ() {
    val slot = ReactVirtualListSlotView(themedContext)
    assertThat(slot.translationZ).isEqualTo(0f)

    slot.setSticky(true)
    assertThat(slot.translationZ).isGreaterThan(0f)

    slot.setSticky(false)
    assertThat(slot.translationZ).isEqualTo(0f)
  }

  @Test
  fun listViewManager_exportsAllExpectedDirectEventTypes() {
    val constants = listManager.getExportedCustomDirectEventTypeConstants()
    assertThat(constants.keys)
        .contains(
            "topBindSlots",
            "topScroll",
            "topScrollBeginDrag",
            "topScrollEndDrag",
            "topMomentumScrollBegin",
            "topMomentumScrollEnd",
            "topEndReached",
            "topStartReached",
            "topVisibleRangeChange",
        )
  }

  @Test
  fun bindSlotsEvent_isNonCoalescableAndPreservesSyncFlag() {
    val syncEvent =
        VirtualListBindSlotsEvent(
            surfaceId = 1,
            viewTag = 10,
            slotIndices = intArrayOf(0, 1),
            itemIndices = intArrayOf(20, 21),
            count = 2,
            synchronous = true,
        )
    assertThat(syncEvent.getEventName()).isEqualTo("topBindSlots")
    assertThat(syncEvent.canCoalesce()).isFalse()
    assertThat(syncEvent.internal_experimental_isSynchronous()).isTrue()

    val asyncEvent =
        VirtualListBindSlotsEvent(
            surfaceId = 1,
            viewTag = 10,
            slotIndices = intArrayOf(2),
            itemIndices = intArrayOf(22),
            count = 1,
            synchronous = false,
        )
    assertThat(asyncEvent.canCoalesce()).isFalse()
    assertThat(asyncEvent.internal_experimental_isSynchronous()).isFalse()
  }

  @Test
  fun axisSwitch_resetsMeasuredSizeAndClearsStaleCrossAxisTranslation() {
    val slot = ReactVirtualListSlotView(themedContext)
    slot.layout(0, 0, 360, 140)
    slot.setDesiredViewportPos(300f, isHorizontal = false)
    assertThat(slot.measuredItemSize).isEqualTo(140)
    assertThat(slot.translationY).isEqualTo(300f)

    // Switch vertical -> horizontal: measuredItemSize resets and translationY clears on horizontal position.
    slotManager.setHorizontal(slot, true)
    assertThat(slot.measuredItemSize).isEqualTo(ReactVirtualListSlotView.UNMEASURED_SIZE)

    slot.layout(0, 0, 220, 640)
    assertThat(slot.measuredItemSize).isEqualTo(220)
    slot.setDesiredViewportPos(150f, isHorizontal = true)
    assertThat(slot.translationX).isEqualTo(150f)
    assertThat(slot.translationY).isEqualTo(0f)
  }

  @Test
  fun slotRebindWithSameIndex_preservesMeasuredSize() {
    val slot = ReactVirtualListSlotView(themedContext)
    slotManager.setSlotIndex(slot, 2)
    slotManager.setBoundItemIndex(slot, 7)
    slot.layout(0, 0, 360, 185)
    assertThat(slot.measuredItemSize).isEqualTo(185)

    // Setting the exact same boundItemIndex again must NOT discard measuredItemSize.
    slotManager.setBoundItemIndex(slot, 7)
    assertThat(slot.measuredItemSize).isEqualTo(185)
  }

  @Test
  fun rebindingToSameHeightItemWithoutOnLayout_adoptsExistingSize() {
    val slot = ReactVirtualListSlotView(themedContext)
    slotManager.setSlotIndex(slot, 1)
    slotManager.setBoundItemIndex(slot, 3)
    slot.layout(0, 0, 360, 52)
    assertThat(slot.measuredItemSize).isEqualTo(52)

    // Recycle slot to item 19 with identical height: Fabric omits UPDATE_LAYOUT,
    // so onLayout never fires. adoptCurrentLayoutSizeIfUnmeasured() must recover 52.
    slotManager.setBoundItemIndex(slot, 19)
    assertThat(slot.measuredItemSize).isEqualTo(ReactVirtualListSlotView.UNMEASURED_SIZE)
    assertThat(slot.adoptCurrentLayoutSizeIfUnmeasured()).isEqualTo(52)
    assertThat(slot.measuredItemSize).isEqualTo(52)
  }

  @Test
  fun scrollLifecycleEvents_preserveNamesAndCoalescingFlags() {
    val scrollEvent =
        VirtualListScrollEvent(
            surfaceId = 1,
            viewTag = 42,
            scrollEventName = "topScroll",
            scrollX = 0.0,
            scrollY = 300.0,
            contentWidth = 360.0,
            contentHeight = 3000.0,
            viewportWidth = 360.0,
            viewportHeight = 640.0,
            coalescable = true,
        )
    assertThat(scrollEvent.getEventName()).isEqualTo("topScroll")
    assertThat(scrollEvent.canCoalesce()).isTrue()

    val beginDragEvent =
        VirtualListScrollEvent(
            surfaceId = 1,
            viewTag = 42,
            scrollEventName = "topScrollBeginDrag",
            scrollX = 0.0,
            scrollY = 0.0,
            contentWidth = 360.0,
            contentHeight = 3000.0,
            viewportWidth = 360.0,
            viewportHeight = 640.0,
            coalescable = false,
        )
    assertThat(beginDragEvent.getEventName()).isEqualTo("topScrollBeginDrag")
    assertThat(beginDragEvent.canCoalesce()).isFalse()
  }

  @Test
  fun boundaryAndRangeEvents_haveExpectedNames() {
    val endEvent = VirtualListEndReachedEvent(surfaceId = 1, viewTag = 7, distanceFromEnd = 64.0)
    val startEvent =
        VirtualListStartReachedEvent(surfaceId = 1, viewTag = 7, distanceFromStart = 16.0)
    val rangeEvent =
        VirtualListVisibleRangeEvent(
            surfaceId = 1,
            viewTag = 7,
            firstVisibleIndex = 3,
            lastVisibleIndex = 9,
        )
    assertThat(endEvent.getEventName()).isEqualTo("topEndReached")
    assertThat(startEvent.getEventName()).isEqualTo("topStartReached")
    assertThat(rangeEvent.getEventName()).isEqualTo("topVisibleRangeChange")
  }
}
