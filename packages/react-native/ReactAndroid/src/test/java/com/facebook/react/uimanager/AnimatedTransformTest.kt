/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReadableArray
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.assertj.core.data.Offset
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class, ShadowNativeLoader::class])
class AnimatedTransformTest {

  private val ops: List<Pair<Int, Double>> =
      listOf(
          AnimatedTransform.PERSPECTIVE to 900.0,
          AnimatedTransform.TRANSLATE_X to 12.0,
          AnimatedTransform.TRANSLATE_Y to -4.5,
          AnimatedTransform.ROTATE to 0.3,
          AnimatedTransform.ROTATE_X to 0.2,
          AnimatedTransform.ROTATE_Y to -0.1,
          AnimatedTransform.ROTATE_Z to 0.05,
          AnimatedTransform.SCALE to 1.2,
          AnimatedTransform.SCALE_X to 0.9,
          AnimatedTransform.SCALE_Y to 1.1,
      )

  private fun typed(): AnimatedTransform {
    val transform = AnimatedTransform()
    for ((op, value) in ops) {
      transform.add(op, value)
    }
    return transform
  }

  /** The `transform` prop the props map path builds for the same operations. */
  private fun generic(): ReadableArray {
    val array = JavaOnlyArray()
    for ((op, value) in ops) {
      array.pushMap(JavaOnlyMap.of(AnimatedTransform.opName(op), value))
    }
    return array
  }

  private fun assertSameMatrix(width: Float, height: Float, origin: ReadableArray?) {
    val expected = DoubleArray(16)
    TransformHelper.processTransform(generic(), expected, width, height, origin)
    val actual = DoubleArray(16)
    typed().computeMatrix(actual, width, height, origin)
    for (i in 0 until 16) {
      assertThat(actual[i]).describedAs("matrix[$i]").isCloseTo(expected[i], Offset.offset(1e-12))
    }
  }

  @Test
  fun matchesTheGenericMatrixWithoutTransformOrigin() {
    assertSameMatrix(100f, 50f, null)
  }

  @Test
  fun matchesTheGenericMatrixWithTransformOrigin() {
    assertSameMatrix(100f, 50f, JavaOnlyArray.of("25%", 10.0, 3.0))
  }

  @Test
  fun growsPastItsInitialCapacityAndCopies() {
    val source = typed()
    val copy = AnimatedTransform()
    copy.add(AnimatedTransform.SCALE, 5.0)
    copy.copyFrom(source)
    assertThat(copy.size).isEqualTo(ops.size)
    assertThat((0 until copy.size).map { copy.ops[it] to copy.values[it] }).isEqualTo(ops)
  }

  @Test
  fun storesTheSameOverrideValueAsTheGenericPath() {
    val expected = (0 until generic().size()).map { generic().getMap(it)!!.toHashMap() }
    assertThat(typed().toPropsList()).isEqualTo(expected)
  }
}
