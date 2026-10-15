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
 * Struct records built from binary-props-tables.json, which also pins the C++ field tables, and the
 * values the map path carries for them. A field is its name, or an object with its name and its
 * enum values or its own fields.
 */
internal object BinaryPropsStructSamples {
  val tables: JSONObject by lazy {
    JSONObject(javaClass.getResource("binary-props-tables.json")!!.readText())
  }

  /** Struct props and struct fields whose value is an array of the struct. */
  private val ARRAYS =
      setOf(
          "boxShadow",
          "filter",
          "backgroundImage",
          "backgroundSize",
          "backgroundPosition",
          "backgroundRepeat",
          "accessibilityActions",
          "colorStops",
          "source",
      )

  /** The struct props of [component] in the fixture, by name. */
  fun structs(component: String): Map<String, JSONArray> {
    val structs = tables.getJSONObject("structs").optJSONObject(component) ?: return emptyMap()
    return structs.keys().asSequence().associateWith { structs.getJSONArray(it) }
  }

  /**
   * A token of the struct prop [name] with every field set, a token with none, and the values the
   * map path carries for them.
   */
  fun samples(name: String, fields: JSONArray): List<Pair<IntArray, Any?>> =
      listOf(value(name, fields), value(name, JSONArray()))

  private fun value(name: String, fields: JSONArray): Pair<IntArray, Any?> {
    val (token, map) = struct(fields)
    if (name !in ARRAYS) {
      return token to map
    }
    return intArrayOf(BinaryProps.ARRAY, 1, token.size) + token to listOf(map)
  }

  /** Plain fields are numbers, enum fields their first value. */
  private fun struct(fields: JSONArray): Pair<IntArray, Map<String, Any?>> {
    val ints = mutableListOf<Int>()
    val map = HashMap<String, Any?>()
    for (id in 0 until fields.length()) {
      val field = fields.get(id)
      val name = if (field is JSONObject) field.getString("name") else field as String
      val nested = (field as? JSONObject)?.optJSONArray("fields")
      val values = (field as? JSONObject)?.optJSONArray("values")
      val (token, value) =
          when {
            nested != null -> value(name, nested)
            values != null -> intArrayOf(BinaryProps.INT, 0) to values.getString(0)
            else -> intArrayOf(BinaryProps.FLOAT, (id + 1f).toRawBits()) to (id + 1.0)
          }
      ints += (id shl 8 or token[0])
      ints += token.drop(1)
      map[name] = value
    }
    return intArrayOf(BinaryProps.STRUCT, fields.length(), ints.size) + ints to map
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
