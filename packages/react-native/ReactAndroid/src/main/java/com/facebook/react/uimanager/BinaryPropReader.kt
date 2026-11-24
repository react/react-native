/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import android.view.View
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.common.annotations.UnstableReactNativeAPI

/**
 * A cursor over the binary props records of one update (see `BinaryPropsWriter.h`). [next] moves it
 * to the next record, and the reads give the value it stands on; the typed reads return [default]
 * for a null value.
 */
@UnstableReactNativeAPI
public class BinaryPropReader
internal constructor(
    public val buffer: IntArray,
    private var nextIndex: Int,
    private val end: Int,
) {
  internal var index: Int = nextIndex

  /** The prop id of the record. */
  public val id: Int
    get() = BinaryProps.propId(buffer, index)

  /** Where the ints of a raw record start in [buffer]. */
  public val rawStart: Int
    get() = index + 2

  /** How many ints a raw record has. */
  public val rawSize: Int
    get() = buffer[index + 1]

  /** Moves to the next record; false after the last one. */
  public fun next(): Boolean {
    if (nextIndex >= end) {
      return false
    }
    index = nextIndex
    nextIndex = BinaryBody.tokenEnd(buffer, index, end)
    return true
  }

  /**
   * A reader over the records inside the raw record this reader stands on: call [next] before each.
   */
  public fun records(): BinaryPropReader {
    require(BinaryProps.tag(buffer, index) == BinaryProps.RAW) {
      "records() requires a Raw section"
    }
    return BinaryPropReader(buffer, rawStart, BinaryBody.tokenEnd(buffer, index, end))
  }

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

  /** An owned lazy array of plain values or maps, which the setter may keep. */
  public fun readArray(): ReadableArray? = BinaryProps.readArray(buffer, index)

  public fun readMap(layout: BinaryStructDescriptor): ReadableMap? =
      BinaryCompactValues.readMap(buffer, index, end, layout)

  public fun readArray(element: BinaryValueDescriptor): ReadableArray? =
      BinaryCompactValues.readArray(buffer, index, end, element)

  /** An owned lazy map, which the setter may keep. */
  public fun readMap(): ReadableMap? = BinaryProps.readMap(buffer, index)

  /** A plain value as the map path holds it: numbers are doubles, arrays and maps are copies. */
  public fun readValue(): Any? = BinaryProps.readValueCopy(buffer, index)

  /**
   * Applies the record through the `@ReactProp` setters of [BaseViewManager], as reflection would;
   * records of other props are skipped.
   */
  public fun <T : View> applyBaseProp(manager: BaseViewManager<T, *>, view: T) {
    manager.setBaseViewPropFromBinary(view, id, buffer, index)
  }

  public fun readValue(descriptor: BinaryValueDescriptor): Any? {
    val next = BinaryBody.tokenEnd(buffer, index, end)
    val owned = buffer.copyOfRange(index, next)
    BinaryBody.validateTaggedValue(owned, 0, owned.size, descriptor)
    return BinaryBody.value(owned, 0, descriptor, tagged = true)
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
