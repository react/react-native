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
import com.facebook.react.bridge.Dynamic
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.internal.SystraceSection
import com.facebook.react.module.annotations.ReactModule
import com.facebook.react.uimanager.BackgroundStyleApplicator
import com.facebook.react.uimanager.BaseViewManager
import com.facebook.react.uimanager.BinaryPropIds
import com.facebook.react.uimanager.BinaryPropIds.Paragraph
import com.facebook.react.uimanager.BinaryPropIds.View as Id
import com.facebook.react.uimanager.BinaryProps.readBoolean
import com.facebook.react.uimanager.BinaryProps.readBoxedInt
import com.facebook.react.uimanager.BinaryProps.readEnum
import com.facebook.react.uimanager.BinaryProps.readFloat
import com.facebook.react.uimanager.BinaryProps.readLengthPercentage
import com.facebook.react.uimanager.IViewGroupManager
import com.facebook.react.uimanager.LayoutShadowNode
import com.facebook.react.uimanager.LengthPercentage
import com.facebook.react.uimanager.PointerEvents
import com.facebook.react.uimanager.ReactStylesDiffMap
import com.facebook.react.uimanager.ReferenceStateWrapper
import com.facebook.react.uimanager.StateWrapper
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.ViewProps
import com.facebook.react.uimanager.annotations.ReactProp
import com.facebook.react.uimanager.annotations.ReactPropGroup
import com.facebook.react.uimanager.applyBinaryProps
import com.facebook.react.uimanager.setBaseViewPropFromBinary
import com.facebook.react.uimanager.style.BorderRadiusProp
import com.facebook.react.uimanager.style.BorderStyle
import com.facebook.react.uimanager.style.LogicalEdge
import com.facebook.react.uimanager.style.Overflow
import com.facebook.react.views.view.ImportantForInteractionHelper
import java.util.HashMap

@OptIn(UnstableReactNativeAPI::class)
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

  override fun getName(): String = REACT_CLASS

  @UnstableReactNativeAPI
  override fun experimental_supportsBinaryProps(): Boolean =
      javaClass == PreparedLayoutTextViewManager::class.java

  @UnstableReactNativeAPI
  override fun experimental_updatePropertiesFromBinary(
      view: PreparedLayoutTextView,
      buffer: IntArray,
      start: Int,
      end: Int,
  ) {
    applyBinaryProps(view, buffer, start, end, BinaryPropIds.Paragraph.NAMES, 512) { id, i ->
      setTextPropFromBinary(view, id, buffer, i)
    }
    onAfterUpdateTransaction(view)
  }

  private fun setTextPropFromBinary(
      view: PreparedLayoutTextView,
      id: Int,
      buffer: IntArray,
      i: Int,
  ) {
    when (id) {
      Id.OVERFLOW -> setOverflow(view, readEnum(buffer, i, Id.OVERFLOW_VALUES))
      Id.ACCESSIBLE -> setAccessible(view, readBoolean(buffer, i))
      Paragraph.SELECTABLE -> setSelectable(view, readBoolean(buffer, i))
      Paragraph.SELECTION_COLOR -> setSelectionColor(view, readBoxedInt(buffer, i))
      Id.BORDER_RADIUS,
      Id.BORDER_TOP_LEFT_RADIUS,
      Id.BORDER_TOP_RIGHT_RADIUS,
      Id.BORDER_BOTTOM_RIGHT_RADIUS,
      Id.BORDER_BOTTOM_LEFT_RADIUS ->
          BackgroundStyleApplicator.setBorderRadius(
              view,
              BorderRadiusProp.entries[id - Id.BORDER_RADIUS],
              readLengthPercentage(buffer, i),
          )
      Id.BORDER_STYLE -> setBorderStyle(view, readEnum(buffer, i, Id.BORDER_STYLE_VALUES))
      Id.BORDER_WIDTH -> setBorderWidth(view, 0, readFloat(buffer, i, Float.NaN))
      Id.BORDER_LEFT_WIDTH -> setBorderWidth(view, 1, readFloat(buffer, i, Float.NaN))
      Id.BORDER_RIGHT_WIDTH -> setBorderWidth(view, 2, readFloat(buffer, i, Float.NaN))
      Id.BORDER_TOP_WIDTH -> setBorderWidth(view, 3, readFloat(buffer, i, Float.NaN))
      Id.BORDER_BOTTOM_WIDTH -> setBorderWidth(view, 4, readFloat(buffer, i, Float.NaN))
      Id.BORDER_START_WIDTH -> setBorderWidth(view, 5, readFloat(buffer, i, Float.NaN))
      Id.BORDER_END_WIDTH -> setBorderWidth(view, 6, readFloat(buffer, i, Float.NaN))
      Id.BORDER_COLOR -> setBorderColor(view, 0, readBoxedInt(buffer, i))
      Id.BORDER_LEFT_COLOR -> setBorderColor(view, 1, readBoxedInt(buffer, i))
      Id.BORDER_RIGHT_COLOR -> setBorderColor(view, 2, readBoxedInt(buffer, i))
      Id.BORDER_TOP_COLOR -> setBorderColor(view, 3, readBoxedInt(buffer, i))
      Id.BORDER_BOTTOM_COLOR -> setBorderColor(view, 4, readBoxedInt(buffer, i))
      Id.BORDER_START_COLOR -> setBorderColor(view, 5, readBoxedInt(buffer, i))
      Id.BORDER_END_COLOR -> setBorderColor(view, 6, readBoxedInt(buffer, i))
      Id.BORDER_BLOCK_COLOR -> setBorderColor(view, 7, readBoxedInt(buffer, i))
      Id.BORDER_BLOCK_END_COLOR -> setBorderColor(view, 8, readBoxedInt(buffer, i))
      Id.BORDER_BLOCK_START_COLOR -> setBorderColor(view, 9, readBoxedInt(buffer, i))
      Paragraph.DISABLED -> setDisabled(view, readBoolean(buffer, i))
      else -> setBaseViewPropFromBinary(view, id, buffer, i)
    }
  }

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
