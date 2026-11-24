/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import org.json.JSONArray
import org.json.JSONObject

/**
 * Struct records built from the layouts in binary-props-tables.json, which also pins the C++
 * layouts, and the values the map path carries for them. A layout is its kind, or an object with
 * its kind and its enum values, element, arms or fields.
 */
internal object BinaryPropsStructSamples {
  val tables: JSONObject by lazy {
    JSONObject(javaClass.getResource("binary-props-tables.json")!!.readText())
  }

  /** The layouts of the struct props of [component] in the fixture, by name. */
  fun structs(component: String): Map<String, JSONObject> {
    val structs = tables.getJSONObject("structs").optJSONObject(component) ?: return emptyMap()
    return structs.keys().asSequence().associateWith { structs.getJSONObject(it) }
  }

  /**
   * A token of a prop with [layout] with every field set, a token with only its required fields,
   * and the values the map path carries for them.
   */
  fun samples(layout: JSONObject): List<Pair<IntArray, Any?>> =
      listOf(Sample(allFields = true).root(layout), Sample(allFields = false).root(layout))

  /** Numbers count up so that swapped fields differ; an enum is its first value. */
  private class Sample(private val allFields: Boolean) {
    private var number = 0

    fun root(layout: JSONObject): Pair<IntArray, Any?> {
      val element = layout.optJSONObject("array") ?: return token(layout)
      if (element.has("struct")) {
        val (ints, value) = body(layout)
        return intArrayOf(BinaryProps.COMPACT_STRUCT_ARRAY) + ints to value
      }
      val (ints, value) = token(element)
      return intArrayOf(BinaryProps.ARRAY, 1, ints.size) + ints to listOf(value)
    }

    /** A token inside a tagged array: a union is its struct arm, or else its first arm. */
    private fun token(layout: JSONObject): Pair<IntArray, Any?> {
      val arms = layout.optJSONArray("union")
      if (arms != null) {
        val struct = (0 until arms.length()).firstOrNull { arms.getJSONObject(it).has("struct") }
        return token(arms.getJSONObject(struct ?: 0))
      }
      val enum = layout.optJSONArray("enum")
      if (enum != null) return intArrayOf(BinaryProps.INT, 0) to enumValue(enum)
      val (ints, value) = body(layout)
      return intArrayOf(BinaryProps.COMPACT_STRUCT) + ints to value
    }

    private fun body(layout: Any): Pair<IntArray, Any?> {
      if (layout is String) {
        number++
        return when (layout) {
          "null" -> intArrayOf() to null
          "bool" -> intArrayOf(1) to true
          "int32" -> intArrayOf(number) to number.toDouble()
          "float32" -> intArrayOf(number.toFloat().toRawBits()) to number.toDouble()
          "float64" ->
              number.toDouble().toRawBits().let {
                intArrayOf((it ushr 32).toInt(), it.toInt()) to number.toDouble()
              }
          "percent" -> intArrayOf(number.toFloat().toRawBits()) to "$number%"
          "string" -> intArrayOf(1, 'a'.code + number) to (Char('a'.code + number)).toString()
          "mixed" ->
              intArrayOf(BinaryProps.FLOAT, number.toFloat().toRawBits()) to number.toDouble()
          else -> error("No sample for $layout")
        }
      }
      layout as JSONObject
      layout.optJSONArray("enum")?.let {
        return intArrayOf(0) to enumValue(it)
      }
      layout.optJSONObject("array")?.let {
        val (ints, value) = body(it)
        return intArrayOf(1, ints.size) + ints to listOf(value)
      }
      layout.optJSONArray("union")?.let { arms ->
        val arm = (0 until arms.length()).first { arms.get(it) != "null" }
        val (ints, value) = body(arms.get(arm))
        return intArrayOf(arm) + ints to value
      }
      return struct(layout.getJSONArray("struct"))
    }

    private fun struct(fields: JSONArray): Pair<IntArray, Map<String, Any?>> {
      val masks = IntArray((fields.length() + 31) / 32)
      var bodies = intArrayOf()
      val map = HashMap<String, Any?>()
      for (index in 0 until fields.length()) {
        val field = fields.getJSONObject(index)
        if (!allFields && field.optBoolean("optional")) continue
        masks[index / 32] = masks[index / 32] or (1 shl (index % 32))
        val (ints, value) = body(field.get("value"))
        bodies += ints
        map[field.getString("name")] = value
      }
      return intArrayOf(masks.size + bodies.size) + masks + bodies to map
    }

    private fun enumValue(values: JSONArray): Any =
        values.get(0).let { if (it is Number) it.toDouble() else it }
  }

  /** [value] with its maps and arrays as plain collections. */
  fun plain(value: Any?): Any? =
      when (value) {
        is ReadableMap -> value.toHashMap().mapValues { plain(it.value) }
        is ReadableArray -> value.toArrayList().map(::plain)
        is Map<*, *> -> value.mapValues { plain(it.value) }
        is List<*> -> value.map(::plain)
        else -> value
      }
}
