/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

internal object BinaryPropsLibraryWire {
  fun opacity(value: Float): IntArray =
      intArrayOf(BinaryPropIds.View.OPACITY shl 8 or 3, value.toBits())

  fun point(value: Int): IntArray = intArrayOf(512 shl 8 or 11, 2, 1, value)

  fun items(value: Int): IntArray = intArrayOf(513 shl 8 or 12, 1, 3, 2, 1, value)

  fun raw(values: Map<String, Any?>): IntArray {
    val body = prop(1, token(values))
    return (listOf(10, body.size) + body).toIntArray()
  }

  private fun prop(id: Int, token: List<Int>): List<Int> =
      listOf(id shl 8 or token[0]) + token.drop(1)

  private fun token(value: Any?): List<Int> =
      when (value) {
        null -> listOf(0)
        is Boolean -> listOf(1, if (value) 1 else 0)
        is Int -> listOf(2, value)
        is Float -> listOf(3, value.toBits())
        is Number ->
            value.toDouble().toRawBits().let { listOf(4, (it ushr 32).toInt(), it.toInt()) }
        is String -> value.codePoints().toArray().toList().let { listOf(6, it.size) + it }
        is List<*> -> value.flatMap { token(it) }.let { listOf(7, value.size, it.size) + it }
        is Map<*, *> ->
            value.entries
                .flatMap { token(it.key as String) + token(it.value) }
                .let { listOf(8, value.size, it.size) + it }
        else -> error("Unsupported fixture value $value")
      }
}
