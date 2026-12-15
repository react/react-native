/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.uimanager.BinaryPropIds.TransformOperation as Operation
import com.facebook.react.uimanager.MatrixMathHelper.MatrixDecompositionContext
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import kotlin.random.Random
import org.assertj.core.api.Assertions.assertThat
import org.json.JSONObject
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

internal fun binaryTransform(vararg operations: Pair<Int, Double>): ReadableArray {
  val words = ArrayList<Int>()
  words.add(BinaryPropIds.View.TRANSFORM shl 8 or 7)
  words.add(operations.size * 2)
  words.add(operations.size * 5)
  for ((operation, value) in operations) {
    words.add(2)
    words.add(operation)
    words.add(4)
    words.add((value.toBits() ushr 32).toInt())
    words.add(value.toBits().toInt())
  }
  return checkNotNull(BinaryProps.readArray(words.toIntArray(), 0))
}

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class, ShadowNativeLoader::class])
class BinaryTransformFastPathTest {
  @Test
  fun originalDecompositionGoldensRemainUnchanged() {
    val fixtures =
        JSONObject(
                checkNotNull(javaClass.getResource("matrix-decomposition-original.json")).readText()
            )
            .getJSONArray("cases")
    for (i in 0 until fixtures.length()) {
      val fixture = fixtures.getJSONObject(i)
      val values = fixture.getJSONArray("matrix")
      val matrix = DoubleArray(16) { values.getDouble(it) }
      val context = MatrixDecompositionContext()
      context.reset()
      MatrixMathHelper.decomposeMatrix(matrix, context)
      for ((key, actual) in
          listOf(
              "scale" to context.scale,
              "skew" to context.skew,
              "translation" to context.translation,
              "rotationDegrees" to context.rotationDegrees,
              "perspective" to context.perspective,
          )) {
        val expected = fixture.getJSONArray(key)
        for (j in actual.indices) assertThat(actual[j])
            .describedAs("${fixture.getString("name")} $key[$j]")
            .isEqualTo(expected.getDouble(j))
      }
    }
  }

  @Test
  fun affinePermutationMatrixAndDecompositionMatchFullPipeline() {
    val random = Random(173)
    val kinds =
        intArrayOf(
            Operation.TRANSLATE_X,
            Operation.TRANSLATE_Y,
            Operation.ROTATE_X,
            Operation.ROTATE_Y,
            Operation.ROTATE_Z,
            Operation.SCALE,
            Operation.SCALE_X,
            Operation.SCALE_Y,
        )
    repeat(250) {
      val operations =
          kinds.toList().shuffled(random).map { kind ->
            kind to
                when (kind) {
                  Operation.SCALE,
                  Operation.SCALE_X,
                  Operation.SCALE_Y -> if (random.nextBoolean()) -2.0 else 3.0
                  Operation.TRANSLATE_X,
                  Operation.TRANSLATE_Y -> random.nextDouble(-100.0, 100.0)
                  else -> random.nextDouble(-Math.PI, Math.PI)
                }
          }
      compareWithFull(binaryTransform(*operations.toTypedArray()), null)
    }
    for (angle in listOf(-Math.PI, -Math.PI / 2, -0.0, 0.0, Math.PI / 2, Math.PI)) {
      compareWithFull(
          binaryTransform(Operation.ROTATE_Z to angle, Operation.SCALE_X to -2.0),
          JavaOnlyArray.of(null, null, 0),
      )
    }
  }

  private fun compareWithFull(record: ReadableArray, origin: ReadableArray?) {
    val fast = DoubleArray(16)
    val full = DoubleArray(16)
    val fastContext = MatrixDecompositionContext()
    val fullContext = MatrixDecompositionContext()
    assertThat(TransformHelper.tryProcessSimpleTransformRecord(record, origin, fast, fastContext))
        .isTrue()
    TransformHelper.processTransformRecord(record, full, 320f, 240f, origin)
    fullContext.reset()
    MatrixMathHelper.decomposeMatrix(full, fullContext)
    assertThat(fast.map { it.toBits() }).isEqualTo(full.map { it.toBits() })
    for ((actual, expected) in
        listOf(
            fastContext.scale to fullContext.scale,
            fastContext.skew to fullContext.skew,
            fastContext.rotationDegrees to fullContext.rotationDegrees,
            fastContext.translation to fullContext.translation,
            fastContext.perspective to fullContext.perspective,
        )) {
      assertThat(actual.map { it.toBits() }).isEqualTo(expected.map { it.toBits() })
    }
  }

  @Test
  fun unsupportedOriginsOperationsAndSingularMatricesFallBack() {
    val matrix = DoubleArray(16)
    val context = MatrixDecompositionContext()
    val simple = binaryTransform(Operation.ROTATE_Z to .3)
    for (origin in
        listOf(
            JavaOnlyArray.of(0, null, 0),
            JavaOnlyArray.of("50%", "50%", 0),
            JavaOnlyArray.of(null, null, 1),
        )) {
      assertThat(TransformHelper.tryProcessSimpleTransformRecord(simple, origin, matrix, context))
          .isFalse()
    }
    for ((operation, value) in
        listOf(
            Operation.SKEW_X to .3,
            Operation.SKEW_Y to .3,
            Operation.TRANSLATE_Z to 0.0,
            Operation.SCALE_Z to 1.0,
            Operation.PERSPECTIVE to 500.0,
            Operation.SCALE_X to 0.0,
            Operation.SCALE_Y to 1e-7,
            Operation.SCALE to Double.NaN,
            Operation.ROTATE_X to Double.POSITIVE_INFINITY,
        )) {
      assertThat(
              TransformHelper.tryProcessSimpleTransformRecord(
                  binaryTransform(operation to value),
                  null,
                  matrix,
                  context,
              )
          )
          .describedAs("$operation $value")
          .isFalse()
    }
    assertThat(
            TransformHelper.tryProcessSimpleTransformRecord(
                JavaOnlyArray.of(JavaOnlyMap.of("scale", 2.0)),
                null,
                matrix,
                context,
            )
        )
        .isFalse()
    val percent =
        checkNotNull(
            BinaryProps.readArray(
                intArrayOf(
                    BinaryPropIds.View.TRANSFORM shl 8 or 7,
                    2,
                    4,
                    2,
                    Operation.TRANSLATE_X,
                    5,
                    50f.toBits(),
                ),
                0,
            )
        )
    assertThat(TransformHelper.tryProcessSimpleTransformRecord(percent, null, matrix, context))
        .isFalse()
  }

  @Test
  fun recordSkewMatrixMatchesMapIncludingOriginAndPercent() {
    val record =
        binaryTransform(
            Operation.ROTATE_Z to .4,
            Operation.SKEW_X to .3,
            Operation.SCALE_Y to -2.0,
            Operation.TRANSLATE_Y to 7.0,
        )
    val map =
        JavaOnlyArray.of(
            JavaOnlyMap.of("rotateZ", .4),
            JavaOnlyMap.of("skewX", .3),
            JavaOnlyMap.of("scaleY", -2.0),
            JavaOnlyMap.of("translateY", 7.0),
        )
    val metrics = android.util.DisplayMetrics().apply { density = 2f }
    DisplayMetricsHolder.setScreenDisplayMetrics(metrics)
    assertThat(SkewMatrixHelper.isAffine2DTransformWithSkew(record)).isTrue()
    for (origin in listOf(null, JavaOnlyArray.of("25%", 20.0, 0))) {
      val actual = FloatArray(9)
      val expected = FloatArray(9)
      SkewMatrixHelper.buildAffine2DMatrix(record, 320f, 240f, origin).getValues(actual)
      SkewMatrixHelper.buildAffine2DMatrix(map, 320f, 240f, origin).getValues(expected)
      assertThat(actual).containsExactly(*expected)
    }
    assertThat(
            SkewMatrixHelper.isAffine2DTransformWithSkew(
                binaryTransform(Operation.SKEW_X to .3, Operation.ROTATE_X to .1)
            )
        )
        .isFalse()
  }
}
