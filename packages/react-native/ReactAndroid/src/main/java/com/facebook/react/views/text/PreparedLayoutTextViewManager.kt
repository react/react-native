/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")

package com.facebook.react.views.text

import android.text.Spannable
import android.text.Spanned
import android.view.View
import com.facebook.react.bridge.ColorPropConverter
import com.facebook.react.bridge.Dynamic
import com.facebook.react.bridge.DynamicFromObject
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.internal.SystraceSection
import com.facebook.react.module.annotations.ReactModule
import com.facebook.react.uimanager.BackgroundStyleApplicator
import com.facebook.react.uimanager.BaseViewManager
import com.facebook.react.uimanager.BaseViewManagerDelegate
import com.facebook.react.uimanager.IViewGroupManager
import com.facebook.react.uimanager.LayoutShadowNode
import com.facebook.react.uimanager.LengthPercentage
import com.facebook.react.uimanager.PointerEvents
import com.facebook.react.uimanager.ReactStylesDiffMap
import com.facebook.react.uimanager.ReferenceStateWrapper
import com.facebook.react.uimanager.StateWrapper
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.ViewManagerDelegate
import com.facebook.react.uimanager.ViewProps
import com.facebook.react.uimanager.annotations.ReactProp
import com.facebook.react.uimanager.annotations.ReactPropGroup
import com.facebook.react.uimanager.style.BorderRadiusProp
import com.facebook.react.uimanager.style.BorderStyle
import com.facebook.react.uimanager.style.LogicalEdge
import com.facebook.react.uimanager.style.Overflow
import com.facebook.react.views.view.ImportantForInteractionHelper
import java.util.HashMap

@ReactModule(name = PreparedLayoutTextViewManager.REACT_CLASS)
internal class PreparedLayoutTextViewManager :
    BaseViewManager<PreparedLayoutTextView, LayoutShadowNode>,
    IViewGroupManager<PreparedLayoutTextView>,
    ReactTextViewManagerCallback {
  private val reactTextViewManagerCallback: ReactTextViewManagerCallback?

  @JvmOverloads
  constructor(reactTextViewManagerCallback: ReactTextViewManagerCallback? = null) : super() {
    this.reactTextViewManagerCallback = reactTextViewManagerCallback
    setupViewRecycling()
  }

  override fun prepareToRecycleView(
      reactContext: ThemedReactContext,
      view: PreparedLayoutTextView,
  ): PreparedLayoutTextView? {
    val preparedView = super.prepareToRecycleView(reactContext, view)
    preparedView?.recycleView()
    return preparedView
  }

  private val _delegate: ViewManagerDelegate<PreparedLayoutTextView> =
      PreparedLayoutTextViewManagerDelegate(this)

  override fun getDelegate(): ViewManagerDelegate<PreparedLayoutTextView> = _delegate

  override fun getName(): String = REACT_CLASS

  override fun updateViewAccessibility(view: PreparedLayoutTextView) {
    ReactTextViewAccessibilityDelegate.setDelegate(
        view,
        view.isFocusable,
        view.importantForAccessibility,
    )
  }

  override fun createViewInstance(context: ThemedReactContext): PreparedLayoutTextView =
      PreparedLayoutTextView(context)

  override fun updateExtraData(view: PreparedLayoutTextView, extraData: Any) {
    SystraceSection("PreparedLayoutTextViewManager.updateExtraData").use { _ ->
      val preparedLayout = extraData as PreparedLayout
      view.preparedLayout = preparedLayout

      val text = preparedLayout.layout.text
      if (text is Spanned) {
        ReactTextViewAccessibilityDelegate.updateAccessibilityLinks(view, text)
      }
    }
  }

  override fun updateState(
      view: PreparedLayoutTextView,
      props: ReactStylesDiffMap,
      stateWrapper: StateWrapper,
  ): Any? = (stateWrapper as? ReferenceStateWrapper)?.stateDataReference

  override fun getExportedCustomDirectEventTypeConstants(): MutableMap<String, Any> {
    val baseEventTypeConstants = super.getExportedCustomDirectEventTypeConstants()
    val eventTypeConstants = baseEventTypeConstants ?: HashMap()
    eventTypeConstants.put("topTextLayout", mapOf("registrationName" to "onTextLayout"))
    return eventTypeConstants
  }

  @ReactProp(name = "overflow")
  fun setOverflow(view: PreparedLayoutTextView, overflow: String?) {
    view.overflow = Overflow.fromString(overflow)
    ImportantForInteractionHelper.setImportantForInteraction(
        view,
        // <Text> has no pointerEvents prop, so it always behaves as AUTO.
        PointerEvents.AUTO,
        view.overflow,
    )
  }

  @ReactProp(name = "accessible")
  fun setAccessible(view: PreparedLayoutTextView, accessible: Boolean) {
    view.isFocusable = accessible
  }

  @ReactProp(name = "selectable", defaultBoolean = false)
  fun setSelectable(view: PreparedLayoutTextView, isSelectable: Boolean) {
    check(!isSelectable) {
      "selectable Text should use SelectableTextViewManager instead of PreparedLayoutViewManager"
    }
  }

  @ReactProp(name = "selectionColor", customType = "Color")
  fun setSelectionColor(view: PreparedLayoutTextView, color: Int?) {
    if (color == null) {
      view.selectionColor = DefaultStyleValuesUtil.getDefaultTextColorHighlight(view.context)
    } else {
      view.selectionColor = color
    }
  }

  @ReactPropGroup(
      names =
          [
              ViewProps.BORDER_RADIUS,
              ViewProps.BORDER_TOP_LEFT_RADIUS,
              ViewProps.BORDER_TOP_RIGHT_RADIUS,
              ViewProps.BORDER_BOTTOM_RIGHT_RADIUS,
              ViewProps.BORDER_BOTTOM_LEFT_RADIUS,
          ],
  )
  fun setBorderRadius(view: PreparedLayoutTextView, index: Int, rawBorderRadius: Dynamic) {
    val borderRadius = LengthPercentage.setFromDynamic(rawBorderRadius)
    BackgroundStyleApplicator.setBorderRadius(view, BorderRadiusProp.values()[index], borderRadius)
  }

  @ReactProp(name = "borderStyle")
  fun setBorderStyle(view: PreparedLayoutTextView, borderStyle: String?) {
    val parsedBorderStyle = if (borderStyle == null) null else BorderStyle.fromString(borderStyle)
    BackgroundStyleApplicator.setBorderStyle(view, parsedBorderStyle)
  }

  @ReactPropGroup(
      names =
          [
              ViewProps.BORDER_WIDTH,
              ViewProps.BORDER_LEFT_WIDTH,
              ViewProps.BORDER_RIGHT_WIDTH,
              ViewProps.BORDER_TOP_WIDTH,
              ViewProps.BORDER_BOTTOM_WIDTH,
              ViewProps.BORDER_START_WIDTH,
              ViewProps.BORDER_END_WIDTH,
          ],
      defaultFloat = Float.NaN,
  )
  fun setBorderWidth(view: PreparedLayoutTextView, index: Int, width: Float) {
    BackgroundStyleApplicator.setBorderWidth(view, LogicalEdge.values()[index], width)
  }

  @ReactPropGroup(
      names =
          [
              ViewProps.BORDER_COLOR,
              ViewProps.BORDER_LEFT_COLOR,
              ViewProps.BORDER_RIGHT_COLOR,
              ViewProps.BORDER_TOP_COLOR,
              ViewProps.BORDER_BOTTOM_COLOR,
              ViewProps.BORDER_START_COLOR,
              ViewProps.BORDER_END_COLOR,
              ViewProps.BORDER_BLOCK_COLOR,
              ViewProps.BORDER_BLOCK_END_COLOR,
              ViewProps.BORDER_BLOCK_START_COLOR,
          ],
      customType = "Color",
  )
  fun setBorderColor(view: PreparedLayoutTextView, index: Int, color: Int?) {
    BackgroundStyleApplicator.setBorderColor(view, LogicalEdge.values()[index], color)
  }

  @ReactProp(name = "disabled", defaultBoolean = false)
  fun setDisabled(view: PreparedLayoutTextView, disabled: Boolean) {
    view.isEnabled = !disabled
  }

  override fun setPadding(
      view: PreparedLayoutTextView,
      left: Int,
      top: Int,
      right: Int,
      bottom: Int,
  ) {
    view.setPadding(left, top, right, bottom)
  }

  override fun getShadowNodeClass(): Class<out LayoutShadowNode> = LayoutShadowNode::class.java

  override fun addView(parent: PreparedLayoutTextView, child: View, index: Int) {
    parent.addView(child, index)
  }

  override fun getChildAt(parent: PreparedLayoutTextView, index: Int): View? =
      parent.getChildAt(index)

  override fun removeViewAt(parent: PreparedLayoutTextView, index: Int) {
    parent.removeViewAt(index)
  }

  override fun getChildCount(parent: PreparedLayoutTextView): Int = parent.childCount

  override fun needsCustomLayoutForChildren(): Boolean = false

  override fun onPostProcessSpannable(text: Spannable) {
    reactTextViewManagerCallback?.onPostProcessSpannable(text)
  }

  companion object {
    const val REACT_CLASS: String = "RCTText"
  }
}

private class PreparedLayoutTextViewManagerDelegate(
    viewManager: PreparedLayoutTextViewManager,
) : BaseViewManagerDelegate<PreparedLayoutTextView, PreparedLayoutTextViewManager>(viewManager) {
  override fun setProperty(view: PreparedLayoutTextView, propName: String, value: Any?) {
    when (propName) {
      "overflow" -> mViewManager.setOverflow(view, value as String?)
      "accessible" -> mViewManager.setAccessible(view, value as Boolean? ?: false)
      "selectable" -> mViewManager.setSelectable(view, value as Boolean? ?: false)
      "selectionColor" ->
          mViewManager.setSelectionColor(view, ColorPropConverter.getColor(value, view.context))
      ViewProps.BORDER_RADIUS ->
          mViewManager.setBorderRadius(view, 0, DynamicFromObject(value))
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
      ViewProps.BORDER_COLOR ->
          mViewManager.setBorderColor(view, 0, ColorPropConverter.getColor(value, view.context))
      ViewProps.BORDER_LEFT_COLOR ->
          mViewManager.setBorderColor(view, 1, ColorPropConverter.getColor(value, view.context))
      ViewProps.BORDER_RIGHT_COLOR ->
          mViewManager.setBorderColor(view, 2, ColorPropConverter.getColor(value, view.context))
      ViewProps.BORDER_TOP_COLOR ->
          mViewManager.setBorderColor(view, 3, ColorPropConverter.getColor(value, view.context))
      ViewProps.BORDER_BOTTOM_COLOR ->
          mViewManager.setBorderColor(view, 4, ColorPropConverter.getColor(value, view.context))
      ViewProps.BORDER_START_COLOR ->
          mViewManager.setBorderColor(view, 5, ColorPropConverter.getColor(value, view.context))
      ViewProps.BORDER_END_COLOR ->
          mViewManager.setBorderColor(view, 6, ColorPropConverter.getColor(value, view.context))
      ViewProps.BORDER_BLOCK_COLOR ->
          mViewManager.setBorderColor(view, 7, ColorPropConverter.getColor(value, view.context))
      ViewProps.BORDER_BLOCK_END_COLOR ->
          mViewManager.setBorderColor(view, 8, ColorPropConverter.getColor(value, view.context))
      ViewProps.BORDER_BLOCK_START_COLOR ->
          mViewManager.setBorderColor(view, 9, ColorPropConverter.getColor(value, view.context))
      "disabled" -> mViewManager.setDisabled(view, value as Boolean? ?: false)
      else -> super.setProperty(view, propName, value)
    }
  }

  override fun receiveCommand(
      view: PreparedLayoutTextView,
      commandName: String,
      args: ReadableArray,
  ): Unit = Unit
}
