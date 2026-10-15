/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import java.math.BigDecimal
import kotlin.math.abs

internal object BinaryPercent {
  fun format(value: Float): String {
    if (value.isNaN()) return "NaN%"
    if (value == Float.POSITIVE_INFINITY) return "Infinity%"
    if (value == Float.NEGATIVE_INFINITY) return "-Infinity%"
    val magnitude = abs(value.toDouble())
    if (magnitude > 9e14) return BigDecimal(value.toDouble()).toPlainString() + "%"
    val units = Math.rint(magnitude * 10000).toLong()
    return buildString(24) {
      if (value.toRawBits() < 0) append('-')
      append(units / 10000)
      var fraction = units % 10000
      if (fraction != 0L) {
        var width = 4
        while (fraction % 10 == 0L) {
          fraction /= 10
          width--
        }
        append('.')
        append(fraction.toString().padStart(width, '0'))
      }
      append('%')
    }
  }
}
