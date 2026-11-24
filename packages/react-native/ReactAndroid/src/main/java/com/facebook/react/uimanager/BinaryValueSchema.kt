/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import org.json.JSONObject

internal object BinaryValueSchema {
  fun compile(schema: JSONObject): BinaryValueDescriptor {
    require(schema.getInt("version") == 1) { "Unknown binary layout version" }
    return when (BinaryValueDescriptor.Kind.entries[schema.getInt("kind")]) {
      BinaryValueDescriptor.Kind.NULL -> BinaryValueDescriptor.NULL
      BinaryValueDescriptor.Kind.BOOL -> BinaryValueDescriptor.BOOL
      BinaryValueDescriptor.Kind.INT32 -> BinaryValueDescriptor.INT32
      BinaryValueDescriptor.Kind.FLOAT32 -> BinaryValueDescriptor.FLOAT32
      BinaryValueDescriptor.Kind.FLOAT64 -> BinaryValueDescriptor.FLOAT64
      BinaryValueDescriptor.Kind.PERCENT ->
          if (schema.optBoolean("preservePercentPrecision")) BinaryValueDescriptor.PERCENT_EXACT
          else BinaryValueDescriptor.PERCENT
      BinaryValueDescriptor.Kind.STRING -> BinaryValueDescriptor.STRING
      BinaryValueDescriptor.Kind.MIXED -> BinaryValueDescriptor.MIXED
      BinaryValueDescriptor.Kind.STRUCT -> {
        val fields = schema.getJSONArray("fields")
        BinaryStructDescriptor(
                *(0 until fields.length())
                    .map {
                      val field = fields.getJSONObject(it)
                      BinaryStructDescriptor.Field(
                          field.getInt("id"),
                          field.getString("name"),
                          compile(field.getJSONObject("value")),
                          field.getBoolean("optional"),
                      )
                    }
                    .toTypedArray()
            )
            .value
      }
      BinaryValueDescriptor.Kind.ARRAY ->
          BinaryValueDescriptor.array(compile(schema.getJSONObject("element")))
      BinaryValueDescriptor.Kind.UNION -> {
        val arms = schema.getJSONArray("arms")
        BinaryValueDescriptor.union(
            *(0 until arms.length()).map { compile(arms.getJSONObject(it)) }.toTypedArray()
        )
      }
      BinaryValueDescriptor.Kind.ENUM -> {
        val values = schema.getJSONArray("values")
        require(values.length() > 0) { "Empty binary enum schema" }
        if (values.get(0) is Number)
            BinaryValueDescriptor.numericEnumeration(
                *(0 until values.length()).map { values.getDouble(it) }.toDoubleArray()
            )
        else
            BinaryValueDescriptor.enumeration(
                *(0 until values.length()).map { values.getString(it) }.toTypedArray()
            )
      }
    }
  }
}
