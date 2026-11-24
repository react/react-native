/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import java.math.BigDecimal
import java.math.MathContext
import java.math.RoundingMode
import kotlin.math.abs

internal object BinaryPercent {
  fun format(value: Float, preservePrecision: Boolean = false): String {
    if (preservePrecision) return exact(value) + "%"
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

  private fun exact(value: Float): String {
    if (value.isNaN()) return if (value.toRawBits() < 0) "-nan" else "nan"
    if (value == Float.POSITIVE_INFINITY) return "inf"
    if (value == Float.NEGATIVE_INFINITY) return "-inf"
    if (value == 0f) return if (value.toRawBits() < 0) "-0" else "0"
    val exact = BigDecimal(value.toDouble())
    var decimal = exact
    for (precision in 1..9) {
      val candidate = exact.round(MathContext(precision, RoundingMode.HALF_EVEN))
      if (candidate.toString().toFloat().toRawBits() == value.toRawBits()) {
        decimal = candidate.stripTrailingZeros()
        break
      }
    }
    val fixed = exact.setScale(maxOf(0, decimal.scale()), RoundingMode.HALF_EVEN).toPlainString()
    val digits = decimal.unscaledValue().abs().toString()
    val exponent = decimal.precision() - decimal.scale() - 1
    val scientific = buildString {
      if (value < 0) append('-')
      append(digits[0])
      if (digits.length > 1) {
        append('.')
        append(digits, 1, digits.length)
      }
      append('e')
      append(if (exponent < 0) '-' else '+')
      append(kotlin.math.abs(exponent).toString().padStart(2, '0'))
    }
    return if (fixed.length <= scientific.length) fixed else scientific
  }
}
