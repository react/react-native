/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.view

import android.view.View
import com.facebook.react.bridge.ColorPropConverter
import com.facebook.react.bridge.DynamicFromObject
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.uimanager.AnnotatedPropsDelegate
import com.facebook.react.uimanager.BaseViewManagerDelegate
import com.facebook.react.uimanager.ReactClippingViewGroupHelper
import com.facebook.react.uimanager.ViewManagersPropertyCache
import com.facebook.react.uimanager.ViewProps

/**
 * Sets the props of [ReactViewManager] with direct calls, where the default delegate finds each
 * setter by reflection.
 */
internal class ReactViewManagerDelegate(viewManager: ReactViewManager) :
    BaseViewManagerDelegate<ReactViewGroup, ReactViewManager>(viewManager), AnnotatedPropsDelegate {

  @Suppress("DEPRECATION")
  override fun setProperty(view: ReactViewGroup, propName: String, value: Any?) {
    // Name the prop and the manager when a value has the wrong type or a setter throws, as
    // the reflective setters do
    try {
      when (propName) {
        "accessible" -> mViewManager.setAccessible(view, value as Boolean? ?: false)
        ViewProps.ACCESSIBILITY_ORDER ->
            mViewManager.setAccessibilityOrder(view, value as ReadableArray?)
        ViewProps.BACKGROUND_IMAGE -> mViewManager.setBackgroundImage(view, value as ReadableArray?)
        ViewProps.EXPERIMENTAL_BACKGROUND_IMAGE ->
            mViewManager.setExperimentalBackgroundImage(view, value as ReadableArray?)
        ViewProps.BACKGROUND_SIZE -> mViewManager.setBackgroundSize(view, value as ReadableArray?)
        ViewProps.EXPERIMENTAL_BACKGROUND_SIZE ->
            mViewManager.setExperimentalBackgroundSize(view, value as ReadableArray?)
        ViewProps.BACKGROUND_POSITION ->
            mViewManager.setBackgroundPosition(view, value as ReadableArray?)
        ViewProps.EXPERIMENTAL_BACKGROUND_POSITION ->
            mViewManager.setExperimentalBackgroundPosition(view, value as ReadableArray?)
        ViewProps.BACKGROUND_REPEAT ->
            mViewManager.setBackgroundRepeat(view, value as ReadableArray?)
        ViewProps.EXPERIMENTAL_BACKGROUND_REPEAT ->
            mViewManager.setExperimentalBackgroundRepeat(view, value as ReadableArray?)
        "nextFocusDown" ->
            mViewManager.nextFocusDown(view, (value as Double?)?.toInt() ?: View.NO_ID)
        "nextFocusForward" ->
            mViewManager.nextFocusForward(view, (value as Double?)?.toInt() ?: View.NO_ID)
        "nextFocusLeft" ->
            mViewManager.nextFocusLeft(view, (value as Double?)?.toInt() ?: View.NO_ID)
        "nextFocusRight" ->
            mViewManager.nextFocusRight(view, (value as Double?)?.toInt() ?: View.NO_ID)
        "nextFocusUp" -> mViewManager.nextFocusUp(view, (value as Double?)?.toInt() ?: View.NO_ID)
        ViewProps.BORDER_RADIUS -> mViewManager.setBorderRadius(view, 0, DynamicFromObject(value))
        ViewProps.BORDER_TOP_LEFT_RADIUS ->
            mViewManager.setBorderRadius(view, 1, DynamicFromObject(value))
        ViewProps.BORDER_TOP_RIGHT_RADIUS ->
            mViewManager.setBorderRadius(view, 2, DynamicFromObject(value))
        ViewProps.BORDER_BOTTOM_RIGHT_RADIUS ->
            mViewManager.setBorderRadius(view, 3, DynamicFromObject(value))
        ViewProps.BORDER_BOTTOM_LEFT_RADIUS ->
            mViewManager.setBorderRadius(view, 4, DynamicFromObject(value))
        ViewProps.BORDER_TOP_START_RADIUS ->
            mViewManager.setBorderRadius(view, 5, DynamicFromObject(value))
        ViewProps.BORDER_TOP_END_RADIUS ->
            mViewManager.setBorderRadius(view, 6, DynamicFromObject(value))
        ViewProps.BORDER_BOTTOM_START_RADIUS ->
            mViewManager.setBorderRadius(view, 7, DynamicFromObject(value))
        ViewProps.BORDER_BOTTOM_END_RADIUS ->
            mViewManager.setBorderRadius(view, 8, DynamicFromObject(value))
        ViewProps.BORDER_END_END_RADIUS ->
            mViewManager.setBorderRadius(view, 9, DynamicFromObject(value))
        ViewProps.BORDER_END_START_RADIUS ->
            mViewManager.setBorderRadius(view, 10, DynamicFromObject(value))
        ViewProps.BORDER_START_END_RADIUS ->
            mViewManager.setBorderRadius(view, 11, DynamicFromObject(value))
        ViewProps.BORDER_START_START_RADIUS ->
            mViewManager.setBorderRadius(view, 12, DynamicFromObject(value))
        "borderStyle" -> mViewManager.setBorderStyle(view, value as String?)
        "hitSlop" -> mViewManager.setHitSlop(view, DynamicFromObject(value))
        ViewProps.POINTER_EVENTS -> mViewManager.setPointerEvents(view, value as String?)
        "nativeBackgroundAndroid" -> mViewManager.setNativeBackground(view, value as ReadableMap?)
        "nativeForegroundAndroid" -> mViewManager.setNativeForeground(view, value as ReadableMap?)
        ViewProps.NEEDS_OFFSCREEN_ALPHA_COMPOSITING ->
            mViewManager.setNeedsOffscreenAlphaCompositing(view, value as Boolean? ?: false)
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
        ViewProps.BORDER_BLOCK_WIDTH ->
            mViewManager.setBorderWidth(view, 7, (value as Double?)?.toFloat() ?: Float.NaN)
        ViewProps.BORDER_BLOCK_END_WIDTH ->
            mViewManager.setBorderWidth(view, 8, (value as Double?)?.toFloat() ?: Float.NaN)
        ViewProps.BORDER_BLOCK_START_WIDTH ->
            mViewManager.setBorderWidth(view, 9, (value as Double?)?.toFloat() ?: Float.NaN)
        ViewProps.BORDER_INLINE_WIDTH ->
            mViewManager.setBorderWidth(view, 10, (value as Double?)?.toFloat() ?: Float.NaN)
        ViewProps.BORDER_INLINE_END_WIDTH ->
            mViewManager.setBorderWidth(view, 11, (value as Double?)?.toFloat() ?: Float.NaN)
        ViewProps.BORDER_INLINE_START_WIDTH ->
            mViewManager.setBorderWidth(view, 12, (value as Double?)?.toFloat() ?: Float.NaN)
        ViewProps.BORDER_COLOR ->
            mViewManager.setBorderColor(
                view,
                0,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.BORDER_LEFT_COLOR ->
            mViewManager.setBorderColor(
                view,
                1,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.BORDER_RIGHT_COLOR ->
            mViewManager.setBorderColor(
                view,
                2,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.BORDER_TOP_COLOR ->
            mViewManager.setBorderColor(
                view,
                3,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.BORDER_BOTTOM_COLOR ->
            mViewManager.setBorderColor(
                view,
                4,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.BORDER_START_COLOR ->
            mViewManager.setBorderColor(
                view,
                5,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.BORDER_END_COLOR ->
            mViewManager.setBorderColor(
                view,
                6,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.BORDER_BLOCK_COLOR ->
            mViewManager.setBorderColor(
                view,
                7,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.BORDER_BLOCK_END_COLOR ->
            mViewManager.setBorderColor(
                view,
                8,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.BORDER_BLOCK_START_COLOR ->
            mViewManager.setBorderColor(
                view,
                9,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.BORDER_INLINE_COLOR ->
            mViewManager.setBorderColor(
                view,
                10,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.BORDER_INLINE_END_COLOR ->
            mViewManager.setBorderColor(
                view,
                11,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.BORDER_INLINE_START_COLOR ->
            mViewManager.setBorderColor(
                view,
                12,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        ViewProps.COLLAPSABLE -> mViewManager.setCollapsable(view, value as Boolean? ?: false)
        ViewProps.COLLAPSABLE_CHILDREN ->
            mViewManager.setCollapsableChildren(view, value as Boolean? ?: false)
        "focusable" -> mViewManager.setFocusable(view, value as Boolean? ?: false)
        ViewProps.OVERFLOW -> mViewManager.setOverflow(view, value as String?)
        "backfaceVisibility" -> mViewManager.setBackfaceVisibility(view, value as String)
        ReactClippingViewGroupHelper.PROP_REMOVE_CLIPPED_SUBVIEWS ->
            mViewManager.setRemoveClippedSubviews(view, value as Boolean? ?: false)
        else -> super.setProperty(view, propName, value)
      }
    } catch (e: Exception) {
      throw ViewManagersPropertyCache.viewPropException(propName, mViewManager, e)
    }
  }

  override fun receiveCommand(
      view: ReactViewGroup,
      commandName: String,
      args: ReadableArray,
  ): Unit = Unit
}
