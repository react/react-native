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
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.common.ReactConstants
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.uimanager.BinaryPropIds.View as Id
import com.facebook.react.uimanager.BinaryProps.forEachField
import com.facebook.react.uimanager.BinaryProps.putValue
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
    Id.BOX_SHADOW -> setBoxShadow(view, readStructArray(buffer, i, ::readBoxShadow))
    Id.FILTER -> setFilter(view, readStructArray(buffer, i, ::readFilter))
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
    Id.ACCESSIBILITY_STATE -> setViewState(view, readStruct(buffer, i, ::readAccessibilityState))
    Id.ACCESSIBILITY_LABEL -> setAccessibilityLabel(view, readString(buffer, i))
    Id.ACCESSIBILITY_LABELLED_BY -> setAccessibilityLabelledBy(view, readDynamic(buffer, i))
    Id.ACCESSIBILITY_LIVE_REGION ->
        setAccessibilityLiveRegion(view, readEnum(buffer, i, Id.ACCESSIBILITY_LIVE_REGION_VALUES))
    Id.ACCESSIBILITY_HINT -> setAccessibilityHint(view, readString(buffer, i))
    Id.ACCESSIBILITY_ROLE ->
        setAccessibilityRole(view, readEnum(buffer, i, Id.ACCESSIBILITY_ROLE_VALUES))
    Id.ACCESSIBILITY_VALUE ->
        setAccessibilityValue(view, readStruct(buffer, i, ::readAccessibilityValue))
    Id.ACCESSIBILITY_ACTIONS ->
        setAccessibilityActions(view, readStructArray(buffer, i, ::readAccessibilityAction))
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
          if (BinaryProps.tag(buffer, i) == BinaryProps.STRUCT) readEdgeInsets(buffer, i)
          else readValueCopy(buffer, i)
      Id.NATIVE_BACKGROUND_ANDROID,
      Id.NATIVE_FOREGROUND_ANDROID -> readStruct(buffer, i, ::readNativeDrawable)
      Id.ACCESSIBILITY_STATE -> readStruct(buffer, i, ::readAccessibilityState)
      Id.ACCESSIBILITY_VALUE -> readStruct(buffer, i, ::readAccessibilityValue)
      Id.ACCESSIBILITY_ACTIONS -> readStructArray(buffer, i, ::readAccessibilityAction)
      Id.BOX_SHADOW -> readStructArray(buffer, i, ::readBoxShadow)
      Id.FILTER -> readStructArray(buffer, i, ::readFilter)
      Id.BACKGROUND_IMAGE -> readStructArray(buffer, i, ::readBackgroundImage)
      Id.BACKGROUND_SIZE -> readBackgroundSize(buffer, i)
      Id.BACKGROUND_POSITION -> readStructArray(buffer, i, ::readEdgeInsets)
      Id.BACKGROUND_REPEAT -> readStructArray(buffer, i, ::readBackgroundRepeat)
      Id.SHADOW_OFFSET -> readStruct(buffer, i, ::readSize)
      else -> readEnumOrValue(buffer, i, Id.enumValues(BinaryProps.propId(buffer, i)))
    }

/** The struct at [i] read by [readStruct]; null and maps are read as they are. */
internal inline fun readStruct(
    buffer: IntArray,
    i: Int,
    readStruct: (buffer: IntArray, struct: Int) -> ReadableMap,
): ReadableMap? =
    if (BinaryProps.tag(buffer, i) == BinaryProps.STRUCT) readStruct(buffer, i)
    else readMap(buffer, i)

/** An Int is the index of its string in [values]; other values are plain. */
internal fun readEnumOrValue(buffer: IntArray, i: Int, values: Array<String>?): Any? =
    if (values != null && BinaryProps.tag(buffer, i) == BinaryProps.INT) values[buffer[i + 1]]
    else readValueCopy(buffer, i)

private fun putEnumOrValue(
    map: JavaOnlyMap,
    key: String,
    buffer: IntArray,
    i: Int,
    values: Array<String>,
) {
  if (BinaryProps.tag(buffer, i) == BinaryProps.INT) {
    map.putString(key, values[buffer[i + 1]])
  } else {
    putValue(map, key, buffer, i)
  }
}

internal fun readEdgeInsets(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> putValue(map, "left", buffer, i)
      1 -> putValue(map, "top", buffer, i)
      2 -> putValue(map, "right", buffer, i)
      3 -> putValue(map, "bottom", buffer, i)
    }
  }
  return map
}

internal fun readPoint(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> putValue(map, "x", buffer, i)
      1 -> putValue(map, "y", buffer, i)
    }
  }
  return map
}

internal fun readSize(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> putValue(map, "width", buffer, i)
      1 -> putValue(map, "height", buffer, i)
    }
  }
  return map
}

private val NATIVE_DRAWABLE_TYPE_VALUES = arrayOf("RippleAndroid", "ThemeAttrAndroid")

internal fun readNativeDrawable(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> putValue(map, "attribute", buffer, i)
      1 -> map.putString("type", NATIVE_DRAWABLE_TYPE_VALUES[buffer[i + 1]])
      2 -> putValue(map, "rippleRadius", buffer, i)
      3 ->
          if (BinaryProps.tag(buffer, i) == BinaryProps.STRUCT)
              map.putMap("color", readPlatformColor(buffer, i))
          else putValue(map, "color", buffer, i)
      4 -> putValue(map, "alpha", buffer, i)
      5 -> putValue(map, "borderless", buffer, i)
    }
  }
  return map
}

private fun readPlatformColor(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> putValue(map, "resource_paths", buffer, i)
      1 -> putValue(map, "fallback", buffer, i)
    }
  }
  return map
}

private val ACCESSIBILITY_CHECKED_VALUES = arrayOf("mixed", "none")

internal fun readAccessibilityState(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> putValue(map, "disabled", buffer, i)
      1 -> putValue(map, "selected", buffer, i)
      2 -> putValue(map, "busy", buffer, i)
      3 -> putValue(map, "expanded", buffer, i)
      4 -> putEnumOrValue(map, "checked", buffer, i, ACCESSIBILITY_CHECKED_VALUES)
    }
  }
  return map
}

internal fun readAccessibilityValue(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> putValue(map, "min", buffer, i)
      1 -> putValue(map, "max", buffer, i)
      2 -> putValue(map, "now", buffer, i)
      3 -> putValue(map, "text", buffer, i)
    }
  }
  return map
}

internal fun readAccessibilityAction(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> putValue(map, "name", buffer, i)
      1 -> putValue(map, "label", buffer, i)
    }
  }
  return map
}

internal fun readBoxShadow(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> putValue(map, "offsetX", buffer, i)
      1 -> putValue(map, "offsetY", buffer, i)
      2 -> putValue(map, "blurRadius", buffer, i)
      3 -> putValue(map, "spreadDistance", buffer, i)
      4 -> putValue(map, "color", buffer, i)
      5 -> putValue(map, "inset", buffer, i)
    }
  }
  return map
}

/** A filter has one field: its function and amount, or its drop shadow. */
internal fun readFilter(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> putValue(map, "blur", buffer, i)
      1 -> putValue(map, "brightness", buffer, i)
      2 -> putValue(map, "contrast", buffer, i)
      3 -> putValue(map, "grayscale", buffer, i)
      4 -> putValue(map, "hueRotate", buffer, i)
      5 -> putValue(map, "invert", buffer, i)
      6 -> putValue(map, "opacity", buffer, i)
      7 -> putValue(map, "saturate", buffer, i)
      8 -> putValue(map, "sepia", buffer, i)
      9 -> map.putMap("dropShadow", readDropShadow(buffer, i))
    }
  }
  return map
}

private fun readDropShadow(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> putValue(map, "offsetX", buffer, i)
      1 -> putValue(map, "offsetY", buffer, i)
      2 -> putValue(map, "standardDeviation", buffer, i)
      3 -> putValue(map, "color", buffer, i)
    }
  }
  return map
}

private val GRADIENT_TYPE_VALUES =
    arrayOf("linear-gradient", "radial-gradient", "conic-gradient", "url")
private val RADIAL_GRADIENT_SHAPE_VALUES = arrayOf("circle", "ellipse")
private val RADIAL_GRADIENT_SIZE_VALUES =
    arrayOf("closest-side", "farthest-side", "closest-corner", "farthest-corner")

internal fun readBackgroundImage(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> map.putString("type", GRADIENT_TYPE_VALUES[buffer[i + 1]])
      1 -> map.putMap("direction", readGradientDirection(buffer, i))
      2 -> map.putArray("colorStops", readStructArray(buffer, i, ::readColorStop))
      3 -> map.putString("shape", RADIAL_GRADIENT_SHAPE_VALUES[buffer[i + 1]])
      4 ->
          if (BinaryProps.tag(buffer, i) == BinaryProps.STRUCT)
              map.putMap("size", readPoint(buffer, i))
          else putEnumOrValue(map, "size", buffer, i, RADIAL_GRADIENT_SIZE_VALUES)
      5 -> map.putMap("position", readEdgeInsets(buffer, i))
      6 -> putValue(map, "from", buffer, i)
      7 -> putValue(map, "uri", buffer, i)
      8 -> putValue(map, "intrinsicWidth", buffer, i)
      9 -> putValue(map, "intrinsicHeight", buffer, i)
    }
  }
  return map
}

private val GRADIENT_DIRECTION_TYPE_VALUES = arrayOf("angle", "keyword")
private val GRADIENT_KEYWORD_VALUES =
    arrayOf("to top right", "to bottom right", "to top left", "to bottom left")

private fun readGradientDirection(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> map.putString("type", GRADIENT_DIRECTION_TYPE_VALUES[buffer[i + 1]])
      1 -> putEnumOrValue(map, "value", buffer, i, GRADIENT_KEYWORD_VALUES)
    }
  }
  return map
}

private fun readColorStop(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> putValue(map, "color", buffer, i)
      1 -> putValue(map, "position", buffer, i)
    }
  }
  return map
}

private val AUTO_VALUES = arrayOf("auto")

/** Each element is a keyword, or a struct whose fields are "auto" or a length. */
internal fun readBackgroundSize(buffer: IntArray, i: Int): ReadableArray? {
  if (BinaryProps.tag(buffer, i) != BinaryProps.ARRAY) {
    return readArray(buffer, i)
  }
  val array = JavaOnlyArray()
  forEachField(buffer, i) { _, element ->
    when (BinaryProps.tag(buffer, element)) {
      BinaryProps.STRUCT -> {
        val size = JavaOnlyMap()
        forEachField(buffer, element) { field, value ->
          when (field) {
            0 -> putEnumOrValue(size, "x", buffer, value, AUTO_VALUES)
            1 -> putEnumOrValue(size, "y", buffer, value, AUTO_VALUES)
          }
        }
        array.pushMap(size)
      }
      BinaryProps.INT -> array.pushString(Id.BACKGROUND_SIZE_VALUES[buffer[element + 1]])
      else -> return readArray(buffer, i)
    }
  }
  return array
}

private val BACKGROUND_REPEAT_VALUES = arrayOf("repeat", "space", "round", "no-repeat")

internal fun readBackgroundRepeat(buffer: IntArray, struct: Int): ReadableMap {
  val map = JavaOnlyMap()
  forEachField(buffer, struct) { field, i ->
    when (field) {
      0 -> map.putString("x", BACKGROUND_REPEAT_VALUES[buffer[i + 1]])
      1 -> map.putString("y", BACKGROUND_REPEAT_VALUES[buffer[i + 1]])
    }
  }
  return map
}
