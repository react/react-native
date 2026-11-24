/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import com.facebook.react.common.annotations.UnstableReactNativeAPI

@UnstableReactNativeAPI
public class BinaryValueDescriptor
private constructor(
    internal val kind: Kind,
    internal val structure: BinaryStructDescriptor? = null,
    internal val element: BinaryValueDescriptor? = null,
    internal val preservePercentPrecision: Boolean = false,
    arms: List<BinaryValueDescriptor> = emptyList(),
    values: List<Any> = emptyList(),
) {
  internal enum class Kind {
    NULL,
    BOOL,
    INT32,
    FLOAT32,
    FLOAT64,
    PERCENT,
    STRING,
    ENUM,
    STRUCT,
    ARRAY,
    UNION,
    MIXED,
  }

  internal val arms = arms.toList()
  internal val values = values.toList()
  internal val isCompactStructElement: Boolean
    get() =
        kind == Kind.STRUCT ||
            (kind == Kind.UNION &&
                arms.size == 2 &&
                arms[0].kind == Kind.NULL &&
                arms[1].kind == Kind.STRUCT)

  internal val fixedWidth: Int =
      when (kind) {
        Kind.NULL -> 0
        Kind.BOOL,
        Kind.INT32,
        Kind.FLOAT32,
        Kind.PERCENT,
        Kind.ENUM -> 1
        Kind.FLOAT64 -> 2
        Kind.UNION ->
            this.arms.first().fixedWidth.let { width ->
              if (width >= 0 && this.arms.all { it.fixedWidth == width }) 1 + width else -1
            }
        else -> -1
      }

  public companion object {
    @JvmField public val NULL: BinaryValueDescriptor = BinaryValueDescriptor(Kind.NULL)
    @JvmField public val BOOL: BinaryValueDescriptor = BinaryValueDescriptor(Kind.BOOL)
    @JvmField public val INT32: BinaryValueDescriptor = BinaryValueDescriptor(Kind.INT32)
    @JvmField public val FLOAT32: BinaryValueDescriptor = BinaryValueDescriptor(Kind.FLOAT32)
    @JvmField public val FLOAT64: BinaryValueDescriptor = BinaryValueDescriptor(Kind.FLOAT64)
    @JvmField
    public val PERCENT_EXACT: BinaryValueDescriptor =
        BinaryValueDescriptor(Kind.PERCENT, preservePercentPrecision = true)
    @JvmField public val PERCENT: BinaryValueDescriptor = BinaryValueDescriptor(Kind.PERCENT)
    @JvmField public val STRING: BinaryValueDescriptor = BinaryValueDescriptor(Kind.STRING)
    @JvmField public val MIXED: BinaryValueDescriptor = BinaryValueDescriptor(Kind.MIXED)

    @JvmStatic
    public fun structure(layout: BinaryStructDescriptor): BinaryValueDescriptor =
        BinaryValueDescriptor(Kind.STRUCT, structure = layout)

    @JvmStatic
    public fun array(element: BinaryValueDescriptor): BinaryValueDescriptor =
        BinaryValueDescriptor(Kind.ARRAY, element = element)

    @JvmStatic
    public fun union(vararg arms: BinaryValueDescriptor): BinaryValueDescriptor {
      require(arms.isNotEmpty()) { "Empty binary union" }
      return BinaryValueDescriptor(Kind.UNION, arms = arms.asList())
    }

    @JvmStatic
    public fun enumeration(vararg values: String): BinaryValueDescriptor {
      require(values.isNotEmpty()) { "Empty binary enum" }
      return BinaryValueDescriptor(Kind.ENUM, values = values.asList())
    }

    @JvmStatic
    public fun numericEnumeration(vararg values: Double): BinaryValueDescriptor {
      require(values.isNotEmpty()) { "Empty binary enum" }
      return BinaryValueDescriptor(Kind.ENUM, values = values.asList())
    }
  }
}

@UnstableReactNativeAPI
public class BinaryStructDescriptor(vararg fields: Field) {
  public class Field
  @JvmOverloads
  public constructor(
      public val id: Int,
      public val name: String,
      public val value: BinaryValueDescriptor,
      public val optional: Boolean = false,
  )

  internal val value: BinaryValueDescriptor = BinaryValueDescriptor.structure(this)
  internal val fields: List<Field> = fields.toList()
  internal val byName: Map<String, Int> =
      this.fields.mapIndexed { i, field -> field.name to i }.toMap()
  internal val maskWords: Int = (fields.size + 31) / 32
  internal val fixedPrefix: Int =
      this.fields.indexOfFirst { it.value.fixedWidth < 0 }.let { if (it < 0) fields.size else it }
  private val widths: IntArray =
      this.fields.take(fixedPrefix).map { it.value.fixedWidth }.distinct().toIntArray()
  private val widthMasks: Array<IntArray> =
      Array(widths.size) { group ->
        IntArray(maskWords).also { masks ->
          for (i in 0 until fixedPrefix) {
            if (fields[i].value.fixedWidth == widths[group])
                masks[i / 32] = masks[i / 32] or (1 shl (i % 32))
          }
        }
      }

  init {
    require(fields.all { it.id >= 0 && it.name.isNotEmpty() }) { "Invalid binary field" }
    require(
        this.byName.size == fields.size && fields.map { it.id }.distinct().size == fields.size
    ) {
      "Duplicate binary field"
    }
  }

  internal fun prefixWords(buffer: IntArray, masks: Int, before: Int): Int {
    var result = 0
    for (group in widths.indices) {
      val bits = widthMasks[group]
      var present = 0
      for (word in 0 until before / 32) present +=
          Integer.bitCount(buffer[masks + word] and bits[word])
      if (before % 32 != 0) {
        val word = before / 32
        present +=
            Integer.bitCount(buffer[masks + word] and bits[word] and (-1 ushr (32 - before % 32)))
      }
      result += widths[group] * present
    }
    return result
  }
}
