/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import com.facebook.common.logging.FLog
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.Dynamic
import com.facebook.react.bridge.DynamicFromObject
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.NoSuchKeyException
import com.facebook.react.bridge.ReactNoCrashSoftException
import com.facebook.react.bridge.ReactSoftExceptionLogger
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableMapKeySetIterator
import com.facebook.react.bridge.ReadableType
import com.facebook.react.bridge.UnexpectedNativeTypeException
import com.facebook.react.bridge.WritableMap
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.build.ReactBuildConfig
import com.facebook.react.views.image.readImageProp
import com.facebook.react.views.scroll.readScrollViewProp
import com.facebook.react.views.text.readParagraphProp
import java.util.AbstractMap
import org.json.JSONObject

/**
 * Reads the binary props records that C++ `BinaryPropsWriter` writes into a mount transaction's int
 * buffer. A record is a value token whose first int is `propId shl 8 or tag`; a struct field
 * carries its field id the same way, and inside arrays and maps the first int is the tag alone. The
 * readers below take the index of a token and give a setter the value reflection would give it from
 * the map the record decodes to. Structs have no names on the wire: each struct has its own read
 * function, which names its fields.
 */
internal object BinaryProps {
  const val NULL: Int = 0
  const val BOOL: Int = 1
  const val INT: Int = 2
  const val FLOAT: Int = 3
  const val DOUBLE: Int = 4
  const val PERCENT: Int = 5
  const val STRING: Int = 6
  const val ARRAY: Int = 7
  const val MAP: Int = 8
  const val STRUCT: Int = 9
  const val RAW: Int = 10

  fun equalTokens(left: IntArray, a: Int, right: IntArray, b: Int): Boolean {
    val type = readType(left, a)
    if (type != readType(right, b)) return false
    return when (type) {
      ReadableType.Null -> true
      ReadableType.Boolean -> readBoolean(left, a) == readBoolean(right, b)
      ReadableType.Number -> readDouble(left, a).compareTo(readDouble(right, b)) == 0
      ReadableType.String -> readString(left, a) == readString(right, b)
      ReadableType.Array,
      ReadableType.Map -> {
        if (tag(left, a) != tag(right, b) || left[a + 1] != right[b + 1]) return false
        if (tag(left, a) == MAP && left[a + 1] > 1) {
          return BinaryReadableMap(left, a).toHashMap() == BinaryReadableMap(right, b).toHashMap()
        }
        var i = a + 3
        var j = b + 3
        val end = next(left, a)
        while (i < end) {
          if (!equalTokens(left, i, right, j)) return false
          i = next(left, i)
          j = next(right, j)
        }
        true
      }
    }
  }

  @JvmStatic fun propId(buffer: IntArray, i: Int): Int = buffer[i] ushr 8

  @JvmStatic fun tag(buffer: IntArray, i: Int): Int = buffer[i] and 0xff

  @JvmStatic
  fun isTransformRecord(value: ReadableArray?): Boolean =
      value is BinaryReadableArray &&
          propId(value.buffer, value.start) == BinaryPropIds.View.TRANSFORM

  /** The index after the token at [i]. */
  @JvmStatic
  fun next(buffer: IntArray, i: Int): Int =
      when (tag(buffer, i)) {
        NULL -> i + 1
        DOUBLE -> i + 3
        STRING,
        RAW -> i + 2 + buffer[i + 1]
        ARRAY,
        MAP,
        STRUCT -> i + 3 + buffer[i + 2]
        else -> i + 2
      }

  fun isNull(buffer: IntArray, i: Int): Boolean = tag(buffer, i) == NULL

  fun readBoolean(buffer: IntArray, i: Int, default: Boolean = false): Boolean =
      when (tag(buffer, i)) {
        NULL -> default
        BOOL -> buffer[i + 1] != 0
        else -> throw unexpected(buffer, i, "a boolean")
      }

  fun readDouble(buffer: IntArray, i: Int, default: Double = 0.0): Double =
      when (tag(buffer, i)) {
        NULL -> default
        INT -> buffer[i + 1].toDouble()
        FLOAT -> Float.fromBits(buffer[i + 1]).toDouble()
        DOUBLE ->
            Double.fromBits(
                (buffer[i + 1].toLong() shl 32) or (buffer[i + 2].toLong() and 0xffffffffL)
            )
        else -> throw unexpected(buffer, i, "a number")
      }

  fun readFloat(buffer: IntArray, i: Int, default: Float = 0f): Float =
      when (tag(buffer, i)) {
        NULL -> default
        FLOAT -> Float.fromBits(buffer[i + 1])
        else -> readDouble(buffer, i).toFloat()
      }

  fun readInt(buffer: IntArray, i: Int, default: Int): Int =
      when (tag(buffer, i)) {
        NULL -> default
        INT -> buffer[i + 1]
        else -> readDouble(buffer, i).toInt()
      }

  /** For `Int?` setters, which reflection passes a boxed value or null. */
  fun readBoxedInt(buffer: IntArray, i: Int): Int? =
      if (isNull(buffer, i)) null else readInt(buffer, i, 0)

  /** An Int with [values] is the index of its string. */
  fun readString(buffer: IntArray, i: Int, values: Array<String>? = null): String? =
      when (tag(buffer, i)) {
        NULL -> null
        INT -> values?.get(buffer[i + 1]) ?: throw unexpected(buffer, i, "a string")
        STRING -> String(buffer, i + 2, buffer[i + 1])
        PERCENT -> "${Float.fromBits(buffer[i + 1])}%"
        else -> throw unexpected(buffer, i, "a string")
      }

  /** An enum prop: an Int is the index of its string in [values]. */
  fun readEnum(buffer: IntArray, i: Int, values: Array<String>): String? =
      readString(buffer, i, values)

  /** A copy of the array of plain values at [i], which the setter may keep. */
  fun readArray(buffer: IntArray, i: Int): ReadableArray? =
      when (tag(buffer, i)) {
        NULL -> null
        ARRAY -> BinaryReadableArray(copyToken(buffer, i), 0)
        else -> throw unexpected(buffer, i, "an array")
      }

  /** A copy of the map at [i], which the setter may keep. */
  fun readMap(buffer: IntArray, i: Int): ReadableMap? =
      when (tag(buffer, i)) {
        NULL -> null
        MAP -> BinaryReadableMap(copyToken(buffer, i), 0)
        else -> throw unexpected(buffer, i, "a map")
      }

  fun readDynamic(buffer: IntArray, i: Int): Dynamic = DynamicFromObject(readValueCopy(buffer, i))

  /** The array of structs at [i], each read by [readStruct]; other arrays are read as they are. */
  inline fun readStructArray(
      buffer: IntArray,
      i: Int,
      readStruct: (buffer: IntArray, struct: Int) -> ReadableMap,
  ): ReadableArray? {
    if (tag(buffer, i) != ARRAY || buffer[i + 1] == 0 || tag(buffer, i + 3) != STRUCT) {
      return readArray(buffer, i)
    }
    val array = JavaOnlyArray()
    forEachField(buffer, i) { _, element -> array.pushMap(readStruct(buffer, element)) }
    return array
  }

  /**
   * Calls [action] with the id and index of each field of the struct at [struct], or with the index
   * of each element of an array.
   */
  inline fun forEachField(buffer: IntArray, struct: Int, action: (id: Int, i: Int) -> Unit) {
    val end = next(buffer, struct)
    var i = struct + 3
    while (i < end) {
      action(propId(buffer, i), i)
      i = next(buffer, i)
    }
  }

  /** Puts the plain value at [i] into [map] as the map path holds it: numbers are doubles. */
  fun putValue(map: WritableMap, key: String, buffer: IntArray, i: Int) {
    when (tag(buffer, i)) {
      NULL -> map.putNull(key)
      BOOL -> map.putBoolean(key, buffer[i + 1] != 0)
      INT,
      FLOAT,
      DOUBLE -> map.putDouble(key, readDouble(buffer, i))
      ARRAY -> map.putArray(key, readArray(buffer, i))
      MAP -> map.putMap(key, readMap(buffer, i))
      else -> map.putString(key, readString(buffer, i))
    }
  }

  /** A border radius: a number or a percentage, and -1 when it is unset. */
  fun readLengthPercentage(buffer: IntArray, i: Int): LengthPercentage? {
    val tag = tag(buffer, i)
    val length =
        when (tag) {
          INT,
          FLOAT,
          DOUBLE -> readFloat(buffer, i)
          PERCENT -> Float.fromBits(buffer[i + 1])
          else -> return null
        }
    if (length < 0) {
      return null
    }
    return LengthPercentage(
        length,
        if (tag == PERCENT) LengthPercentageType.PERCENT else LengthPercentageType.POINT,
    )
  }

  /** The plain value of the token at [i] as the map path would hold it: numbers are doubles. */
  fun readValue(buffer: IntArray, i: Int): Any? =
      when (readType(buffer, i)) {
        ReadableType.Null -> null
        ReadableType.Boolean -> buffer[i + 1] != 0
        ReadableType.Number -> readDouble(buffer, i)
        ReadableType.Array -> BinaryReadableArray(buffer, i)
        ReadableType.Map -> BinaryReadableMap(buffer, i)
        ReadableType.String -> readString(buffer, i)
      }

  /** [readValue], with arrays and maps copied so the setter may keep them. */
  fun readValueCopy(buffer: IntArray, i: Int): Any? =
      when (tag(buffer, i)) {
        ARRAY -> readArray(buffer, i)
        MAP -> readMap(buffer, i)
        else -> readValue(buffer, i)
      }

  /** A struct has no type without its read function. */
  fun readType(buffer: IntArray, i: Int): ReadableType =
      when (tag(buffer, i)) {
        NULL -> ReadableType.Null
        BOOL -> ReadableType.Boolean
        INT,
        FLOAT,
        DOUBLE -> ReadableType.Number
        ARRAY -> ReadableType.Array
        MAP -> ReadableType.Map
        STRUCT,
        RAW -> throw unexpected(buffer, i, "a plain value")
        else -> ReadableType.String
      }

  /**
   * The records in
   * [start, end) as the map Props 2.0 sends, for view managers that do not apply binary props. [viewManagerName]
   * selects the core component of the ids from 512. Other components use [manager]'s generated
   * names and readers, or the cached C++ schema from [loadSchema].
   */
  fun decode(
      buffer: IntArray,
      start: Int,
      end: Int,
      viewManagerName: String,
      manager: ViewManager<*, *>? = null,
      schemaCache: BinaryPropSchemaCache = BinaryPropSchemaCache(),
      loadSchema: (String) -> String? = { null },
  ): WritableMap {
    val props = HashMap<String, Any?>()
    val reader = BinaryPropReader(buffer, start, end)
    while (true) {
      try {
        if (!reader.next()) break
        val next = next(buffer, reader.index)
        require(next > reader.index && next <= end && next <= buffer.size)
      } catch (error: Exception) {
        schemaCache.reportUnreadableProp(
            viewManagerName,
            buffer.getOrNull(reader.index)?.ushr(8) ?: -1,
            error,
        )
        break
      }
      val id = reader.id
      val i = reader.index
      try {
        if (tag(buffer, i) == RAW) {
          if (id != BinaryPropIds.COMPONENT_SECTION) {
            throw IllegalArgumentException("Raw record has no map representation")
          }
        } else if (id < 512) {
          val name = BinaryPropIds.View.NAMES.getOrNull(id - 1)
          requireNotNull(name) { "Prop $id has no name" }
          props[name] = decodeViewRecord(buffer, i)
        } else {
          val names =
              when (viewManagerName) {
                "RCTText" -> BinaryPropIds.Paragraph.NAMES
                "RCTImageView" -> BinaryPropIds.Image.NAMES
                "RCTScrollView",
                "AndroidHorizontalScrollView" -> BinaryPropIds.ScrollView.NAMES
                else -> null
              }
          val name = names?.getOrNull(id - 512) ?: manager?.getBinaryPropName(id)
          if (name != null) {
            props[name] =
                when (viewManagerName) {
                  "RCTText" -> toPlainValue(readParagraphProp(buffer, i))
                  "RCTImageView" -> toPlainValue(readImageProp(buffer, i))
                  "RCTScrollView",
                  "AndroidHorizontalScrollView" -> toPlainValue(readScrollViewProp(buffer, i))
                  else -> toPlainValue(manager?.readBinaryProp(reader))
                }
          } else {
            val schema =
                schemaCache
                    .fallbackSchema(viewManagerName, manager, id, loadSchema)
                    .optJSONObject(id.toString())
            requireNotNull(schema) { "Prop $id has no name" }
            props[schema.getString("name")] = readSchemaValue(buffer, i, schema)
          }
        }
      } catch (error: Exception) {
        schemaCache.reportUnreadableProp(viewManagerName, id, error)
      }
    }
    return Arguments.makeNativeMap(props)
  }

  private fun readSchemaValue(buffer: IntArray, i: Int, schema: JSONObject): Any? =
      when (tag(buffer, i)) {
        INT -> {
          val values = schema.getJSONArray("values")
          if (values.length() == 0) readDouble(buffer, i) else values.getString(buffer[i + 1])
        }
        STRUCT -> {
          val fields = schema.getJSONArray("fields")
          val map = HashMap<String, Any?>()
          forEachField(buffer, i) { id, field ->
            val metadata = fields.getJSONObject(id)
            map[metadata.getString("name")] = readSchemaValue(buffer, field, metadata)
          }
          map
        }
        ARRAY -> {
          val list = ArrayList<Any?>()
          forEachField(buffer, i) { _, element ->
            list.add(readSchemaValue(buffer, element, schema))
          }
          list
        }
        else -> toPlainValue(readValueCopy(buffer, i))
      }

  private fun decodeViewRecord(buffer: IntArray, i: Int): Any? =
      if (propId(buffer, i) == BinaryPropIds.View.TRANSFORM && tag(buffer, i) == ARRAY) {
        decodeTransform(buffer, i)
      } else {
        toPlainValue(readViewProp(buffer, i))
      }

  /** The single-key operation maps the map path sends for the transform record at [i]. */
  private fun decodeTransform(buffer: IntArray, i: Int): ArrayList<Any?> {
    val operations = ArrayList<Any?>()
    var operation = i + 3
    val end = next(buffer, i)
    while (operation < end) {
      val value = next(buffer, operation)
      val name = BinaryPropIds.TransformOperation.NAMES[buffer[operation + 1]]
      operations.add(hashMapOf(name to toPlainValue(readValue(buffer, value))))
      operation = next(buffer, value)
    }
    return operations
  }

  private fun copyToken(buffer: IntArray, i: Int): IntArray = buffer.copyOfRange(i, next(buffer, i))

  private fun unexpected(buffer: IntArray, i: Int, expected: String) =
      UnexpectedNativeTypeException("Expected $expected, got binary prop tag ${tag(buffer, i)}")
}

/** A [ReadableArray] over the binary array token at [start] of [buffer]. */
internal class BinaryReadableArray(
    internal val buffer: IntArray,
    internal val start: Int,
) : ReadableArray {
  private val elements: IntArray by lazy {
    val elements = IntArray(buffer[start + 1])
    var i = start + 3
    for (index in elements.indices) {
      elements[index] = i
      i = BinaryProps.next(buffer, i)
    }
    elements
  }

  private fun at(index: Int): Int = elements[index]

  override fun size(): Int = buffer[start + 1]

  override fun isNull(index: Int): Boolean = BinaryProps.isNull(buffer, at(index))

  override fun getBoolean(index: Int): Boolean = BinaryProps.readBoolean(buffer, at(index))

  override fun getDouble(index: Int): Double = BinaryProps.readDouble(buffer, at(index))

  override fun getInt(index: Int): Int = BinaryProps.readInt(buffer, at(index), 0)

  override fun getLong(index: Int): Long = getDouble(index).toLong()

  override fun getString(index: Int): String? = BinaryProps.readString(buffer, at(index))

  override fun getArray(index: Int): ReadableArray? =
      if (isNull(index)) null else BinaryReadableArray(buffer, at(index))

  override fun getMap(index: Int): ReadableMap? =
      if (isNull(index)) null else BinaryReadableMap(buffer, at(index))

  override fun getDynamic(index: Int): Dynamic =
      DynamicFromObject(BinaryProps.readValue(buffer, at(index)))

  override fun getType(index: Int): ReadableType = BinaryProps.readType(buffer, at(index))

  override fun toArrayList(): ArrayList<Any?> {
    val list = ArrayList<Any?>(size())
    for (index in 0 until size()) {
      list.add(toPlainValue(BinaryProps.readValue(buffer, at(index))))
    }
    return list
  }

  override fun equals(other: Any?): Boolean =
      when {
        this === other -> true
        other is BinaryReadableArray ->
            BinaryProps.equalTokens(buffer, start, other.buffer, other.start)
        other is ReadableArray -> toArrayList() == other.toArrayList()
        else -> false
      }

  override fun hashCode(): Int = toArrayList().hashCode()

  override fun toString(): String = toArrayList().toString()
}

/** A [ReadableMap] over the binary map token at [start] of [buffer]. Keys are found by a scan. */
internal class BinaryReadableMap(
    private val buffer: IntArray,
    private val start: Int,
) : ReadableMap {
  /** The index of the value of the entry [name], or -1. */
  private fun valueIndex(name: String): Int {
    var i = start + 3
    for (entry in 0 until buffer[start + 1]) {
      val value = BinaryProps.next(buffer, i)
      if (BinaryProps.readString(buffer, i) == name) {
        return value
      }
      i = BinaryProps.next(buffer, value)
    }
    return -1
  }

  private fun at(name: String): Int {
    val i = valueIndex(name)
    if (i < 0) {
      throw NoSuchKeyException(name)
    }
    return i
  }

  override fun hasKey(name: String): Boolean = valueIndex(name) >= 0

  override fun isNull(name: String): Boolean {
    val i = valueIndex(name)
    return i < 0 || BinaryProps.isNull(buffer, i)
  }

  override fun getBoolean(name: String): Boolean = BinaryProps.readBoolean(buffer, at(name))

  override fun getDouble(name: String): Double = BinaryProps.readDouble(buffer, at(name))

  override fun getInt(name: String): Int = BinaryProps.readInt(buffer, at(name), 0)

  override fun getLong(name: String): Long = getDouble(name).toLong()

  override fun getString(name: String): String? {
    val i = valueIndex(name)
    return if (i < 0) null else BinaryProps.readString(buffer, i)
  }

  override fun getArray(name: String): ReadableArray? {
    val i = valueIndex(name)
    return if (i < 0 || BinaryProps.isNull(buffer, i)) null else BinaryReadableArray(buffer, i)
  }

  override fun getMap(name: String): ReadableMap? {
    val i = valueIndex(name)
    return if (i < 0 || BinaryProps.isNull(buffer, i)) null else BinaryReadableMap(buffer, i)
  }

  override fun getDynamic(name: String): Dynamic =
      DynamicFromObject(BinaryProps.readValue(buffer, at(name)))

  override fun getType(name: String): ReadableType = BinaryProps.readType(buffer, at(name))

  override val entryIterator: Iterator<Map.Entry<String, Any?>>
    get() = iterator {
      var i = start + 3
      for (entry in 0 until buffer[start + 1]) {
        val value = BinaryProps.next(buffer, i)
        yield(
            AbstractMap.SimpleImmutableEntry(
                checkNotNull(BinaryProps.readString(buffer, i)),
                BinaryProps.readValue(buffer, value),
            )
        )
        i = BinaryProps.next(buffer, value)
      }
    }

  override fun keySetIterator(): ReadableMapKeySetIterator {
    val entries = entryIterator
    return object : ReadableMapKeySetIterator {
      override fun hasNextKey(): Boolean = entries.hasNext()

      override fun nextKey(): String = entries.next().key
    }
  }

  override fun toHashMap(): HashMap<String, Any?> {
    val map = HashMap<String, Any?>()
    for ((key, value) in entryIterator) {
      map[key] = toPlainValue(value)
    }
    return map
  }

  override fun equals(other: Any?): Boolean =
      other is ReadableMap && toHashMap() == other.toHashMap()

  override fun hashCode(): Int = toHashMap().hashCode()

  override fun toString(): String = toHashMap().toString()
}

private fun toPlainValue(value: Any?): Any? =
    when (value) {
      is ReadableArray -> value.toArrayList()
      is ReadableMap -> value.toHashMap()
      else -> value
    }

internal class BinaryPropSchemaCache {
  internal fun reportUnreadableProp(component: String, id: Int, error: Exception) {
    synchronized(reportedProps) {
      if (reportedProps.getOrPut(component) { HashSet() }.add(id)) {
        ReactSoftExceptionLogger.logSoftException(
            "BinaryProps",
            ReactNoCrashSoftException("Skipping $component prop $id", error),
        )
      }
    }
  }

  private val reportedSchemas = HashSet<String>()
  private val schemas = HashMap<String, JSONObject>()
  private val reportedProps = HashMap<String, MutableSet<Int>>()

  internal fun fallbackSchema(
      name: String,
      manager: ViewManager<*, *>?,
      id: Int,
      load: (String) -> String?,
  ): JSONObject =
      synchronized(schemas) {
        schemas[name]?.let {
          return it
        }
        if (ReactBuildConfig.DEBUG && reportedSchemas.add(name)) {
          FLog.w(
              "BinaryProps",
              "$name uses the C++ binary props name table: ${manager?.getBinaryPropFallbackReason(id) ?: "manager is unavailable"}. " +
                  "Regenerate codegen and return ${name}ManagerDelegate from getDelegate().",
          )
        }
        val schema = JSONObject(requireNotNull(load(name)) { "Schema for $name is unavailable" })
        schemas[name] = schema
        schema
      }

  public fun clear() {
    synchronized(schemas) {
      schemas.clear()
      reportedSchemas.clear()
    }
    synchronized(reportedProps) { reportedProps.clear() }
  }
}
