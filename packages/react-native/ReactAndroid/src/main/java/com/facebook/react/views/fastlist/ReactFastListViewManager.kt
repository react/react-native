/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.fastlist

import com.facebook.react.bridge.ReadableArray
import com.facebook.react.module.annotations.ReactModule
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.ViewManagerDelegate
import com.facebook.react.uimanager.annotations.ReactProp
import com.facebook.react.viewmanagers.RNVirtualListManagerDelegate
import com.facebook.react.viewmanagers.RNVirtualListManagerInterface
import com.facebook.react.views.scroll.ScrollEventType
import com.facebook.react.views.view.ReactClippingViewManager

@ReactModule(name = ReactFastListViewManager.REACT_CLASS)
public class ReactFastListViewManager :
    ReactClippingViewManager<ReactFastListView>(),
    RNVirtualListManagerInterface<ReactFastListView> {

  private val _delegate: ViewManagerDelegate<ReactFastListView> = RNVirtualListManagerDelegate(this)

  override fun getDelegate(): ViewManagerDelegate<ReactFastListView> = _delegate

  override fun getName(): String = REACT_CLASS

  override fun createViewInstance(reactContext: ThemedReactContext): ReactFastListView =
      ReactFastListView(reactContext)

  @ReactProp(name = "itemCount")
  override fun setItemCount(view: ReactFastListView, value: Int) {
    view.setItemCount(value)
  }

  @ReactProp(name = "itemTypes")
  override fun setItemTypes(view: ReactFastListView, value: ReadableArray?) {
    view.setItemTypes(value)
  }

  @ReactProp(name = "estimatedItemSize", defaultFloat = 200f)
  override fun setEstimatedItemSize(view: ReactFastListView, value: Float) {
    view.setEstimatedItemSize(value)
  }

  @ReactProp(name = "poolSize", defaultInt = 32)
  override fun setPoolSize(view: ReactFastListView, value: Int) {
    view.setPoolSize(value)
  }

  @ReactProp(name = "contentPaddingTop", defaultFloat = 0f)
  override fun setContentPaddingTop(view: ReactFastListView, value: Float) {
    view.setContentPaddingTop(value)
  }

  @ReactProp(name = "contentPaddingBottom", defaultFloat = 0f)
  override fun setContentPaddingBottom(view: ReactFastListView, value: Float) {
    view.setContentPaddingBottom(value)
  }

  @ReactProp(name = "showsVerticalScrollIndicator", defaultBoolean = true)
  override fun setShowsVerticalScrollIndicator(view: ReactFastListView, value: Boolean) {
    view.setShowsVerticalScrollIndicator(value)
  }

  @ReactProp(name = "scrollEnabled", defaultBoolean = true)
  override fun setScrollEnabled(view: ReactFastListView, value: Boolean) {
    view.setScrollEnabled(value)
  }

  @ReactProp(name = "hasHeader", defaultBoolean = false)
  override fun setHasHeader(view: ReactFastListView, value: Boolean) {
    view.setHasHeader(value)
  }

  @ReactProp(name = "hasFooter", defaultBoolean = false)
  override fun setHasFooter(view: ReactFastListView, value: Boolean) {
    view.setHasFooter(value)
  }

  @ReactProp(name = "hasJsScrollListener", defaultBoolean = false)
  override fun setHasJsScrollListener(view: ReactFastListView, value: Boolean) {
    view.setHasJsScrollListener(value)
  }

  @ReactProp(name = "scrollEventThrottle", defaultInt = 1)
  override fun setScrollEventThrottle(view: ReactFastListView, value: Int) {
    view.setScrollEventThrottle(value)
  }

  override fun scrollToOffset(view: ReactFastListView, offset: Float, animated: Boolean) {
    view.scrollToOffset(offset, animated)
  }

  override fun scrollToIndex(
      view: ReactFastListView,
      index: Int,
      viewPosition: Float,
      viewOffset: Float,
      animated: Boolean,
  ) {
    view.scrollToIndex(index, viewPosition, viewOffset, animated)
  }

  override fun flashScrollIndicators(view: ReactFastListView) {
    view.flashScrollIndicators()
  }

  override fun getExportedCustomDirectEventTypeConstants(): MutableMap<String, Any> {
    val base = super.getExportedCustomDirectEventTypeConstants() ?: HashMap()
    base.putAll(
        mapOf(
            "topBindSlots" to mapOf("registrationName" to "onBindSlots"),
            ScrollEventType.getJSEventName(ScrollEventType.SCROLL) to
                mapOf("registrationName" to "onScroll"),
            ScrollEventType.getJSEventName(ScrollEventType.BEGIN_DRAG) to
                mapOf("registrationName" to "onScrollBeginDrag"),
            ScrollEventType.getJSEventName(ScrollEventType.END_DRAG) to
                mapOf("registrationName" to "onScrollEndDrag"),
            ScrollEventType.getJSEventName(ScrollEventType.MOMENTUM_BEGIN) to
                mapOf("registrationName" to "onMomentumScrollBegin"),
            ScrollEventType.getJSEventName(ScrollEventType.MOMENTUM_END) to
                mapOf("registrationName" to "onMomentumScrollEnd"),
        ),
    )
    return base
  }

  public companion object {
    public const val REACT_CLASS: String = "RNVirtualList"
  }
}
