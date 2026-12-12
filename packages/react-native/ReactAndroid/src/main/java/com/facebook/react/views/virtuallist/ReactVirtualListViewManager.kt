/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.virtuallist

import com.facebook.react.bridge.ReadableArray
import com.facebook.react.module.annotations.ReactModule
import com.facebook.react.uimanager.ReactStylesDiffMap
import com.facebook.react.uimanager.StateWrapper
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.ViewGroupManager
import com.facebook.react.uimanager.ViewManagerDelegate
import com.facebook.react.viewmanagers.RNVirtualListManagerDelegate
import com.facebook.react.viewmanagers.RNVirtualListManagerInterface

@ReactModule(name = ReactVirtualListViewManager.REACT_CLASS)
internal class ReactVirtualListViewManager :
    ViewGroupManager<ReactVirtualListView>(), RNVirtualListManagerInterface<ReactVirtualListView> {

  private val delegate: ViewManagerDelegate<ReactVirtualListView> =
      RNVirtualListManagerDelegate(this)

  override fun getDelegate(): ViewManagerDelegate<ReactVirtualListView> = delegate

  override fun getName(): String = REACT_CLASS

  override fun createViewInstance(reactContext: ThemedReactContext): ReactVirtualListView =
      ReactVirtualListView(reactContext)

  override fun updateState(
      view: ReactVirtualListView,
      props: ReactStylesDiffMap?,
      stateWrapper: StateWrapper?,
  ): Any? {
    view.stateWrapper = stateWrapper
    return null
  }

  override fun setItemCount(view: ReactVirtualListView, value: Int) {
    view.setItemCount(value)
  }

  override fun setItemKeys(view: ReactVirtualListView, value: ReadableArray?) {
    if (value == null || value.size() == 0) {
      view.setItemKeys(null)
      return
    }
    val keys = Array(value.size()) { i -> value.getString(i) ?: "" }
    view.setItemKeys(keys)
  }

  override fun setItemTypes(view: ReactVirtualListView, value: ReadableArray?) {
    if (value == null || value.size() == 0) {
      view.setItemTypes(null)
      return
    }
    val types = IntArray(value.size()) { i -> value.getInt(i) }
    view.setItemTypes(types)
  }

  override fun setStickyHeaderIndices(view: ReactVirtualListView, value: ReadableArray?) {
    if (value == null || value.size() == 0) {
      view.setStickyHeaderIndices(null)
      return
    }
    val indices = IntArray(value.size()) { i -> value.getInt(i) }
    view.setStickyHeaderIndices(indices)
  }

  override fun setSlotCount(view: ReactVirtualListView, value: Int) {
    view.setSlotCount(value)
  }

  override fun setEstimatedItemHeight(view: ReactVirtualListView, value: Float) {
    view.setEstimatedItemHeightDp(value)
  }

  override fun setPrefetchDistance(view: ReactVirtualListView, value: Float) {
    view.setPrefetchDistanceDp(value)
  }

  override fun setContentInsetTop(view: ReactVirtualListView, value: Float) {
    view.setContentInsetTopDp(value)
  }

  override fun setContentInsetBottom(view: ReactVirtualListView, value: Float) {
    view.setContentInsetBottomDp(value)
  }

  override fun setHorizontal(view: ReactVirtualListView, value: Boolean) {
    view.setHorizontal(value)
  }

  override fun setScrollEnabled(view: ReactVirtualListView, value: Boolean) {
    view.setScrollEnabled(value)
  }

  override fun setShowsVerticalScrollIndicator(view: ReactVirtualListView, value: Boolean) {
    view.setShowsVerticalScrollIndicator(value)
  }

  override fun setShowsHorizontalScrollIndicator(view: ReactVirtualListView, value: Boolean) {
    view.setShowsHorizontalScrollIndicator(value)
  }

  override fun setEndReachedThreshold(view: ReactVirtualListView, value: Float) {
    view.setEndReachedThreshold(value)
  }

  override fun setStartReachedThreshold(view: ReactVirtualListView, value: Float) {
    view.setStartReachedThreshold(value)
  }

  override fun scrollToIndex(
      view: ReactVirtualListView,
      index: Int,
      viewPosition: Double,
      viewOffset: Double,
      animated: Boolean,
  ) {
    view.scrollToIndex(index, viewPosition, viewOffset, animated)
  }

  override fun scrollToOffset(view: ReactVirtualListView, offset: Double, animated: Boolean) {
    view.scrollToOffset(offset, animated)
  }

  override fun getExportedCustomDirectEventTypeConstants(): MutableMap<String, Any> =
      (super.getExportedCustomDirectEventTypeConstants() ?: mutableMapOf()).apply {
        put("topBindSlots", mapOf("registrationName" to "onBindSlots"))
        put("topScroll", mapOf("registrationName" to "onScroll"))
        put("topScrollBeginDrag", mapOf("registrationName" to "onScrollBeginDrag"))
        put("topScrollEndDrag", mapOf("registrationName" to "onScrollEndDrag"))
        put("topMomentumScrollBegin", mapOf("registrationName" to "onMomentumScrollBegin"))
        put("topMomentumScrollEnd", mapOf("registrationName" to "onMomentumScrollEnd"))
        put("topEndReached", mapOf("registrationName" to "onEndReached"))
        put("topStartReached", mapOf("registrationName" to "onStartReached"))
        put("topVisibleRangeChange", mapOf("registrationName" to "onVisibleRangeChange"))
      }

  companion object {
    const val REACT_CLASS: String = "RNVirtualList"
  }
}
