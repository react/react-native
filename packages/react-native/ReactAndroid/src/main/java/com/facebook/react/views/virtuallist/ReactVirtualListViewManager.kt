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

  override fun setShowsVerticalScrollIndicator(view: ReactVirtualListView, value: Boolean) {
    view.setShowsVerticalScrollIndicator(value)
  }

  override fun scrollToIndex(view: ReactVirtualListView, index: Int, animated: Boolean) {
    view.scrollToIndex(index, animated)
  }

  override fun scrollToOffset(view: ReactVirtualListView, offset: Double, animated: Boolean) {
    view.scrollToOffset(offset, animated)
  }

  override fun getExportedCustomDirectEventTypeConstants(): MutableMap<String, Any> =
      (super.getExportedCustomDirectEventTypeConstants() ?: mutableMapOf()).apply {
        put("topBindSlots", mapOf("registrationName" to "onBindSlots"))
        put("topScroll", mapOf("registrationName" to "onScroll"))
        put("topEndReached", mapOf("registrationName" to "onEndReached"))
      }

  companion object {
    const val REACT_CLASS: String = "RNVirtualList"
  }
}
