/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import com.facebook.react.bridge.ReadableArray

/**
 * A transform from the shared animation backend, kept as primitive operations instead of a
 * `ReadableArray` of maps. Only operations with a plain number value are representable here:
 * translations in pixels, scales, rotations in radians and perspective. Anything else (percentages,
 * skews, matrices) goes through the generic `transform` prop.
 *
 * Instances are reused across frames by their owner, so callers copy with [copyFrom] instead of
 * keeping references to a holder they don't own.
 */
internal class AnimatedTransform {
  @JvmField var size: Int = 0
  @JvmField var ops: IntArray = IntArray(INITIAL_CAPACITY)
  @JvmField var values: DoubleArray = DoubleArray(INITIAL_CAPACITY)

  fun clear() {
    size = 0
  }

  fun add(op: Int, value: Double) {
    if (size == ops.size) {
      ops = ops.copyOf(size * 2)
      values = values.copyOf(size * 2)
    }
    ops[size] = op
    values[size] = value
    size++
  }

  fun copyFrom(other: AnimatedTransform) {
    if (ops.size < other.size) {
      ops = IntArray(other.size)
      values = DoubleArray(other.size)
    }
    other.ops.copyInto(ops, 0, 0, other.size)
    other.values.copyInto(values, 0, 0, other.size)
    size = other.size
  }

  /**
   * Writes the same matrix as [TransformHelper.processTransform] would for the equivalent
   * `ReadableArray`, including the transform origin offsets.
   */
  fun computeMatrix(
      result: DoubleArray,
      viewWidth: Float,
      viewHeight: Float,
      transformOrigin: ReadableArray?,
  ) {
    val helper = helperMatrix.get()!!
    MatrixMathHelper.resetIdentityMatrix(result)
    val offsets =
        TransformHelper.getTranslateForTransformOrigin(viewWidth, viewHeight, transformOrigin)
    if (offsets != null) {
      MatrixMathHelper.resetIdentityMatrix(helper)
      MatrixMathHelper.applyTranslate3D(helper, offsets[0], offsets[1], offsets[2])
      MatrixMathHelper.multiplyInto(result, result, helper)
    }
    for (i in 0 until size) {
      val value = values[i]
      MatrixMathHelper.resetIdentityMatrix(helper)
      when (ops[i]) {
        TRANSLATE_X -> MatrixMathHelper.applyTranslate2D(helper, value, 0.0)
        TRANSLATE_Y -> MatrixMathHelper.applyTranslate2D(helper, 0.0, value)
        SCALE -> {
          MatrixMathHelper.applyScaleX(helper, value)
          MatrixMathHelper.applyScaleY(helper, value)
          MatrixMathHelper.applyScaleZ(helper, value)
        }
        SCALE_X -> MatrixMathHelper.applyScaleX(helper, value)
        SCALE_Y -> MatrixMathHelper.applyScaleY(helper, value)
        ROTATE,
        ROTATE_Z -> MatrixMathHelper.applyRotateZ(helper, value)
        ROTATE_X -> MatrixMathHelper.applyRotateX(helper, value)
        ROTATE_Y -> MatrixMathHelper.applyRotateY(helper, value)
        PERSPECTIVE -> MatrixMathHelper.applyPerspective(helper, value)
        else -> error("Unknown animated transform op: ${ops[i]}")
      }
      MatrixMathHelper.multiplyInto(result, result, helper)
    }
    if (offsets != null) {
      MatrixMathHelper.resetIdentityMatrix(helper)
      MatrixMathHelper.applyTranslate3D(helper, -offsets[0], -offsets[1], -offsets[2])
      MatrixMathHelper.multiplyInto(result, result, helper)
    }
  }

  /**
   * The value the generic path stores for a synchronous `transform` override: one single-key map
   * per operation, matching `JavaOnlyMap.toHashMap()` of the decoded props.
   */
  fun toPropsList(): ArrayList<Map<String, Any?>> {
    val list = ArrayList<Map<String, Any?>>(size)
    for (i in 0 until size) {
      list.add(hashMapOf(opName(ops[i]) to values[i]))
    }
    return list
  }

  companion object {
    private const val INITIAL_CAPACITY = 4

    const val TRANSLATE_X: Int = 0
    const val TRANSLATE_Y: Int = 1
    const val SCALE: Int = 2
    const val SCALE_X: Int = 3
    const val SCALE_Y: Int = 4
    const val ROTATE: Int = 5
    const val ROTATE_X: Int = 6
    const val ROTATE_Y: Int = 7
    const val ROTATE_Z: Int = 8
    const val PERSPECTIVE: Int = 9

    private val helperMatrix: ThreadLocal<DoubleArray> =
        object : ThreadLocal<DoubleArray>() {
          override fun initialValue(): DoubleArray = DoubleArray(16)
        }

    fun opName(op: Int): String =
        when (op) {
          TRANSLATE_X -> ViewProps.TRANSLATE_X
          TRANSLATE_Y -> ViewProps.TRANSLATE_Y
          SCALE -> "scale"
          SCALE_X -> ViewProps.SCALE_X
          SCALE_Y -> ViewProps.SCALE_Y
          ROTATE -> "rotate"
          ROTATE_X -> "rotateX"
          ROTATE_Y -> "rotateY"
          ROTATE_Z -> "rotateZ"
          PERSPECTIVE -> "perspective"
          else -> error("Unknown animated transform op: $op")
        }
  }
}
