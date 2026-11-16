/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import com.facebook.react.bridge.Dynamic
import com.facebook.react.bridge.DynamicFromArray
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableType
import com.facebook.react.bridge.ReadableValueEquality

internal class BinaryReadableArray(
    internal val buffer: IntArray,
    internal val start: Int,
    private val element: BinaryValueDescriptor? = null,
    private val tagged: Boolean = element == null,
) : ReadableArray {
  private val first: Int
    get() = start + if (tagged) 3 else 2

  @Volatile private var cursor: Long = first.toLong() and 0xffffffffL

  internal fun isTaggedRecord(propId: Int): Boolean =
      tagged &&
          element == null &&
          BinaryProps.tag(buffer, start) == BinaryProps.ARRAY &&
          BinaryProps.propId(buffer, start) == propId

  private fun at(index: Int): Int =
      if (tagged) at(index) { BinaryProps.next(buffer, it) }
      else at(index) { BinaryBody.skip(buffer, it, checkNotNull(element)) }

  internal inline fun at(index: Int, next: (Int) -> Int): Int {
    if (index < 0 || index >= size()) throw IndexOutOfBoundsException("$index of ${size()}")
    val width = if (tagged) -1 else element?.fixedWidth ?: -1
    if (width >= 0) return first + index * width
    val cached = cursor
    val cachedIndex = (cached ushr 32).toInt()
    var current = if (cachedIndex <= index) cachedIndex else 0
    var position = if (cachedIndex <= index) cached.toInt() else first
    while (current < index) {
      position = next(position)
      current++
    }
    cursor = (index.toLong() shl 32) or (position.toLong() and 0xffffffffL)
    return position
  }

  override fun size(): Int = buffer[start + if (tagged) 1 else 0]

  override fun isNull(index: Int): Boolean = getType(index) == ReadableType.Null

  override fun getType(index: Int): ReadableType =
      BinaryBody.type(buffer, at(index), element, tagged)

  override fun getBoolean(index: Int): Boolean =
      BinaryBody.boolean(buffer, at(index), element, tagged)

  override fun getDouble(index: Int): Double = BinaryBody.number(buffer, at(index), element, tagged)

  override fun getInt(index: Int): Int = getDouble(index).toInt()

  override fun getLong(index: Int): Long = getDouble(index).toLong()

  override fun getString(index: Int): String? =
      BinaryBody.string(buffer, at(index), element, tagged)

  override fun getMap(index: Int): ReadableMap? = BinaryBody.map(buffer, at(index), element, tagged)

  override fun getArray(index: Int): ReadableArray? =
      BinaryBody.array(buffer, at(index), element, tagged)

  override fun getDynamic(index: Int): Dynamic {
    at(index)
    return DynamicFromArray.create(this, index)
  }

  override fun toArrayList(): ArrayList<Any?> {
    val result = ArrayList<Any?>(size())
    for (index in 0 until size()) result.add(
        binaryPlainValue(BinaryBody.value(buffer, at(index), element, tagged))
    )
    return result
  }

  override fun equals(other: Any?): Boolean =
      when {
        this === other -> true
        other is BinaryReadableArray &&
            tagged &&
            other.tagged &&
            element == null &&
            other.element == null ->
            BinaryProps.equalTokens(buffer, start, other.buffer, other.start)
        else -> ReadableValueEquality.arraysEqual(this, other)
      }

  override fun hashCode(): Int = ReadableValueEquality.arrayHash(this)

  override fun toString(): String = toArrayList().toString()
}

internal fun binaryPlainValue(value: Any?): Any? =
    when (value) {
      is ReadableMap -> value.toHashMap()
      is ReadableArray -> value.toArrayList()
      else -> value
    }
