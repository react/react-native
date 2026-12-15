/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.bridge

internal object ReadableValueEquality {
  fun mapsEqual(left: ReadableMap, other: Any?): Boolean {
    if (left === other) return true
    if (other !is ReadableMap) return false
    var leftCount = 0
    val keys = left.keySetIterator()
    while (keys.hasNextKey()) {
      val key = keys.nextKey()
      if (!other.hasKey(key) || !valuesEqual(mapValue(left, key), mapValue(other, key)))
          return false
      leftCount++
    }
    var rightCount = 0
    val rightKeys = other.keySetIterator()
    while (rightKeys.hasNextKey()) {
      rightKeys.nextKey()
      rightCount++
    }
    return leftCount == rightCount
  }

  fun arraysEqual(left: ReadableArray, other: Any?): Boolean {
    if (left === other) return true
    if (other !is ReadableArray || left.size() != other.size()) return false
    for (i in 0 until left.size()) {
      if (!valuesEqual(arrayValue(left, i), arrayValue(other, i))) return false
    }
    return true
  }

  fun mapHash(map: ReadableMap): Int {
    var hash = 0
    val keys = map.keySetIterator()
    while (keys.hasNextKey()) {
      val key = keys.nextKey()
      hash += key.hashCode() xor valueHash(mapValue(map, key))
    }
    return hash
  }

  fun arrayHash(array: ReadableArray): Int {
    var hash = 1
    for (i in 0 until array.size()) hash = 31 * hash + valueHash(arrayValue(array, i))
    return hash
  }

  private fun valuesEqual(left: Any?, right: Any?): Boolean =
      when {
        left is Number && right is Number ->
            java.lang.Double.compare(left.toDouble(), right.toDouble()) == 0
        left is ReadableMap -> mapsEqual(left, right)
        left is ReadableArray -> arraysEqual(left, right)
        else -> left == right
      }

  private fun valueHash(value: Any?): Int =
      when (value) {
        is Number -> java.lang.Double.hashCode(value.toDouble())
        is ReadableMap -> mapHash(value)
        is ReadableArray -> arrayHash(value)
        else -> value?.hashCode() ?: 0
      }

  private fun mapValue(map: ReadableMap, key: String): Any? =
      when (map) {
        is JavaOnlyMap -> map.valueForEquality(key)
        is ReadableNativeMap -> map.valueForEquality(key)
        else ->
            when (map.getType(key)) {
              ReadableType.Null -> null
              ReadableType.Boolean -> map.getBoolean(key)
              ReadableType.Number -> map.getDouble(key)
              ReadableType.String -> map.getString(key)
              ReadableType.Map -> map.getMap(key)
              ReadableType.Array -> map.getArray(key)
            }
      }

  private fun arrayValue(array: ReadableArray, index: Int): Any? =
      when (array) {
        is JavaOnlyArray -> array.valueForEquality(index)
        is ReadableNativeArray -> array.valueForEquality(index)
        else ->
            when (array.getType(index)) {
              ReadableType.Null -> null
              ReadableType.Boolean -> array.getBoolean(index)
              ReadableType.Number -> array.getDouble(index)
              ReadableType.String -> array.getString(index)
              ReadableType.Map -> array.getMap(index)
              ReadableType.Array -> array.getArray(index)
            }
      }
}
