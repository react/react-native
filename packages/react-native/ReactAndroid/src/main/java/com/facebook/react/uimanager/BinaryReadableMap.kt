/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import com.facebook.react.bridge.Dynamic
import com.facebook.react.bridge.DynamicFromMap
import com.facebook.react.bridge.NoSuchKeyException
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableMapKeySetIterator
import com.facebook.react.bridge.ReadableType
import com.facebook.react.bridge.ReadableValueEquality

internal class BinaryReadableMap(
    private val buffer: IntArray,
    private val start: Int,
    private val layout: BinaryStructDescriptor? = null,
) : ReadableMap {
  private fun ordinal(name: String): Int {
    val ordinal = layout?.byName?.get(name) ?: return -1
    return if (BinaryBody.present(buffer, start + 1, ordinal)) ordinal else -1
  }

  private fun valueIndex(name: String): Int {
    if (layout != null) {
      val target = ordinal(name)
      if (target < 0) return -1
      val masks = start + 1
      val prefix = minOf(target, layout.fixedPrefix)
      var position = masks + layout.maskWords + layout.prefixWords(buffer, masks, prefix)
      for (i in prefix until target) {
        if (BinaryBody.present(buffer, masks, i))
            position = BinaryBody.skip(buffer, position, layout.fields[i].value)
      }
      return position
    }
    var position = start + 3
    repeat(buffer[start + 1]) {
      val value = BinaryProps.next(buffer, position)
      if (BinaryProps.readString(buffer, position) == name) return value
      position = BinaryProps.next(buffer, value)
    }
    return -1
  }

  private fun at(name: String): Int =
      valueIndex(name).also { if (it < 0) throw NoSuchKeyException(name) }

  private fun descriptor(name: String): BinaryValueDescriptor? =
      layout?.let { it.fields[checkNotNull(it.byName[name])].value }

  override fun hasKey(name: String): Boolean =
      if (layout != null) ordinal(name) >= 0 else valueIndex(name) >= 0

  override fun isNull(name: String): Boolean =
      BinaryBody.type(buffer, at(name), descriptor(name)) == ReadableType.Null

  override fun getType(name: String): ReadableType =
      BinaryBody.type(buffer, at(name), descriptor(name))

  override fun getBoolean(name: String): Boolean =
      BinaryBody.boolean(buffer, at(name), descriptor(name))

  override fun getDouble(name: String): Double =
      BinaryBody.number(buffer, at(name), descriptor(name))

  override fun getInt(name: String): Int = getDouble(name).toInt()

  override fun getLong(name: String): Long = getDouble(name).toLong()

  override fun getString(name: String): String? {
    val position = valueIndex(name)
    return if (position < 0) null else BinaryBody.string(buffer, position, descriptor(name))
  }

  override fun getMap(name: String): ReadableMap? {
    val position = valueIndex(name)
    return if (position < 0) null else BinaryBody.map(buffer, position, descriptor(name))
  }

  override fun getArray(name: String): ReadableArray? {
    val position = valueIndex(name)
    return if (position < 0) null else BinaryBody.array(buffer, position, descriptor(name))
  }

  override fun getDynamic(name: String): Dynamic = DynamicFromMap.create(this, name)

  override fun keySetIterator(): ReadableMapKeySetIterator =
      object : ReadableMapKeySetIterator {
        var ordinal = 0
        var position = start + 3

        private fun advance() {
          if (layout != null)
              while (
                  ordinal < layout.fields.size && !BinaryBody.present(buffer, start + 1, ordinal)
              ) ordinal++
        }

        override fun hasNextKey(): Boolean {
          advance()
          return ordinal < (layout?.fields?.size ?: buffer[start + 1])
        }

        override fun nextKey(): String {
          if (!hasNextKey()) throw NoSuchElementException()
          if (layout != null) return layout.fields[ordinal++].name
          val key = checkNotNull(BinaryProps.readString(buffer, position))
          position = BinaryProps.next(buffer, BinaryProps.next(buffer, position))
          ordinal++
          return key
        }
      }

  override val entryIterator: Iterator<Map.Entry<String, Any?>>
    get() =
        object : Iterator<Map.Entry<String, Any?>> {
          var ordinal = 0
          var position = start + if (layout == null) 3 else 1 + layout.maskWords

          private fun advance() {
            if (layout != null)
                while (
                    ordinal < layout.fields.size && !BinaryBody.present(buffer, start + 1, ordinal)
                ) ordinal++
          }

          override fun hasNext(): Boolean {
            advance()
            return ordinal < (layout?.fields?.size ?: buffer[start + 1])
          }

          override fun next(): Map.Entry<String, Any?> {
            if (!hasNext()) throw NoSuchElementException()
            val name: String
            val valuePosition: Int
            val valueDescriptor: BinaryValueDescriptor?
            if (layout != null) {
              val field = layout.fields[ordinal]
              name = field.name
              valuePosition = position
              valueDescriptor = field.value
              position = BinaryBody.skip(buffer, position, field.value)
            } else {
              name = checkNotNull(BinaryProps.readString(buffer, position))
              valuePosition = BinaryProps.next(buffer, position)
              valueDescriptor = null
              position = BinaryProps.next(buffer, valuePosition)
            }
            ordinal++
            return object : Map.Entry<String, Any?> {
              override val key: String = name
              override val value: Any?
                get() = BinaryBody.value(buffer, valuePosition, valueDescriptor)
            }
          }
        }

  override fun toHashMap(): HashMap<String, Any?> {
    val result = HashMap<String, Any?>()
    for (entry in entryIterator) result[entry.key] = binaryPlainValue(entry.value)
    return result
  }

  override fun equals(other: Any?): Boolean = ReadableValueEquality.mapsEqual(this, other)

  override fun hashCode(): Int = ReadableValueEquality.mapHash(this)

  override fun toString(): String = toHashMap().toString()
}
