/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.virtuallist

import com.facebook.react.module.annotations.ReactModule
import com.facebook.react.uimanager.ReactStylesDiffMap
import com.facebook.react.uimanager.StateWrapper
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.ViewGroupManager
import com.facebook.react.uimanager.ViewManagerDelegate
import com.facebook.react.viewmanagers.RNVirtualListSlotManagerDelegate
import com.facebook.react.viewmanagers.RNVirtualListSlotManagerInterface

@ReactModule(name = ReactVirtualListSlotViewManager.REACT_CLASS)
internal class ReactVirtualListSlotViewManager :
    ViewGroupManager<ReactVirtualListSlotView>(),
    RNVirtualListSlotManagerInterface<ReactVirtualListSlotView> {

  private val delegate: ViewManagerDelegate<ReactVirtualListSlotView> =
      RNVirtualListSlotManagerDelegate(this)

  override fun getDelegate(): ViewManagerDelegate<ReactVirtualListSlotView> = delegate

  override fun getName(): String = REACT_CLASS

  override fun createViewInstance(reactContext: ThemedReactContext): ReactVirtualListSlotView =
      ReactVirtualListSlotView(reactContext)

  override fun updateState(
      view: ReactVirtualListSlotView,
      props: ReactStylesDiffMap?,
      stateWrapper: StateWrapper?,
  ): Any? {
    view.stateWrapper = stateWrapper
    return null
  }

  override fun setSlotIndex(view: ReactVirtualListSlotView, value: Int) {
    view.slotIndex = value
  }

  override fun setBoundItemIndex(view: ReactVirtualListSlotView, value: Int) {
    if (view.boundItemIndex != value) {
      view.boundItemIndex = value
      view.resetMeasuredSize()
    }
  }

  override fun setHorizontal(view: ReactVirtualListSlotView, value: Boolean) {
    if (view.horizontal != value) {
      view.horizontal = value
      view.resetMeasuredSize()
    }
  }

  override fun onAfterUpdateTransaction(view: ReactVirtualListSlotView) {
    super.onAfterUpdateTransaction(view)
    view.notifyBindingUpdated()
  }

  companion object {
    const val REACT_CLASS: String = "RNVirtualListSlot"
  }
}
