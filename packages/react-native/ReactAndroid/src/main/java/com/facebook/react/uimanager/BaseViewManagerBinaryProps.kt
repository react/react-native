/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import android.graphics.Color
import android.view.View
import com.facebook.common.logging.FLog
import com.facebook.react.bridge.ColorPropConverter
import com.facebook.react.bridge.JSApplicationIllegalArgumentException
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.common.ReactConstants
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.uimanager.BinaryPropIds.View as Id
import com.facebook.react.uimanager.BinaryProps.readArray
import com.facebook.react.uimanager.BinaryProps.readBoolean
import com.facebook.react.uimanager.BinaryProps.readBoxedInt
import com.facebook.react.uimanager.BinaryProps.readDynamic
import com.facebook.react.uimanager.BinaryProps.readEnum
import com.facebook.react.uimanager.BinaryProps.readFloat
import com.facebook.react.uimanager.BinaryProps.readInt
import com.facebook.react.uimanager.BinaryProps.readMap
import com.facebook.react.uimanager.BinaryProps.readString
import com.facebook.react.uimanager.BinaryProps.readStructArray
import com.facebook.react.uimanager.BinaryProps.readValueCopy

/**
 * Applies the binary props records in [start, end) of [buffer] with [setProp], which gets each
 * record's prop id and index. [names] and [base] name the component-local ids in errors. The caller
 * then calls onAfterUpdateTransaction, as [ViewManager.updateProperties] does.
 */
internal inline fun <T : View> ViewManager<T, *>.applyBinaryProps(
    view: T,
    buffer: IntArray,
    start: Int,
    end: Int,
    names: Array<String>,
    base: Int,
    setProp: (id: Int, i: Int) -> Unit,
) {
  var i = start
  while (i < end) {
    val id = BinaryProps.propId(buffer, i)
    try {
      setProp(id, i)
    } catch (t: Throwable) {
      val propName =
          (if (id < 512) BinaryPropIds.View.NAMES.getOrNull(id - 1) else names.getOrNull(id - base))
              ?: id.toString()
      FLog.e(ReactConstants.TAG, "Error while updating prop $propName", t)
      throw JSApplicationIllegalArgumentException(
          "Error while updating property '$propName' of a view managed by: $name",
          t,
      )
    }
    i = BinaryProps.next(buffer, i)
  }
}

/**
 * Calls the [BaseViewManager] `@ReactProp` setter of the binary props record at [i], with the value
 * and default reflection would pass. Ids without a [BaseViewManager] setter are skipped.
 */
internal fun <T : View> BaseViewManager<T, *>.setBaseViewPropFromBinary(
    view: T,
    id: Int,
    buffer: IntArray,
    i: Int,
    useDelegateSetters: Boolean = false,
) {
  when (id) {
    Id.BORDER_RADIUS -> setBorderRadius(view, readFloat(buffer, i, Float.NaN))
    Id.BORDER_BOTTOM_LEFT_RADIUS -> setBorderBottomLeftRadius(view, readFloat(buffer, i, Float.NaN))
    Id.BORDER_BOTTOM_RIGHT_RADIUS ->
        setBorderBottomRightRadius(view, readFloat(buffer, i, Float.NaN))
    Id.BORDER_TOP_LEFT_RADIUS -> setBorderTopLeftRadius(view, readFloat(buffer, i, Float.NaN))
    Id.BORDER_TOP_RIGHT_RADIUS -> setBorderTopRightRadius(view, readFloat(buffer, i, Float.NaN))
    Id.ELEVATION -> setElevation(view, readFloat(buffer, i))
    Id.RENDER_TO_HARDWARE_TEXTURE_ANDROID ->
        setRenderToHardwareTexture(view, readBoolean(buffer, i))
    Id.SCREEN_READER_FOCUSABLE -> setScreenReaderFocusable(view, readBoolean(buffer, i))
    Id.ACCESSIBILITY_COLLECTION -> setAccessibilityCollection(view, readMap(buffer, i))
    Id.ACCESSIBILITY_COLLECTION_ITEM -> setAccessibilityCollectionItem(view, readMap(buffer, i))
    Id.ROLE -> setRole(view, readEnum(buffer, i, Id.ROLE_VALUES))
    Id.OPACITY -> setOpacity(view, readFloat(buffer, i, 1f))
    Id.BACKGROUND_COLOR ->
        setBackgroundColor(
            view,
            if (!useDelegateSetters) readInt(buffer, i, Color.TRANSPARENT)
            else
                ColorPropConverter.getColor(
                    BinaryProps.readValue(buffer, i),
                    view.context,
                    Color.TRANSPARENT,
                ),
        )
    Id.OUTLINE_COLOR ->
        setOutlineColor(
            view,
            if (!useDelegateSetters) readBoxedInt(buffer, i)
            else ColorPropConverter.getColor(BinaryProps.readValue(buffer, i), view.context),
        )
    Id.OUTLINE_OFFSET -> setOutlineOffset(view, readFloat(buffer, i))
    Id.OUTLINE_STYLE -> setOutlineStyle(view, readEnum(buffer, i, Id.BORDER_STYLE_VALUES))
    Id.OUTLINE_WIDTH -> setOutlineWidth(view, readFloat(buffer, i))
    Id.SHADOW_COLOR ->
        setShadowColor(
            view,
            if (!useDelegateSetters) readInt(buffer, i, Color.BLACK)
            else
                ColorPropConverter.getColor(
                    BinaryProps.readValue(buffer, i),
                    view.context,
                    Color.BLACK,
                ),
        )
    Id.ON_SAFE_AREA_INSETS_CHANGE -> setOnSafeAreaInsetsChange(view, readBoolean(buffer, i))
    Id.Z_INDEX -> setZIndex(view, readFloat(buffer, i))
    Id.BOX_SHADOW ->
        setBoxShadow(
            view,
            readStructArray(buffer, i, ViewBinaryStructs.boxShadowLayout),
        )
    Id.FILTER -> setFilter(view, readStructArray(buffer, i, ViewBinaryStructs.filterLayout))
    Id.MIX_BLEND_MODE -> setMixBlendMode(view, readEnum(buffer, i, Id.MIX_BLEND_MODE_VALUES))
    Id.NATIVE_ID -> setNativeId(view, readString(buffer, i))
    Id.TEST_ID -> setTestId(view, readString(buffer, i))
    Id.ON_POINTER_ENTER -> setPointerEnter(view, readBoolean(buffer, i))
    Id.ON_POINTER_ENTER_CAPTURE -> setPointerEnterCapture(view, readBoolean(buffer, i))
    Id.ON_POINTER_MOVE -> setPointerMove(view, readBoolean(buffer, i))
    Id.ON_POINTER_MOVE_CAPTURE -> setPointerMoveCapture(view, readBoolean(buffer, i))
    Id.ON_POINTER_LEAVE -> setPointerLeave(view, readBoolean(buffer, i))
    Id.ON_POINTER_LEAVE_CAPTURE -> setPointerLeaveCapture(view, readBoolean(buffer, i))
    Id.ON_POINTER_OVER -> setPointerOver(view, readBoolean(buffer, i))
    Id.ON_POINTER_OVER_CAPTURE -> setPointerOverCapture(view, readBoolean(buffer, i))
    Id.ON_POINTER_OUT -> setPointerOut(view, readBoolean(buffer, i))
    Id.ON_POINTER_OUT_CAPTURE -> setPointerOutCapture(view, readBoolean(buffer, i))
    Id.ON_CLICK -> setClick(view, readBoolean(buffer, i))
    Id.ON_CLICK_CAPTURE -> setClickCapture(view, readBoolean(buffer, i))
    Id.TRANSFORM -> setTransform(view, readArray(buffer, i))
    Id.TRANSFORM_ORIGIN -> setTransformOrigin(view, readArray(buffer, i))
    Id.ACCESSIBILITY_STATE ->
        setViewState(view, readStruct(buffer, i, ViewBinaryStructs.accessibilityStateLayout))
    Id.ACCESSIBILITY_LABEL -> setAccessibilityLabel(view, readString(buffer, i))
    Id.ACCESSIBILITY_LABELLED_BY -> setAccessibilityLabelledBy(view, readDynamic(buffer, i))
    Id.ACCESSIBILITY_LIVE_REGION ->
        setAccessibilityLiveRegion(view, readEnum(buffer, i, Id.ACCESSIBILITY_LIVE_REGION_VALUES))
    Id.ACCESSIBILITY_HINT -> setAccessibilityHint(view, readString(buffer, i))
    Id.ACCESSIBILITY_ROLE ->
        setAccessibilityRole(view, readEnum(buffer, i, Id.ACCESSIBILITY_ROLE_VALUES))
    Id.ACCESSIBILITY_VALUE ->
        setAccessibilityValue(
            view,
            readStruct(buffer, i, ViewBinaryStructs.accessibilityValueLayout),
        )
    Id.ACCESSIBILITY_ACTIONS ->
        setAccessibilityActions(
            view,
            readStructArray(buffer, i, ViewBinaryStructs.accessibilityActionLayout),
        )
    Id.IMPORTANT_FOR_ACCESSIBILITY ->
        setImportantForAccessibility(
            view,
            readEnum(buffer, i, Id.IMPORTANT_FOR_ACCESSIBILITY_VALUES),
        )
  }
  if (!useDelegateSetters) {
    when (id) {
      Id.ON_MOVE_SHOULD_SET_RESPONDER -> setMoveShouldSetResponder(view, readBoolean(buffer, i))
      Id.ON_MOVE_SHOULD_SET_RESPONDER_CAPTURE ->
          setMoveShouldSetResponderCapture(view, readBoolean(buffer, i))
      Id.ON_START_SHOULD_SET_RESPONDER -> setStartShouldSetResponder(view, readBoolean(buffer, i))
      Id.ON_START_SHOULD_SET_RESPONDER_CAPTURE ->
          setStartShouldSetResponderCapture(view, readBoolean(buffer, i))
      Id.ON_RESPONDER_GRANT -> setResponderGrant(view, readBoolean(buffer, i))
      Id.ON_RESPONDER_REJECT -> setResponderReject(view, readBoolean(buffer, i))
      Id.ON_RESPONDER_START -> setResponderStart(view, readBoolean(buffer, i))
      Id.ON_RESPONDER_END -> setResponderEnd(view, readBoolean(buffer, i))
      Id.ON_RESPONDER_RELEASE -> setResponderRelease(view, readBoolean(buffer, i))
      Id.ON_RESPONDER_MOVE -> setResponderMove(view, readBoolean(buffer, i))
      Id.ON_RESPONDER_TERMINATE -> setResponderTerminate(view, readBoolean(buffer, i))
      Id.ON_RESPONDER_TERMINATION_REQUEST ->
          setResponderTerminationRequest(view, readBoolean(buffer, i))
      Id.ON_SHOULD_BLOCK_NATIVE_RESPONDER ->
          setShouldBlockNativeResponder(view, readBoolean(buffer, i))
      Id.ON_TOUCH_START -> setTouchStart(view, readBoolean(buffer, i))
      Id.ON_TOUCH_MOVE -> setTouchMove(view, readBoolean(buffer, i))
      Id.ON_TOUCH_END -> setTouchEnd(view, readBoolean(buffer, i))
      Id.ON_TOUCH_CANCEL -> setTouchCancel(view, readBoolean(buffer, i))
    }
  }
}

/**
 * The value of the View record at [i] as the map path holds it: an enum's Int as its string and a
 * struct as a map.
 */
internal fun readViewProp(buffer: IntArray, i: Int): Any? =
    when (BinaryProps.propId(buffer, i)) {
      Id.HIT_SLOP ->
          if (BinaryProps.tag(buffer, i) == BinaryProps.COMPACT_STRUCT)
              readStruct(buffer, i, ViewBinaryStructs.edgeInsetsLayout)
          else readValueCopy(buffer, i)
      Id.NATIVE_BACKGROUND_ANDROID,
      Id.NATIVE_FOREGROUND_ANDROID -> readStruct(buffer, i, ViewBinaryStructs.nativeDrawableLayout)
      Id.ACCESSIBILITY_STATE -> readStruct(buffer, i, ViewBinaryStructs.accessibilityStateLayout)
      Id.ACCESSIBILITY_VALUE -> readStruct(buffer, i, ViewBinaryStructs.accessibilityValueLayout)
      Id.ACCESSIBILITY_ACTIONS ->
          readStructArray(buffer, i, ViewBinaryStructs.accessibilityActionLayout)
      Id.BOX_SHADOW -> readStructArray(buffer, i, ViewBinaryStructs.boxShadowLayout)
      Id.FILTER -> readStructArray(buffer, i, ViewBinaryStructs.filterLayout)
      Id.BACKGROUND_IMAGE -> readStructArray(buffer, i, ViewBinaryStructs.backgroundImageLayout)
      Id.BACKGROUND_SIZE -> readBackgroundSize(buffer, i)
      Id.BACKGROUND_POSITION ->
          readStructArray(buffer, i, ViewBinaryStructs.backgroundPositionLayout)
      Id.BACKGROUND_REPEAT -> readStructArray(buffer, i, ViewBinaryStructs.backgroundRepeatLayout)
      Id.SHADOW_OFFSET -> readStruct(buffer, i, CoreBinaryStructs.sizeLayout)
      else -> readEnumOrValue(buffer, i, Id.enumValues(BinaryProps.propId(buffer, i)))
    }

/** The struct at [i] in [layout]; null and maps are read as they are. */
internal fun readStruct(buffer: IntArray, i: Int, layout: BinaryStructDescriptor): ReadableMap? =
    if (BinaryProps.tag(buffer, i) == BinaryProps.COMPACT_STRUCT)
        BinaryCompactValues.readMap(buffer, i, buffer.size, layout)
    else readMap(buffer, i)

/** An Int is the index of its string in [values]; other values are plain. */
internal fun readEnumOrValue(buffer: IntArray, i: Int, values: Array<String>?): Any? =
    if (values != null && BinaryProps.tag(buffer, i) == BinaryProps.INT) values[buffer[i + 1]]
    else readValueCopy(buffer, i)

/** Each element is a keyword or a struct whose fields are "auto" or a length. */
internal fun readBackgroundSize(buffer: IntArray, i: Int): ReadableArray? =
    if (BinaryProps.tag(buffer, i) == BinaryProps.ARRAY)
        BinaryCompactValues.readTaggedArray(
            buffer,
            i,
            buffer.size,
            ViewBinaryStructs.backgroundSizesValue,
        )
    else readArray(buffer, i)
