/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import com.facebook.common.logging.FLog
import com.facebook.react.bridge.NativeArray
import com.facebook.react.bridge.ReactNativeJNISoLoader
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableType
import com.facebook.react.common.ReactConstants
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.uimanager.BinaryPropIds.TransformOperation as Operation

public object TransformHelper {
  init {
    ReactNativeJNISoLoader.staticInit()
  }

  private val helperMatrix: ThreadLocal<DoubleArray> =
      object : ThreadLocal<DoubleArray>() {
        override fun initialValue(): DoubleArray = DoubleArray(16)
      }

  internal fun convertToRadians(transformMap: ReadableMap, key: String): Double {
    val value: Double
    var inRadians = true
    if (transformMap.getType(key) == ReadableType.String) {
      var stringValue = transformMap.getString(key)!!
      if (stringValue.endsWith("rad")) {
        stringValue = stringValue.dropLast(3)
      } else if (stringValue.endsWith("deg")) {
        inRadians = false
        stringValue = stringValue.dropLast(3)
      }
      value = stringValue.toDouble()
    } else {
      value = transformMap.getDouble(key)
    }
    return if (inRadians) value else MatrixMathHelper.degreesToRadians(value)
  }

  @Deprecated(
      "Use processTransform(ReadableArray, DoubleArray, Float, Float, ReadableArray) instead",
      ReplaceWith("processTransform(...)"),
  )
  @JvmStatic
  public fun processTransform(transforms: ReadableArray, result: DoubleArray) {
    processTransform(transforms, result, 0f, 0f, null)
  }

  @Deprecated(
      "Use processTransform(ReadableArray, DoubleArray, Float, Float, ReadableArray) instead",
      ReplaceWith("processTransform(...)"),
  )
  @JvmStatic
  public fun processTransform(
      transforms: ReadableArray,
      result: DoubleArray,
      viewWidth: Float,
      viewHeight: Float,
      transformOrigin: ReadableArray?,
      allowPercentageResolution: Boolean,
  ) {
    processTransform(transforms, result, viewWidth, viewHeight, transformOrigin)
  }

  @JvmStatic
  public fun processTransform(
      transforms: ReadableArray,
      result: DoubleArray,
      viewWidth: Float,
      viewHeight: Float,
      transformOrigin: ReadableArray?,
  ) {
    processTransform(transforms, result, viewWidth, viewHeight, transformOrigin, null)
  }

  @JvmStatic
  @JvmName("processTransformRecord")
  internal fun processTransformRecord(
      transforms: ReadableArray,
      result: DoubleArray,
      viewWidth: Float,
      viewHeight: Float,
      transformOrigin: ReadableArray?,
  ) {
    val record = transforms as BinaryReadableArray
    processTransform(transforms, result, viewWidth, viewHeight, transformOrigin, record)
  }

  private fun processTransform(
      transforms: ReadableArray,
      result: DoubleArray,
      viewWidth: Float,
      viewHeight: Float,
      transformOrigin: ReadableArray?,
      record: BinaryReadableArray?,
  ) {
    if (transforms is NativeArray && transformOrigin is NativeArray?) {
      nativeProcessTransform(transforms, result, viewWidth, viewHeight, transformOrigin)
      return
    }

    val helperMatrix = helperMatrix.get()!!
    MatrixMathHelper.resetIdentityMatrix(result)
    val offsets =
        getTranslateForTransformOrigin(
            viewWidth,
            viewHeight,
            transformOrigin,
        )

    if (offsets != null) {
      MatrixMathHelper.resetIdentityMatrix(helperMatrix)
      MatrixMathHelper.applyTranslate3D(helperMatrix, offsets[0], offsets[1], offsets[2])
      MatrixMathHelper.multiplyInto(result, result, helperMatrix)
    }

    // If the transforms array is actually just the matrix itself,
    // copy that directly. This is for Fabric LayoutAnimations support.
    // All of the stuff this Java helper does is already done in C++ in Fabric, so we
    // can just use that matrix directly.
    if (record != null) {
      val buffer = record.buffer
      val end = BinaryProps.next(buffer, record.start)
      var operation = record.start + 3
      while (operation < end) {
        val value = BinaryProps.next(buffer, operation)
        processBinaryTransform(
            buffer[operation + 1],
            buffer,
            value,
            helperMatrix,
            viewWidth,
            viewHeight,
        )
        MatrixMathHelper.multiplyInto(result, result, helperMatrix)
        operation = BinaryProps.next(buffer, value)
      }
    } else if (transforms.size() == 16 && transforms.getType(0) == ReadableType.Number) {
      MatrixMathHelper.resetIdentityMatrix(helperMatrix)
      for (i in 0 until transforms.size()) {
        helperMatrix[i] = transforms.getDouble(i)
      }
      MatrixMathHelper.multiplyInto(result, result, helperMatrix)
    } else {
      for (transformIdx in 0 until transforms.size()) {
        val transform = transforms.getMap(transformIdx)!!
        val transformType = transform.keySetIterator().nextKey()

        MatrixMathHelper.resetIdentityMatrix(helperMatrix)
        when (transformType) {
          "matrix" -> {
            val matrix = transform.getArray(transformType)!!
            for (i in 0 until 16) {
              helperMatrix[i] = matrix.getDouble(i)
            }
          }
          "perspective" ->
              MatrixMathHelper.applyPerspective(helperMatrix, transform.getDouble(transformType))
          "rotateX" ->
              MatrixMathHelper.applyRotateX(
                  helperMatrix,
                  convertToRadians(transform, transformType),
              )
          "rotateY" ->
              MatrixMathHelper.applyRotateY(
                  helperMatrix,
                  convertToRadians(transform, transformType),
              )
          "rotate",
          "rotateZ" ->
              MatrixMathHelper.applyRotateZ(
                  helperMatrix,
                  convertToRadians(transform, transformType),
              )
          "scale" -> {
            val scale = transform.getDouble(transformType)
            MatrixMathHelper.applyScaleX(helperMatrix, scale)
            MatrixMathHelper.applyScaleY(helperMatrix, scale)
          }
          "scaleX" -> MatrixMathHelper.applyScaleX(helperMatrix, transform.getDouble(transformType))
          "scaleY" -> MatrixMathHelper.applyScaleY(helperMatrix, transform.getDouble(transformType))
          "scaleZ" -> MatrixMathHelper.applyScaleZ(helperMatrix, transform.getDouble(transformType))
          "translateZ" ->
              MatrixMathHelper.applyTranslate3D(
                  helperMatrix,
                  0.0,
                  0.0,
                  transform.getDouble(transformType),
              )
          "translate" -> {
            val value = transform.getArray(transformType)!!
            val x =
                if (value.getType(0) == ReadableType.String)
                    parseTranslateValue(value.getString(0)!!, viewWidth.toDouble())
                else value.getDouble(0)
            val y =
                if (value.getType(1) == ReadableType.String)
                    parseTranslateValue(value.getString(1)!!, viewHeight.toDouble())
                else value.getDouble(1)
            val z = if (value.size() > 2) value.getDouble(2) else 0.0
            MatrixMathHelper.applyTranslate3D(helperMatrix, x, y, z)
          }
          "translateX" -> {
            val translateValue =
                if (transform.getType(transformType) == ReadableType.String)
                    parseTranslateValue(transform.getString(transformType)!!, viewWidth.toDouble())
                else transform.getDouble(transformType)
            MatrixMathHelper.applyTranslate2D(helperMatrix, translateValue, 0.0)
          }
          "translateY" -> {
            val translateValue =
                if (transform.getType(transformType) == ReadableType.String)
                    parseTranslateValue(transform.getString(transformType)!!, viewHeight.toDouble())
                else transform.getDouble(transformType)
            MatrixMathHelper.applyTranslate2D(helperMatrix, 0.0, translateValue)
          }
          "skewX" ->
              MatrixMathHelper.applySkewX(helperMatrix, convertToRadians(transform, transformType))
          "skewY" ->
              MatrixMathHelper.applySkewY(helperMatrix, convertToRadians(transform, transformType))
          else -> FLog.w(ReactConstants.TAG, "Unsupported transform type: $transformType")
        }

        MatrixMathHelper.multiplyInto(result, result, helperMatrix)
      }
    }

    if (offsets != null) {
      MatrixMathHelper.resetIdentityMatrix(helperMatrix)
      MatrixMathHelper.applyTranslate3D(helperMatrix, -offsets[0], -offsets[1], -offsets[2])
      MatrixMathHelper.multiplyInto(result, result, helperMatrix)
    }
  }

  @OptIn(UnstableReactNativeAPI::class)
  @JvmStatic
  @JvmName("tryProcessSimpleTransformRecord")
  internal fun tryProcessSimpleTransformRecord(
      transforms: ReadableArray,
      origin: ReadableArray?,
      matrix: DoubleArray,
      context: MatrixMathHelper.MatrixDecompositionContext,
  ): Boolean {
    if (!BinaryProps.isTransformRecord(transforms) || !isDefaultOrigin(origin)) return false
    val record = transforms as BinaryReadableArray
    val buffer = record.buffer
    val end = BinaryProps.next(buffer, record.start)
    var operation = record.start + 3
    MatrixMathHelper.resetIdentityMatrix(matrix)
    while (operation < end) {
      if (BinaryProps.tag(buffer, operation) != BinaryProps.INT) return false
      val value = BinaryProps.next(buffer, operation)
      if (value >= end) return false
      val type = BinaryProps.tag(buffer, value)
      if (type != BinaryProps.INT && type != BinaryProps.FLOAT && type != BinaryProps.DOUBLE)
          return false
      val amount = BinaryProps.readDouble(buffer, value)
      if (!amount.isFinite()) return false
      when (buffer[operation + 1]) {
        Operation.TRANSLATE_X ->
            multiplyAffine(matrix, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, amount, 0.0)
        Operation.TRANSLATE_Y ->
            multiplyAffine(matrix, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, amount)
        Operation.SCALE ->
            multiplyAffine(matrix, amount, 0.0, 0.0, 0.0, amount, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0)
        Operation.SCALE_X ->
            multiplyAffine(matrix, amount, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0)
        Operation.SCALE_Y ->
            multiplyAffine(matrix, 1.0, 0.0, 0.0, 0.0, amount, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0)
        Operation.ROTATE_X -> {
          val c = kotlin.math.cos(amount)
          val s = kotlin.math.sin(amount)
          multiplyAffine(matrix, 1.0, 0.0, 0.0, 0.0, c, s, 0.0, -s, c, 0.0, 0.0)
        }
        Operation.ROTATE_Y -> {
          val c = kotlin.math.cos(amount)
          val s = kotlin.math.sin(amount)
          multiplyAffine(matrix, c, 0.0, -s, 0.0, 1.0, 0.0, s, 0.0, c, 0.0, 0.0)
        }
        Operation.ROTATE_Z -> {
          val c = kotlin.math.cos(amount)
          val s = kotlin.math.sin(amount)
          multiplyAffine(matrix, c, s, 0.0, -s, c, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0)
        }
        else -> return false
      }
      operation = BinaryProps.next(buffer, value)
    }
    return MatrixMathHelper.tryDecomposeAffine(matrix, context)
  }

  private fun isDefaultOrigin(origin: ReadableArray?): Boolean =
      origin == null ||
          (origin.size() == 3 &&
              origin.isNull(0) &&
              origin.isNull(1) &&
              origin.getType(2) == ReadableType.Number &&
              origin.getDouble(2) == 0.0)

  private fun multiplyAffine(
      a: DoubleArray,
      b00: Double,
      b01: Double,
      b02: Double,
      b10: Double,
      b11: Double,
      b12: Double,
      b20: Double,
      b21: Double,
      b22: Double,
      tx: Double,
      ty: Double,
  ) {
    val a00 = a[0]
    val a01 = a[1]
    val a02 = a[2]
    val a10 = a[4]
    val a11 = a[5]
    val a12 = a[6]
    val a20 = a[8]
    val a21 = a[9]
    val a22 = a[10]
    val a30 = a[12]
    val a31 = a[13]
    val a32 = a[14]
    a[0] = b00 * a00 + b01 * a10 + b02 * a20 + 0.0 * a30
    a[1] = b00 * a01 + b01 * a11 + b02 * a21 + 0.0 * a31
    a[2] = b00 * a02 + b01 * a12 + b02 * a22 + 0.0 * a32
    a[4] = b10 * a00 + b11 * a10 + b12 * a20 + 0.0 * a30
    a[5] = b10 * a01 + b11 * a11 + b12 * a21 + 0.0 * a31
    a[6] = b10 * a02 + b11 * a12 + b12 * a22 + 0.0 * a32
    a[8] = b20 * a00 + b21 * a10 + b22 * a20 + 0.0 * a30
    a[9] = b20 * a01 + b21 * a11 + b22 * a21 + 0.0 * a31
    a[10] = b20 * a02 + b21 * a12 + b22 * a22 + 0.0 * a32
    a[12] = tx * a00 + ty * a10 + 0.0 * a20 + 1.0 * a30
    a[13] = tx * a01 + ty * a11 + 0.0 * a21 + 1.0 * a31
    a[14] = tx * a02 + ty * a12 + 0.0 * a22 + 1.0 * a32
  }

  /** Applies the binary transform [operation], whose value is the token at [value]. */
  @OptIn(UnstableReactNativeAPI::class)
  private fun processBinaryTransform(
      operation: Int,
      buffer: IntArray,
      value: Int,
      matrix: DoubleArray,
      viewWidth: Float,
      viewHeight: Float,
  ) {
    MatrixMathHelper.resetIdentityMatrix(matrix)
    when (operation) {
      Operation.MATRIX -> {
        var element = value + 3
        for (i in 0 until 16) {
          matrix[i] = BinaryProps.readDouble(buffer, element)
          element = BinaryProps.next(buffer, element)
        }
      }
      Operation.PERSPECTIVE ->
          MatrixMathHelper.applyPerspective(matrix, BinaryProps.readDouble(buffer, value))
      Operation.ROTATE_X ->
          MatrixMathHelper.applyRotateX(matrix, BinaryProps.readDouble(buffer, value))
      Operation.ROTATE_Y ->
          MatrixMathHelper.applyRotateY(matrix, BinaryProps.readDouble(buffer, value))
      Operation.ROTATE_Z ->
          MatrixMathHelper.applyRotateZ(matrix, BinaryProps.readDouble(buffer, value))
      Operation.SCALE -> {
        val scale = BinaryProps.readDouble(buffer, value)
        MatrixMathHelper.applyScaleX(matrix, scale)
        MatrixMathHelper.applyScaleY(matrix, scale)
      }
      Operation.SCALE_X ->
          MatrixMathHelper.applyScaleX(matrix, BinaryProps.readDouble(buffer, value))
      Operation.SCALE_Y ->
          MatrixMathHelper.applyScaleY(matrix, BinaryProps.readDouble(buffer, value))
      Operation.SCALE_Z ->
          MatrixMathHelper.applyScaleZ(matrix, BinaryProps.readDouble(buffer, value))
      Operation.TRANSLATE_X ->
          MatrixMathHelper.applyTranslate2D(matrix, binaryTranslate(buffer, value, viewWidth), 0.0)
      Operation.TRANSLATE_Y ->
          MatrixMathHelper.applyTranslate2D(matrix, 0.0, binaryTranslate(buffer, value, viewHeight))
      Operation.TRANSLATE_Z ->
          MatrixMathHelper.applyTranslate3D(matrix, 0.0, 0.0, BinaryProps.readDouble(buffer, value))
      Operation.SKEW_X -> MatrixMathHelper.applySkewX(matrix, BinaryProps.readDouble(buffer, value))
      Operation.SKEW_Y -> MatrixMathHelper.applySkewY(matrix, BinaryProps.readDouble(buffer, value))
      else ->
          FLog.w(ReactConstants.TAG, "Unsupported transform type: ${Operation.NAMES[operation]}")
    }
  }

  private fun binaryTranslate(buffer: IntArray, value: Int, dimension: Float): Double =
      if (BinaryProps.tag(buffer, value) == BinaryProps.PERCENT)
          Float.fromBits(buffer[value + 1]).toDouble() * dimension / 100.0
      else BinaryProps.readDouble(buffer, value)

  internal fun parseTranslateValue(stringValue: String, dimension: Double): Double {
    return try {
      if (stringValue.endsWith("%")) {
        val percentage = stringValue.dropLast(1).toDouble()
        percentage * dimension / 100.0
      } else {
        stringValue.toDouble()
      }
    } catch (e: NumberFormatException) {
      FLog.w(ReactConstants.TAG, "Invalid translate value: $stringValue")
      0.0
    }
  }

  private fun getTranslateForTransformOrigin(
      viewWidth: Float,
      viewHeight: Float,
      transformOrigin: ReadableArray?,
  ): DoubleArray? {
    if (transformOrigin == null || (viewHeight == 0f && viewWidth == 0f)) {
      return null
    }

    val viewCenterX = viewWidth / 2.0
    val viewCenterY = viewHeight / 2.0
    val origin = doubleArrayOf(viewCenterX, viewCenterY, 0.0)

    for (i in 0 until minOf(transformOrigin.size(), 3)) {
      when (transformOrigin.getType(i)) {
        ReadableType.Number -> origin[i] = transformOrigin.getDouble(i)
        ReadableType.String -> {
          val part = transformOrigin.getString(i)!!
          if (part.endsWith("%")) {
            val valPercent = part.dropLast(1).toDouble()
            origin[i] = (if (i == 0) viewWidth else viewHeight) * valPercent / 100.0
          }
        }
        else -> {}
      }
    }

    val newTranslateX = -viewCenterX + origin[0]
    val newTranslateY = -viewCenterY + origin[1]
    val newTranslateZ = origin[2]

    return doubleArrayOf(newTranslateX, newTranslateY, newTranslateZ)
  }

  /** Native implementation of [SkewMatrixHelper.isAffine2DTransformWithSkew]. */
  @JvmStatic
  internal fun isAffine2DTransformWithSkew(transforms: NativeArray): Boolean =
      nativeIsAffine2DTransformWithSkew(transforms)

  @JvmStatic
  private external fun nativeIsAffine2DTransformWithSkew(transforms: NativeArray): Boolean

  @JvmStatic
  private external fun nativeProcessTransform(
      transforms: NativeArray,
      result: DoubleArray,
      viewWidth: Float,
      viewHeight: Float,
      transformOrigin: NativeArray?,
  )
}
