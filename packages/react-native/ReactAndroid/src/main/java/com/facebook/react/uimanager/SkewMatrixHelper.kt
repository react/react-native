/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import android.graphics.Matrix
import com.facebook.react.bridge.NativeArray
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableType
import com.facebook.react.uimanager.BinaryPropIds.TransformOperation as Operation

/**
 * Builds a 2D-affine [Matrix] from a `transform` array for the subset of operations Android `View`
 * cannot represent through its individual property setters (specifically `skewX` / `skewY`). Used
 * by [BaseViewManager.setTransformProperty] to apply such transforms via `View.setAnimationMatrix`
 * on Android Q+.
 */
internal object SkewMatrixHelper {
  /**
   * Returns true if [transforms] contains only operations representable by a Skia [Matrix] in 2D:
   * `rotate` / `rotateZ`, `scale`, `scaleX` / `scaleY`, `translate` / `translateX` / `translateY`
   * with zero Z, `skewX`, `skewY`. Returns false for `matrix`, `perspective`, `rotateX`, `rotateY`,
   * a `translate` with a non-zero Z component, and the raw 16-element matrix shorthand used by
   * Fabric LayoutAnimations.
   */
  @JvmStatic
  fun isAffine2DTransformWithSkew(transforms: ReadableArray): Boolean {
    if (BinaryProps.isTransformRecord(transforms))
        return isAffineRecordWithSkew(transforms as BinaryReadableArray)
    // Read Fabric's arrays in C++ rather than crossing JNI for every element and key.
    if (transforms is NativeArray) {
      return TransformHelper.isAffine2DTransformWithSkew(transforms)
    }
    if (isRawMatrixShorthand(transforms)) {
      return false
    }

    var hasSkewTransform = false
    for (i in 0 until transforms.size()) {
      if (transforms.getType(i) != ReadableType.Map) continue
      val map = transforms.getMap(i) ?: continue
      val iterator = map.keySetIterator()
      if (!iterator.hasNextKey()) continue
      val type = iterator.nextKey()
      when (type) {
        "matrix",
        "perspective",
        "rotateX",
        "rotateY" -> return false
        "translate" -> {
          val value = map.getArray(type)
          if (
              value != null &&
                  value.size() > 2 &&
                  value.getType(2) == ReadableType.Number &&
                  value.getDouble(2) != 0.0
          ) {
            return false
          }
        }
        "skewX",
        "skewY" -> hasSkewTransform = true
      }
    }
    return hasSkewTransform
  }

  /**
   * Builds a [Matrix] in pixel coordinates by walking [transforms] left-to-right and applying each
   * operation via `Matrix.preX` around the resolved pivot. Pivot is the view center; if
   * [transformOrigin] is set, it overrides per-axis (Number values are DIP, "P%" strings are P/100
   * of the view dimension; Z is ignored).
   *
   * Composition is pre-multiplication: when the resulting matrix is applied to a point, the
   * rightmost (last) array entry is applied first. Matches CSS / iOS conventions and the
   * left-to-right-iteration / right-multiply contract of [MatrixMathHelper.multiplyInto] used by
   * [TransformHelper.processTransform].
   */
  @JvmStatic
  fun buildAffine2DMatrix(
      transforms: ReadableArray,
      viewWidthDip: Float,
      viewHeightDip: Float,
      transformOrigin: ReadableArray?,
  ): Matrix {
    val pivotXPx: Float
    val pivotYPx: Float
    if (transformOrigin == null) {
      pivotXPx = PixelUtil.toPixelFromDIP(viewWidthDip / 2f)
      pivotYPx = PixelUtil.toPixelFromDIP(viewHeightDip / 2f)
    } else {
      pivotXPx =
          PixelUtil.toPixelFromDIP(
              resolveOriginAxis(transformOrigin, 0, viewWidthDip, viewWidthDip / 2f),
          )
      pivotYPx =
          PixelUtil.toPixelFromDIP(
              resolveOriginAxis(transformOrigin, 1, viewHeightDip, viewHeightDip / 2f),
          )
    }

    val matrix = Matrix()
    if (BinaryProps.isTransformRecord(transforms)) {
      buildRecordMatrix(
          transforms as BinaryReadableArray,
          matrix,
          pivotXPx,
          pivotYPx,
          viewWidthDip,
          viewHeightDip,
      )
      return matrix
    }
    for (i in 0 until transforms.size()) {
      if (transforms.getType(i) != ReadableType.Map) continue
      val map = transforms.getMap(i) ?: continue
      val iterator = map.keySetIterator()
      if (!iterator.hasNextKey()) continue
      val type = iterator.nextKey()
      when (type) {
        "rotate",
        "rotateZ" ->
            matrix.preRotate(
                Math.toDegrees(TransformHelper.convertToRadians(map, type)).toFloat(),
                pivotXPx,
                pivotYPx,
            )
        "scale" -> {
          val s = map.getDouble(type).toFloat()
          matrix.preScale(s, s, pivotXPx, pivotYPx)
        }
        "scaleX" -> matrix.preScale(map.getDouble(type).toFloat(), 1f, pivotXPx, pivotYPx)
        "scaleY" -> matrix.preScale(1f, map.getDouble(type).toFloat(), pivotXPx, pivotYPx)
        "skewX" ->
            matrix.preSkew(
                Math.tan(TransformHelper.convertToRadians(map, type)).toFloat(),
                0f,
                pivotXPx,
                pivotYPx,
            )
        "skewY" ->
            matrix.preSkew(
                0f,
                Math.tan(TransformHelper.convertToRadians(map, type)).toFloat(),
                pivotXPx,
                pivotYPx,
            )
        "translate" -> {
          val value = map.getArray(type)
          if (value != null && value.size() >= 1) {
            val tx = parseTranslateValue(value, 0, viewWidthDip)
            val ty = if (value.size() > 1) parseTranslateValue(value, 1, viewHeightDip) else 0.0
            matrix.preTranslate(
                PixelUtil.toPixelFromDIP(tx.toFloat()),
                PixelUtil.toPixelFromDIP(ty.toFloat()),
            )
          }
        }
        "translateX" ->
            matrix.preTranslate(
                PixelUtil.toPixelFromDIP(parseScalarTranslate(map, type, viewWidthDip).toFloat()),
                0f,
            )
        "translateY" ->
            matrix.preTranslate(
                0f,
                PixelUtil.toPixelFromDIP(parseScalarTranslate(map, type, viewHeightDip).toFloat()),
            )
      }
    }
    return matrix
  }

  private fun isAffineRecordWithSkew(record: BinaryReadableArray): Boolean {
    val buffer = record.buffer
    val end = BinaryProps.next(buffer, record.start)
    var position = record.start + 3
    var skew = false
    while (position < end) {
      if (BinaryProps.tag(buffer, position) != BinaryProps.INT) return false
      val value = BinaryProps.next(buffer, position)
      if (value >= end) return false
      val operation = buffer[position + 1]
      when (operation) {
        Operation.SKEW_X,
        Operation.SKEW_Y -> skew = true
        Operation.ROTATE_Z,
        Operation.SCALE,
        Operation.SCALE_X,
        Operation.SCALE_Y,
        Operation.TRANSLATE_X,
        Operation.TRANSLATE_Y -> Unit
        Operation.TRANSLATE_Z -> if (BinaryProps.readDouble(buffer, value) != 0.0) return false
        else -> return false
      }
      val tag = BinaryProps.tag(buffer, value)
      if (
          tag != BinaryProps.INT &&
              tag != BinaryProps.FLOAT &&
              tag != BinaryProps.DOUBLE &&
              !(tag == BinaryProps.PERCENT &&
                  (operation == Operation.TRANSLATE_X || operation == Operation.TRANSLATE_Y))
      )
          return false
      position = BinaryProps.next(buffer, value)
    }
    return skew
  }

  private fun buildRecordMatrix(
      record: BinaryReadableArray,
      matrix: Matrix,
      pivotX: Float,
      pivotY: Float,
      width: Float,
      height: Float,
  ) {
    val buffer = record.buffer
    val end = BinaryProps.next(buffer, record.start)
    var position = record.start + 3
    while (position < end) {
      val value = BinaryProps.next(buffer, position)
      val operation = buffer[position + 1]
      val amount =
          if (BinaryProps.tag(buffer, value) == BinaryProps.PERCENT)
              Float.fromBits(buffer[value + 1]).toDouble() *
                  (if (operation == Operation.TRANSLATE_X) width else height) / 100.0
          else BinaryProps.readDouble(buffer, value)
      when (operation) {
        Operation.ROTATE_Z -> matrix.preRotate(Math.toDegrees(amount).toFloat(), pivotX, pivotY)
        Operation.SCALE -> matrix.preScale(amount.toFloat(), amount.toFloat(), pivotX, pivotY)
        Operation.SCALE_X -> matrix.preScale(amount.toFloat(), 1f, pivotX, pivotY)
        Operation.SCALE_Y -> matrix.preScale(1f, amount.toFloat(), pivotX, pivotY)
        Operation.SKEW_X -> matrix.preSkew(Math.tan(amount).toFloat(), 0f, pivotX, pivotY)
        Operation.SKEW_Y -> matrix.preSkew(0f, Math.tan(amount).toFloat(), pivotX, pivotY)
        Operation.TRANSLATE_X -> matrix.preTranslate(PixelUtil.toPixelFromDIP(amount), 0f)
        Operation.TRANSLATE_Y -> matrix.preTranslate(0f, PixelUtil.toPixelFromDIP(amount))
      }
      position = BinaryProps.next(buffer, value)
    }
  }

  private fun isRawMatrixShorthand(transforms: ReadableArray): Boolean =
      transforms.size() == 16 && transforms.getType(0) == ReadableType.Number

  private fun resolveOriginAxis(
      origin: ReadableArray,
      axis: Int,
      dimensionDip: Float,
      defaultDip: Float,
  ): Float {
    if (origin.size() <= axis) return defaultDip
    return when (origin.getType(axis)) {
      ReadableType.Number -> origin.getDouble(axis).toFloat()
      ReadableType.String -> {
        val part = origin.getString(axis) ?: return defaultDip
        if (!part.endsWith("%")) return defaultDip
        try {
          (part.dropLast(1).toDouble() * dimensionDip / 100.0).toFloat()
        } catch (e: NumberFormatException) {
          defaultDip
        }
      }
      else -> defaultDip
    }
  }

  private fun parseTranslateValue(value: ReadableArray, index: Int, dimensionDip: Float): Double {
    if (value.getType(index) != ReadableType.String) {
      return value.getDouble(index)
    }
    val s = value.getString(index) ?: return 0.0
    return TransformHelper.parseTranslateValue(s, dimensionDip.toDouble())
  }

  private fun parseScalarTranslate(map: ReadableMap, key: String, dimensionDip: Float): Double {
    if (map.getType(key) != ReadableType.String) {
      return map.getDouble(key)
    }
    val s = map.getString(key) ?: return 0.0
    return TransformHelper.parseTranslateValue(s, dimensionDip.toDouble())
  }
}
