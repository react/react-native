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
import com.facebook.react.uimanager.ViewDefaults
import com.facebook.react.uimanager.ViewManagersPropertyCache
import com.facebook.react.uimanager.ViewProps

/**
 * Sets the props of [ReactTextViewManager] with direct calls, where the default delegate finds each
 * setter by reflection.
 */
internal class ReactTextViewManagerDelegate(viewManager: ReactTextViewManager) :
    BaseViewManagerDelegate<ReactTextView, ReactTextViewManager>(viewManager),
    AnnotatedPropsDelegate {

  override fun setProperty(view: ReactTextView, propName: String, value: Any?) {
    // Name the prop and the manager when a value has the wrong type or a setter throws, as
    // the reflective setters do
    try {
      when (propName) {
        "overflow" -> mViewManager.setOverflow(view, value as String?)
        "accessible" -> mViewManager.setAccessible(view, value as Boolean? ?: false)
        ViewProps.NUMBER_OF_LINES ->
            mViewManager.setNumberOfLines(
                view,
                (value as Double?)?.toInt() ?: ViewDefaults.NUMBER_OF_LINES,
            )
        ViewProps.ELLIPSIZE_MODE -> mViewManager.setEllipsizeMode(view, value as String?)
        ViewProps.ADJUSTS_FONT_SIZE_TO_FIT ->
            mViewManager.setAdjustFontSizeToFit(view, value as Boolean? ?: false)
        ViewProps.FONT_SIZE -> mViewManager.setFontSize(view, (value as Double?)?.toFloat() ?: 0f)
        ViewProps.LETTER_SPACING ->
            mViewManager.setLetterSpacing(view, (value as Double?)?.toFloat() ?: 0f)
        ViewProps.TEXT_ALIGN_VERTICAL -> mViewManager.setTextAlignVertical(view, value as String?)
        "selectable" -> mViewManager.setSelectable(view, value as Boolean? ?: false)
        "selectionColor" ->
            mViewManager.setSelectionColor(
                view,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        "android_hyphenationFrequency" ->
            mViewManager.setAndroidHyphenationFrequency(view, value as String?)
        "lineBreak" -> mViewManager.setLineBreak(view, value as String?)
        "wordBreak" -> mViewManager.setWordBreak(view, value as String?)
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
        "borderColor" ->
            mViewManager.setBorderColor(
                view,
                0,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        "borderLeftColor" ->
            mViewManager.setBorderColor(
                view,
                1,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        "borderRightColor" ->
            mViewManager.setBorderColor(
                view,
                2,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        "borderTopColor" ->
            mViewManager.setBorderColor(
                view,
                3,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        "borderBottomColor" ->
            mViewManager.setBorderColor(
                view,
                4,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.INCLUDE_FONT_PADDING ->
            mViewManager.setIncludeFontPadding(view, value as Boolean? ?: true)
        "disabled" -> mViewManager.setDisabled(view, value as Boolean? ?: false)
        "dataDetectorType" -> mViewManager.setDataDetectorType(view, value as String?)
        else -> super.setProperty(view, propName, value)
      }
    } catch (e: Exception) {
      throw ViewManagersPropertyCache.viewPropException(propName, mViewManager, e)
    }
  }

  override fun receiveCommand(view: ReactTextView, commandName: String, args: ReadableArray): Unit =
      Unit
}
