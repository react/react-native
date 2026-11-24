/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableType
import com.facebook.react.bridge.UnexpectedNativeTypeException
import com.facebook.react.uimanager.BinaryValueDescriptor.Kind

internal object BinaryBody {
  fun end(buffer: IntArray, start: Int, limit: Int, header: Int, length: Int): Int {
    require(start >= 0 && limit <= buffer.size && start <= limit - header) {
      "Truncated binary header"
    }
    val words = buffer[start + length]
    require(words >= 0 && words <= limit - start - header) { "Invalid binary payload length" }
    return start + header + words
  }

  fun tokenEnd(buffer: IntArray, start: Int, limit: Int): Int {
    require(start >= 0 && start < limit && limit <= buffer.size) { "Missing binary token" }
    val size =
        when (BinaryProps.tag(buffer, start)) {
          BinaryProps.NULL -> 1
          BinaryProps.BOOL,
          BinaryProps.INT,
          BinaryProps.FLOAT,
          BinaryProps.PERCENT -> 2
          BinaryProps.DOUBLE -> 3
          BinaryProps.STRING,
          BinaryProps.RAW,
          BinaryProps.COMPACT_STRUCT -> return end(buffer, start, limit, 2, 1)
          BinaryProps.ARRAY,
          BinaryProps.MAP,
          BinaryProps.COMPACT_STRUCT_ARRAY -> {
            val result = end(buffer, start, limit, 3, 2)
            require(buffer[start + 1] >= 0) { "Negative binary count" }
            return result
          }
          else -> throw IllegalArgumentException("Unknown binary tag")
        }
    require(size <= limit - start) { "Truncated binary scalar" }
    return start + size
  }

  fun present(buffer: IntArray, masks: Int, ordinal: Int): Boolean =
      buffer[masks + ordinal / 32] and (1 shl (ordinal % 32)) != 0

  fun validate(buffer: IntArray, start: Int, limit: Int, descriptor: BinaryValueDescriptor): Int {
    require(start in 0..limit && limit <= buffer.size) { "Invalid binary body span" }
    if (descriptor.fixedWidth >= 0)
        require(descriptor.fixedWidth <= limit - start) { "Truncated binary body" }
    return when (descriptor.kind) {
      Kind.NULL -> start
      Kind.BOOL -> {
        require(buffer[start] == 0 || buffer[start] == 1) { "Invalid binary boolean" }
        start + 1
      }
      Kind.INT32,
      Kind.FLOAT32,
      Kind.PERCENT -> start + 1
      Kind.FLOAT64 -> start + 2
      Kind.ENUM -> {
        require(buffer[start] in descriptor.values.indices) { "Invalid binary enum" }
        start + 1
      }
      Kind.STRING -> end(buffer, start, limit, 1, 0)
      Kind.UNION -> {
        require(start < limit && buffer[start] in descriptor.arms.indices) {
          "Invalid binary union selector"
        }
        validate(buffer, start + 1, limit, descriptor.arms[buffer[start]])
      }
      Kind.STRUCT -> {
        val end = end(buffer, start, limit, 1, 0)
        val layout = checkNotNull(descriptor.structure)
        val masks = start + 1
        require(layout.maskWords <= end - masks) { "Truncated binary presence mask" }
        val count = layout.fields.size
        if (count % 32 != 0)
            require(buffer[masks + layout.maskWords - 1] ushr (count % 32) == 0) {
              "Invalid unused presence bits"
            }
        var cursor = masks + layout.maskWords
        for ((i, field) in layout.fields.withIndex()) {
          if (present(buffer, masks, i)) cursor = validate(buffer, cursor, end, field.value)
          else require(field.optional) { "Missing required binary field ${field.name}" }
        }
        require(cursor == end) { "Binary struct length mismatch" }
        end
      }
      Kind.ARRAY -> validateArray(buffer, start, limit, checkNotNull(descriptor.element))
      Kind.MIXED -> validateTagged(buffer, start, limit)
    }
  }

  fun validateArray(buffer: IntArray, start: Int, limit: Int, element: BinaryValueDescriptor): Int {
    val end = end(buffer, start, limit, 2, 1)
    val count = buffer[start]
    require(count >= 0) { "Negative binary array count" }
    var cursor = start + 2
    if (element.fixedWidth != 0) repeat(count) { cursor = validate(buffer, cursor, end, element) }
    require(cursor == end) { "Binary array length mismatch" }
    return end
  }

  fun validateTagged(buffer: IntArray, start: Int, limit: Int): Int {
    val end = tokenEnd(buffer, start, limit)
    when (BinaryProps.tag(buffer, start)) {
      BinaryProps.ARRAY,
      BinaryProps.MAP -> {
        val map = BinaryProps.tag(buffer, start) == BinaryProps.MAP
        var cursor = start + 3
        repeat(buffer[start + 1]) {
          if (map) {
            require(cursor < end && BinaryProps.tag(buffer, cursor) == BinaryProps.STRING) {
              "Binary map requires string keys"
            }
            cursor = tokenEnd(buffer, cursor, end)
          }
          cursor = validateTagged(buffer, cursor, end)
        }
        require(cursor == end) { "Binary container count mismatch" }
      }
      BinaryProps.BOOL ->
          require(buffer[start + 1] == 0 || buffer[start + 1] == 1) { "Invalid binary boolean" }
      BinaryProps.RAW,
      BinaryProps.COMPACT_STRUCT,
      BinaryProps.COMPACT_STRUCT_ARRAY ->
          throw IllegalArgumentException("Binary value requires a descriptor")
    }
    return end
  }

  fun skip(buffer: IntArray, start: Int, descriptor: BinaryValueDescriptor): Int =
      when (descriptor.kind) {
        Kind.STRING,
        Kind.STRUCT -> start + 1 + buffer[start]
        Kind.ARRAY -> start + 2 + buffer[start + 1]
        Kind.UNION -> skip(buffer, start + 1, descriptor.arms[buffer[start]])
        Kind.MIXED -> BinaryProps.next(buffer, start)
        else -> start + descriptor.fixedWidth
      }

  fun taggedDescriptor(
      buffer: IntArray,
      start: Int,
      descriptor: BinaryValueDescriptor,
  ): BinaryValueDescriptor {
    if (descriptor.kind != Kind.UNION) return descriptor
    val kind =
        when (BinaryProps.tag(buffer, start)) {
          BinaryProps.COMPACT_STRUCT -> Kind.STRUCT
          BinaryProps.COMPACT_STRUCT_ARRAY,
          BinaryProps.ARRAY -> Kind.ARRAY
          BinaryProps.INT -> Kind.ENUM
          BinaryProps.PERCENT -> Kind.PERCENT
          else -> return descriptor
        }
    var selected: BinaryValueDescriptor? = null
    for (arm in descriptor.arms) if (arm.kind == kind) {
      require(selected == null) { "Ambiguous tagged binary union" }
      selected = arm
    }
    if (selected == null && BinaryProps.tag(buffer, start) == BinaryProps.INT) return descriptor
    return requireNotNull(selected) { "Missing tagged binary union arm" }
  }

  inline fun <T> resolved(
      buffer: IntArray,
      start: Int,
      descriptor: BinaryValueDescriptor?,
      tagged: Boolean = false,
      block: (Int, BinaryValueDescriptor?) -> T,
  ): T {
    var position = start
    var layout = descriptor
    if (tagged && layout != null) {
      val tag = BinaryProps.tag(buffer, start)
      if (
          tag == BinaryProps.INT ||
              tag == BinaryProps.PERCENT ||
              tag == BinaryProps.COMPACT_STRUCT ||
              tag == BinaryProps.COMPACT_STRUCT_ARRAY
      ) {
        layout = taggedDescriptor(buffer, start, layout)
        if (
            (tag == BinaryProps.INT && layout.kind != Kind.ENUM) ||
                (tag == BinaryProps.PERCENT && layout.kind != Kind.PERCENT)
        )
            layout = null
        else position++
      } else layout = null
    }
    while (layout?.kind == Kind.UNION) layout = layout.arms[buffer[position++]]
    return block(position, if (layout?.kind == Kind.MIXED) null else layout)
  }

  fun validateTaggedValue(
      buffer: IntArray,
      start: Int,
      limit: Int,
      descriptor: BinaryValueDescriptor,
  ): Int {
    val end = tokenEnd(buffer, start, limit)
    when (BinaryProps.tag(buffer, start)) {
      BinaryProps.COMPACT_STRUCT,
      BinaryProps.COMPACT_STRUCT_ARRAY -> {
        val layout = taggedDescriptor(buffer, start, descriptor)
        require(
            if (BinaryProps.tag(buffer, start) == BinaryProps.COMPACT_STRUCT)
                layout.kind == Kind.STRUCT
            else layout.kind == Kind.ARRAY && layout.element?.isCompactStructElement == true
        ) {
          "Compact binary tag does not match descriptor"
        }
        require(validate(buffer, start + 1, end, layout) == end) {
          "Binary typed token trailing words"
        }
      }
      BinaryProps.ARRAY -> {
        val layout = taggedDescriptor(buffer, start, descriptor)
        require(layout.kind == Kind.ARRAY) { "Missing binary array descriptor" }
        var cursor = start + 3
        repeat(buffer[start + 1]) {
          cursor = validateTaggedValue(buffer, cursor, end, checkNotNull(layout.element))
        }
        require(cursor == end) { "Binary typed array count mismatch" }
      }
      BinaryProps.INT -> {
        val layout = taggedDescriptor(buffer, start, descriptor)
        if (layout.kind == Kind.ENUM) require(validate(buffer, start + 1, end, layout) == end)
      }
      else -> validateTagged(buffer, start, limit)
    }
    return end
  }

  fun type(
      buffer: IntArray,
      start: Int,
      descriptor: BinaryValueDescriptor?,
      tagged: Boolean = false,
  ): ReadableType =
      resolved(buffer, start, descriptor, tagged) { position, layout ->
        when (layout?.kind) {
          null -> BinaryProps.readType(buffer, position)
          Kind.NULL -> ReadableType.Null
          Kind.BOOL -> ReadableType.Boolean
          Kind.INT32,
          Kind.FLOAT32,
          Kind.FLOAT64 -> ReadableType.Number
          Kind.STRING,
          Kind.PERCENT -> ReadableType.String
          Kind.ENUM ->
              if (layout.values[buffer[position]] is Number) ReadableType.Number
              else ReadableType.String
          Kind.STRUCT -> ReadableType.Map
          Kind.ARRAY -> ReadableType.Array
          else -> error("Unresolved binary descriptor")
        }
      }

  fun expect(
      buffer: IntArray,
      position: Int,
      descriptor: BinaryValueDescriptor?,
      expected: ReadableType,
      tagged: Boolean = false,
  ) {
    val actual = type(buffer, position, descriptor, tagged)
    if (actual != expected) throw UnexpectedNativeTypeException("Expected $expected, got $actual")
  }

  fun boolean(
      buffer: IntArray,
      start: Int,
      descriptor: BinaryValueDescriptor?,
      tagged: Boolean = false,
  ): Boolean {
    expect(buffer, start, descriptor, ReadableType.Boolean, tagged)
    return resolved(buffer, start, descriptor, tagged) { position, layout ->
      if (layout == null) BinaryProps.readBoolean(buffer, position) else buffer[position] != 0
    }
  }

  fun number(
      buffer: IntArray,
      start: Int,
      descriptor: BinaryValueDescriptor?,
      tagged: Boolean = false,
  ): Double {
    expect(buffer, start, descriptor, ReadableType.Number, tagged)
    return resolved(buffer, start, descriptor, tagged) { position, layout ->
      when (layout?.kind) {
        null -> BinaryProps.readDouble(buffer, position)
        Kind.INT32 -> buffer[position].toDouble()
        Kind.FLOAT32 -> Float.fromBits(buffer[position]).toDouble()
        Kind.FLOAT64 ->
            Double.fromBits(
                (buffer[position].toLong() shl 32) or
                    (buffer[position + 1].toLong() and 0xffffffffL)
            )
        Kind.ENUM -> (layout.values[buffer[position]] as Number).toDouble()
        else -> error("Invalid binary number descriptor")
      }
    }
  }

  fun string(
      buffer: IntArray,
      start: Int,
      descriptor: BinaryValueDescriptor?,
      tagged: Boolean = false,
  ): String? {
    if (type(buffer, start, descriptor, tagged) == ReadableType.Null) return null
    expect(buffer, start, descriptor, ReadableType.String, tagged)
    return resolved(buffer, start, descriptor, tagged) { position, layout ->
      when (layout?.kind) {
        null -> BinaryProps.readString(buffer, position)
        Kind.STRING -> String(buffer, position + 1, buffer[position])
        Kind.PERCENT ->
            BinaryPercent.format(Float.fromBits(buffer[position]), layout.preservePercentPrecision)
        Kind.ENUM -> layout.values[buffer[position]] as String
        else -> error("Invalid binary string descriptor")
      }
    }
  }

  fun map(
      buffer: IntArray,
      start: Int,
      descriptor: BinaryValueDescriptor?,
      tagged: Boolean = false,
  ): ReadableMap? {
    if (type(buffer, start, descriptor, tagged) == ReadableType.Null) return null
    expect(buffer, start, descriptor, ReadableType.Map, tagged)
    if (tagged && BinaryProps.tag(buffer, start) == BinaryProps.MAP)
        return BinaryReadableMap(buffer, start)
    return resolved(buffer, start, descriptor, tagged) { position, layout ->
      BinaryReadableMap(buffer, position, layout?.structure)
    }
  }

  fun array(
      buffer: IntArray,
      start: Int,
      descriptor: BinaryValueDescriptor?,
      tagged: Boolean = false,
  ): BinaryReadableArray? {
    if (type(buffer, start, descriptor, tagged) == ReadableType.Null) return null
    expect(buffer, start, descriptor, ReadableType.Array, tagged)
    if (tagged && BinaryProps.tag(buffer, start) == BinaryProps.ARRAY) {
      val layout = descriptor?.let { taggedDescriptor(buffer, start, it) }
      return BinaryReadableArray(buffer, start, layout?.element, tagged = true)
    }
    return resolved(buffer, start, descriptor, tagged) { position, layout ->
      BinaryReadableArray(buffer, position, layout?.element, tagged = layout == null)
    }
  }

  fun value(
      buffer: IntArray,
      start: Int,
      descriptor: BinaryValueDescriptor?,
      tagged: Boolean = false,
  ): Any? =
      when (type(buffer, start, descriptor, tagged)) {
        ReadableType.Null -> null
        ReadableType.Boolean -> boolean(buffer, start, descriptor, tagged)
        ReadableType.Number -> number(buffer, start, descriptor, tagged)
        ReadableType.String -> string(buffer, start, descriptor, tagged)
        ReadableType.Map -> map(buffer, start, descriptor, tagged)
        ReadableType.Array -> array(buffer, start, descriptor, tagged)
      }
}
