/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import com.facebook.react.bridge.ColorPropConverter
import com.facebook.react.bridge.DynamicFromObject
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.uimanager.AnnotatedPropsDelegate
import com.facebook.react.uimanager.BaseViewManagerDelegate
import com.facebook.react.uimanager.ViewManagersPropertyCache
import com.facebook.react.uimanager.ViewProps

/**
 * Sets the props of [PreparedLayoutTextViewManager] with direct calls, where the default delegate
 * finds each setter by reflection.
 */
internal class PreparedLayoutTextViewManagerDelegate(viewManager: PreparedLayoutTextViewManager) :
    BaseViewManagerDelegate<PreparedLayoutTextView, PreparedLayoutTextViewManager>(viewManager),
    AnnotatedPropsDelegate {

  override fun setProperty(view: PreparedLayoutTextView, propName: String, value: Any?) {
    // Name the prop and the manager when a value has the wrong type or a setter throws, as
    // the reflective setters do
    try {
      when (propName) {
        "overflow" -> mViewManager.setOverflow(view, value as String?)
        "accessible" -> mViewManager.setAccessible(view, value as Boolean? ?: false)
        "selectable" -> mViewManager.setSelectable(view, value as Boolean? ?: false)
        "selectionColor" ->
            mViewManager.setSelectionColor(
                view,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.BORDER_RADIUS -> mViewManager.setBorderRadius(view, 0, DynamicFromObject(value))
        ViewProps.BORDER_TOP_LEFT_RADIUS ->
            mViewManager.setBorderRadius(view, 1, DynamicFromObject(value))
        ViewProps.BORDER_TOP_RIGHT_RADIUS ->
            mViewManager.setBorderRadius(view, 2, DynamicFromObject(value))
        ViewProps.BORDER_BOTTOM_RIGHT_RADIUS ->
            mViewManager.setBorderRadius(view, 3, DynamicFromObject(value))
        ViewProps.BORDER_BOTTOM_LEFT_RADIUS ->
            mViewManager.setBorderRadius(view, 4, DynamicFromObject(value))
        "borderStyle" -> mViewManager.setBorderStyle(view, value as String?)
        ViewProps.BORDER_WIDTH ->
            mViewManager.setBorderWidth(view, 0, (value as Double?)?.toFloat() ?: Float.NaN)
        ViewProps.BORDER_LEFT_WIDTH ->
            mViewManager.setBorderWidth(view, 1, (value as Double?)?.toFloat() ?: Float.NaN)
        ViewProps.BORDER_RIGHT_WIDTH ->
            mViewManager.setBorderWidth(view, 2, (value as Double?)?.toFloat() ?: Float.NaN)
        ViewProps.BORDER_TOP_WIDTH ->
            mViewManager.setBorderWidth(view, 3, (value as Double?)?.toFloat() ?: Float.NaN)
        ViewProps.BORDER_BOTTOM_WIDTH ->
            mViewManager.setBorderWidth(view, 4, (value as Double?)?.toFloat() ?: Float.NaN)
        ViewProps.BORDER_START_WIDTH ->
            mViewManager.setBorderWidth(view, 5, (value as Double?)?.toFloat() ?: Float.NaN)
        ViewProps.BORDER_END_WIDTH ->
            mViewManager.setBorderWidth(view, 6, (value as Double?)?.toFloat() ?: Float.NaN)
        ViewProps.BORDER_COLOR -> setBorderColor(view, 0, value)
        ViewProps.BORDER_LEFT_COLOR -> setBorderColor(view, 1, value)
        ViewProps.BORDER_RIGHT_COLOR -> setBorderColor(view, 2, value)
        ViewProps.BORDER_TOP_COLOR -> setBorderColor(view, 3, value)
        ViewProps.BORDER_BOTTOM_COLOR -> setBorderColor(view, 4, value)
        ViewProps.BORDER_START_COLOR -> setBorderColor(view, 5, value)
        ViewProps.BORDER_END_COLOR -> setBorderColor(view, 6, value)
        ViewProps.BORDER_BLOCK_COLOR -> setBorderColor(view, 7, value)
        ViewProps.BORDER_BLOCK_END_COLOR -> setBorderColor(view, 8, value)
        ViewProps.BORDER_BLOCK_START_COLOR -> setBorderColor(view, 9, value)
        "disabled" -> mViewManager.setDisabled(view, value as Boolean? ?: false)
        else -> super.setProperty(view, propName, value)
      }
    } catch (e: Exception) {
      throw ViewManagersPropertyCache.viewPropException(propName, mViewManager, e)
    }
  }

  private fun setBorderColor(view: PreparedLayoutTextView, index: Int, value: Any?) {
    mViewManager.setBorderColor(
        view,
        index,
        value?.let { ColorPropConverter.getColor(it, view.context) },
    )
  }

  override fun receiveCommand(
      view: PreparedLayoutTextView,
      commandName: String,
      args: ReadableArray,
  ): Unit = Unit
}
