/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import android.view.View
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.WritableMap
import com.facebook.react.common.annotations.UnstableReactNativeAPI

/**
 * A cursor over the binary props records of one update (see `BinaryPropsWriter.h`), or over the
 * fields of one struct. [next] moves it to the next record or field, and the reads give the value
 * it stands on; the typed reads return [default] for a null value.
 */
@UnstableReactNativeAPI
public class BinaryPropReader
internal constructor(
    public val buffer: IntArray,
    private var nextIndex: Int,
    private val end: Int,
) {
  internal var index: Int = nextIndex

  /** The prop id of a record, or the field id of a struct field. */
  public val id: Int
    get() = BinaryProps.propId(buffer, index)

  /** Where the ints of a raw record start in [buffer]. */
  public val rawStart: Int
    get() = index + 2

  /** How many ints a raw record has. */
  public val rawSize: Int
    get() = buffer[index + 1]

  /** Moves to the next record or field; false after the last one. */
  public fun next(): Boolean {
    if (nextIndex >= end) {
      return false
    }
    index = nextIndex
    nextIndex = BinaryProps.next(buffer, index)
    return true
  }

  /**
   * A reader over the fields of the struct this reader stands on, or over the elements of an array:
   * call [next] before each.
   */
  public fun fields(): BinaryPropReader =
      BinaryPropReader(buffer, index + 3, BinaryProps.next(buffer, index))

  /**
   * A reader over the records inside the raw record this reader stands on: call [next] before each.
   */
  public fun records(): BinaryPropReader = BinaryPropReader(buffer, rawStart, rawStart + rawSize)

  public fun isNull(): Boolean = BinaryProps.isNull(buffer, index)

  @JvmOverloads
  public fun readBoolean(default: Boolean = false): Boolean =
      BinaryProps.readBoolean(buffer, index, default)

  @JvmOverloads
  public fun readInt(default: Int = 0): Int = BinaryProps.readInt(buffer, index, default)

  @JvmOverloads
  public fun readFloat(default: Float = 0f): Float = BinaryProps.readFloat(buffer, index, default)

  @JvmOverloads
  public fun readDouble(default: Double = 0.0): Double =
      BinaryProps.readDouble(buffer, index, default)

  public fun readString(): String? = BinaryProps.readString(buffer, index)

  /** A copy of an array of plain values or maps, which the setter may keep. */
  public fun readArray(): ReadableArray? = BinaryProps.readArray(buffer, index)

  /** An array of structs, each read by [readStruct]. */
  public fun readArray(readStruct: StructReader): ReadableArray? {
    if (isNull()) {
      return null
    }
    val array = JavaOnlyArray()
    val elements = fields()
    while (elements.next()) {
      array.pushMap(readStruct.read(elements))
    }
    return array
  }

  /** A copy of a map, which the setter may keep. */
  public fun readMap(): ReadableMap? = BinaryProps.readMap(buffer, index)

  /** A plain value as the map path holds it: numbers are doubles, arrays and maps are copies. */
  public fun readValue(): Any? = BinaryProps.readValueCopy(buffer, index)

  /** Puts a plain value into [map] as the map path holds it, such as a dimension field. */
  public fun putValue(map: WritableMap, key: String) {
    BinaryProps.putValue(map, key, buffer, index)
  }

  /**
   * Applies the record through the `@ReactProp` setters of [BaseViewManager], as reflection would;
   * records of other props are skipped.
   */
  public fun <T : View> applyBaseProp(manager: BaseViewManager<T, *>, view: T) {
    manager.setBaseViewPropFromBinary(view, id, buffer, index)
  }

  /** Reads the struct a reader stands on, such as one element of an array of structs. */
  public fun interface StructReader {
    public fun read(struct: BinaryPropReader): ReadableMap
  }

  /** Called with each record of an update. */
  public fun interface Action {
    public fun apply(propId: Int, reader: BinaryPropReader)
  }

  public companion object {
    /** Calls [action] for each record in [start, end) of [buffer], with one reader on it. */
    @JvmStatic
    public fun forEach(buffer: IntArray, start: Int, end: Int, action: Action) {
      val reader = BinaryPropReader(buffer, start, end)
      while (reader.next()) {
        action.apply(reader.id, reader)
      }
    }

    /**
     * The string C++ `appendCodePoints` wrote at [start] of [buffer] inside a raw record: the
     * number of code points, then one int per code point. It takes `1 + buffer[start]` ints.
     */
    @JvmStatic
    public fun readCodePoints(buffer: IntArray, start: Int): String =
        String(buffer, start + 1, buffer[start])
  }
}
