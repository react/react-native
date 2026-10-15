/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap

internal object BinaryCompactValues {
  fun readMap(
      buffer: IntArray,
      start: Int,
      limit: Int,
      layout: BinaryStructDescriptor,
  ): ReadableMap? {
    val end = BinaryBody.tokenEnd(buffer, start, limit)
    if (BinaryProps.isNull(buffer, start)) return null
    require(BinaryProps.tag(buffer, start) == BinaryProps.COMPACT_STRUCT) {
      "Expected a compact binary struct"
    }
    val owned = buffer.copyOfRange(start, end)
    require(BinaryBody.validate(owned, 1, owned.size, layout.value) == owned.size) {
      "Binary struct trailing words"
    }
    return BinaryReadableMap(owned, 1, layout)
  }

  fun readTaggedArray(
      buffer: IntArray,
      start: Int,
      limit: Int,
      descriptor: BinaryValueDescriptor,
  ): ReadableArray? {
    require(descriptor.kind == BinaryValueDescriptor.Kind.ARRAY) { "Expected an array descriptor" }
    return readArray(buffer, start, limit, checkNotNull(descriptor.element))
  }

  private fun validateTaggedElements(
      buffer: IntArray,
      end: Int,
      element: BinaryValueDescriptor,
  ) {
    var cursor = 3
    repeat(buffer[1]) { cursor = BinaryBody.validateTaggedValue(buffer, cursor, end, element) }
    require(cursor == end) { "Binary typed array count mismatch" }
  }

  fun readArray(
      buffer: IntArray,
      start: Int,
      limit: Int,
      element: BinaryValueDescriptor,
  ): ReadableArray? {
    val end = BinaryBody.tokenEnd(buffer, start, limit)
    if (BinaryProps.isNull(buffer, start)) return null
    val tag = BinaryProps.tag(buffer, start)
    require(tag == BinaryProps.COMPACT_STRUCT_ARRAY || tag == BinaryProps.ARRAY) {
      "Expected a typed binary array"
    }
    val owned = buffer.copyOfRange(start, end)
    if (tag == BinaryProps.ARRAY) {
      validateTaggedElements(owned, owned.size, element)
      return BinaryReadableArray(owned, 0, element, tagged = true)
    }
    require(element.isCompactStructElement) { "Compact array requires struct elements" }
    require(BinaryBody.validateArray(owned, 1, owned.size, element) == owned.size) {
      "Binary array trailing words"
    }
    return BinaryReadableArray(owned, 1, element)
  }
}
