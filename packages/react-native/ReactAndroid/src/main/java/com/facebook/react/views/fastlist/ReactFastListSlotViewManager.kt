/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.fastlist

import com.facebook.react.module.annotations.ReactModule
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.ViewManagerDelegate
import com.facebook.react.uimanager.annotations.ReactProp
import com.facebook.react.viewmanagers.RNVirtualListSlotManagerDelegate
import com.facebook.react.viewmanagers.RNVirtualListSlotManagerInterface
import com.facebook.react.views.view.ReactClippingViewManager

@ReactModule(name = ReactFastListSlotViewManager.REACT_CLASS)
public class ReactFastListSlotViewManager :
    ReactClippingViewManager<ReactFastListSlotView>(),
    RNVirtualListSlotManagerInterface<ReactFastListSlotView> {

  private val _delegate: ViewManagerDelegate<ReactFastListSlotView> =
      RNVirtualListSlotManagerDelegate(this)

  override fun getDelegate(): ViewManagerDelegate<ReactFastListSlotView> = _delegate

  override fun getName(): String = REACT_CLASS

  override fun createViewInstance(reactContext: ThemedReactContext): ReactFastListSlotView =
      ReactFastListSlotView(reactContext)

  @ReactProp(name = "slotIndex", defaultInt = ReactFastListSlotView.UNSET_SLOT_INDEX)
  override fun setSlotIndex(view: ReactFastListSlotView, value: Int) {
    if (view.slotIndex != value) {
      view.slotIndex = value
      view.notifyBindingUpdated()
    }
  }

  @ReactProp(name = "itemIndex", defaultInt = ReactFastListSlotView.INVALID_ITEM_INDEX)
  override fun setItemIndex(view: ReactFastListSlotView, value: Int) {
    if (view.itemIndex != value) {
      view.itemIndex = value
      // Clear cached height from the previous item so onLayout always reports this item's true
      // height after UPDATE_LAYOUT runs (never polluting measuredHeights with the old item).
      view.measuredSlotHeight = ReactFastListSlotView.UNMEASURED_HEIGHT
      view.notifyBindingUpdated()
    }
  }

  override fun prepareToRecycleView(
      reactContext: ThemedReactContext,
      view: ReactFastListSlotView,
  ): ReactFastListSlotView? {
    view.recycleView()
    return super.prepareToRecycleView(reactContext, view)
  }

  public companion object {
    public const val REACT_CLASS: String = "RNVirtualListSlot"
  }
}
