/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.bridge

import org.assertj.core.api.Assertions.assertThat
import org.junit.Test

class ReadableValueEqualityTest {
  @Test
  fun numbersUseDoubleEqualityAndHashing() {
    val values = listOf(1, 1L, 1.0f, 1.0)
    val arrays = values.map { JavaOnlyArray.of(it) }
    for (a in arrays) for (b in arrays) {
      assertThat(a).isEqualTo(b)
      assertThat(a.hashCode()).isEqualTo(b.hashCode())
    }
    assertThat(HashSet(arrays)).hasSize(1)
    assertThat(JavaOnlyArray.of(Double.NaN)).isEqualTo(JavaOnlyArray.of(Float.NaN))
    assertThat(JavaOnlyArray.of(0.0)).isNotEqualTo(JavaOnlyArray.of(-0.0))
    assertThat(JavaOnlyArray.of(Long.MAX_VALUE))
        .isEqualTo(JavaOnlyArray.of(Long.MAX_VALUE.toDouble()))
  }

  @Test
  fun mapsIgnoreKeyOrderAndCompareNestedValues() {
    val first = JavaOnlyMap.of("a", JavaOnlyArray.of(1, null), "b", true)
    val second = JavaOnlyMap.of("b", true, "a", JavaOnlyArray.of(1.0, null))
    assertThat(first).isEqualTo(second)
    assertThat(second).isEqualTo(first)
    assertThat(first.hashCode()).isEqualTo(second.hashCode())
    assertThat(HashSet(listOf(first, second))).hasSize(1)
    assertThat(first).isNotEqualTo(JavaOnlyMap.of("b", true))
    assertThat(first).isNotEqualTo(JavaOnlyMap.of("a", JavaOnlyArray.of(null, 1), "b", true))
  }

  @Test
  fun unknownJavaValuesUseObjectEquality() {
    val value = Any()
    val first = JavaOnlyMap.of("value", value)
    val second = JavaOnlyMap.of("value", value)
    assertThat(first).isEqualTo(second)
    assertThat(first.hashCode()).isEqualTo(second.hashCode())
    assertThat(first).isNotEqualTo(JavaOnlyMap.of("value", Any()))
    assertThat(JavaOnlyArray.of(value)).isEqualTo(JavaOnlyArray.of(value))
  }
}
