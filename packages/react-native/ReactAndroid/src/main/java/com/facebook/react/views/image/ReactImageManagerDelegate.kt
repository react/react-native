/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image

import com.facebook.react.bridge.ColorPropConverter
import com.facebook.react.bridge.DynamicFromObject
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.uimanager.AnnotatedPropsDelegate
import com.facebook.react.uimanager.BaseViewManagerDelegate
import com.facebook.react.uimanager.ViewManagersPropertyCache
import com.facebook.react.uimanager.ViewProps

/**
 * Sets the props of [ReactImageManager] with direct calls, where the default delegate finds each
 * setter by reflection.
 */
internal class ReactImageManagerDelegate(viewManager: ReactImageManager) :
    BaseViewManagerDelegate<ReactImageView, ReactImageManager>(viewManager),
    AnnotatedPropsDelegate {

  override fun setProperty(view: ReactImageView, propName: String, value: Any?) {
    // Name the prop and the manager when a value has the wrong type or a setter throws, as
    // the reflective setters do
    try {
      when (propName) {
        "accessible" -> mViewManager.setAccessible(view, value as Boolean? ?: false)
        "src" -> mViewManager.setSrc(view, value as ReadableArray?)
        "source" -> mViewManager.setSource(view, value as ReadableArray?)
        "blurRadius" -> mViewManager.setBlurRadius(view, (value as Double?)?.toFloat() ?: 0f)
        "internal_analyticTag" -> mViewManager.setInternal_AnalyticsTag(view, value as String?)
        "defaultSource" -> mViewManager.setDefaultSource(view, DynamicFromObject(value))
        "loadingIndicatorSrc" ->
            mViewManager.setLoadingIndicatorSource(view, DynamicFromObject(value))
        "borderColor" ->
            mViewManager.setBorderColor(
                view,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        "overlayColor" ->
            mViewManager.setOverlayColor(
                view,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        "borderWidth" -> mViewManager.setBorderWidth(view, (value as Double?)?.toFloat() ?: 0f)
        ViewProps.BORDER_RADIUS -> mViewManager.setBorderRadius(view, 0, DynamicFromObject(value))
        ViewProps.BORDER_TOP_LEFT_RADIUS ->
            mViewManager.setBorderRadius(view, 1, DynamicFromObject(value))
        ViewProps.BORDER_TOP_RIGHT_RADIUS ->
            mViewManager.setBorderRadius(view, 2, DynamicFromObject(value))
        ViewProps.BORDER_BOTTOM_RIGHT_RADIUS ->
            mViewManager.setBorderRadius(view, 3, DynamicFromObject(value))
        ViewProps.BORDER_BOTTOM_LEFT_RADIUS ->
            mViewManager.setBorderRadius(view, 4, DynamicFromObject(value))
        ViewProps.RESIZE_MODE -> mViewManager.setResizeMode(view, value as String?)
        ViewProps.RESIZE_METHOD -> mViewManager.setResizeMethod(view, value as String?)
        "resizeMultiplier" ->
            mViewManager.setResizeMultiplier(view, (value as Double?)?.toFloat() ?: 0f)
        "tintColor" ->
            mViewManager.setTintColor(
                view,
                value?.let { ColorPropConverter.getColor(it, view.context) },
            )
        "progressiveRenderingEnabled" ->
            mViewManager.setProgressiveRenderingEnabled(view, value as Boolean? ?: false)
        "fadeDuration" -> mViewManager.setFadeDuration(view, (value as Double?)?.toInt() ?: -1)
        "shouldNotifyLoadEvents" ->
            mViewManager.setLoadHandlersRegistered(view, value as Boolean? ?: false)
        "headers" -> mViewManager.setHeaders(view, value as ReadableMap?)
        else -> super.setProperty(view, propName, value)
      }
    } catch (e: Exception) {
      throw ViewManagersPropertyCache.viewPropException(propName, mViewManager, e)
    }
  }

  override fun receiveCommand(
      view: ReactImageView,
      commandName: String,
      args: ReadableArray,
  ): Unit = Unit
}
