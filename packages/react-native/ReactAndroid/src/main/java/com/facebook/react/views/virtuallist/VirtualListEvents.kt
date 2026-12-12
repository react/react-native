/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.virtuallist

import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.WritableMap
import com.facebook.react.uimanager.PixelUtil.pxToDp
import com.facebook.react.uimanager.events.Event

internal class VirtualListBindSlotsEvent(
    surfaceId: Int,
    viewTag: Int,
    private val slotIndices: IntArray,
    private val itemIndices: IntArray,
    private val count: Int,
    private val synchronous: Boolean,
) : Event<VirtualListBindSlotsEvent>(surfaceId, viewTag) {

  override fun getEventName(): String = "topBindSlots"

  override fun canCoalesce(): Boolean = false

  override fun experimental_isSynchronous(): Boolean = synchronous

  override fun getEventData(): WritableMap {
    val slots = Arguments.createArray()
    val items = Arguments.createArray()
    for (i in 0 until count) {
      slots.pushInt(slotIndices[i])
      items.pushInt(itemIndices[i])
    }
    return Arguments.createMap().apply {
      putArray("slotIndices", slots)
      putArray("itemIndices", items)
      putBoolean("synchronous", synchronous)
    }
  }
}

internal class VirtualListScrollEvent(
    surfaceId: Int,
    viewTag: Int,
    private val scrollEventName: String,
    private val scrollX: Double,
    private val scrollY: Double,
    private val contentWidth: Double,
    private val contentHeight: Double,
    private val viewportWidth: Double,
    private val viewportHeight: Double,
    private val coalescable: Boolean = true,
) : Event<VirtualListScrollEvent>(surfaceId, viewTag) {

  override fun getEventName(): String = scrollEventName

  override fun canCoalesce(): Boolean = coalescable

  override fun getEventData(): WritableMap =
      Arguments.createMap().apply {
        putMap(
            "contentOffset",
            Arguments.createMap().apply {
              putDouble("x", scrollX.toFloat().pxToDp().toDouble())
              putDouble("y", scrollY.toFloat().pxToDp().toDouble())
            },
        )
        putMap(
            "contentSize",
            Arguments.createMap().apply {
              putDouble("width", contentWidth.toFloat().pxToDp().toDouble())
              putDouble("height", contentHeight.toFloat().pxToDp().toDouble())
            },
        )
        putMap(
            "layoutMeasurement",
            Arguments.createMap().apply {
              putDouble("width", viewportWidth.toFloat().pxToDp().toDouble())
              putDouble("height", viewportHeight.toFloat().pxToDp().toDouble())
            },
        )
      }
}

internal class VirtualListEndReachedEvent(
    surfaceId: Int,
    viewTag: Int,
    private val distanceFromEnd: Double,
) : Event<VirtualListEndReachedEvent>(surfaceId, viewTag) {

  override fun getEventName(): String = "topEndReached"

  override fun canCoalesce(): Boolean = true

  override fun getEventData(): WritableMap =
      Arguments.createMap().apply {
        putDouble("distanceFromEnd", distanceFromEnd.toFloat().pxToDp().toDouble())
      }
}

internal class VirtualListStartReachedEvent(
    surfaceId: Int,
    viewTag: Int,
    private val distanceFromStart: Double,
) : Event<VirtualListStartReachedEvent>(surfaceId, viewTag) {

  override fun getEventName(): String = "topStartReached"

  override fun canCoalesce(): Boolean = true

  override fun getEventData(): WritableMap =
      Arguments.createMap().apply {
        putDouble("distanceFromStart", distanceFromStart.toFloat().pxToDp().toDouble())
      }
}

internal class VirtualListVisibleRangeEvent(
    surfaceId: Int,
    viewTag: Int,
    private val firstVisibleIndex: Int,
    private val lastVisibleIndex: Int,
) : Event<VirtualListVisibleRangeEvent>(surfaceId, viewTag) {

  override fun getEventName(): String = "topVisibleRangeChange"

  override fun canCoalesce(): Boolean = true

  override fun getEventData(): WritableMap =
      Arguments.createMap().apply {
        putInt("firstVisibleIndex", firstVisibleIndex)
        putInt("lastVisibleIndex", lastVisibleIndex)
      }
}
