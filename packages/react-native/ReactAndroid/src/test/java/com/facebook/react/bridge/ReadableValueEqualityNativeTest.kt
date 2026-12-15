/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.bridge

import com.facebook.testutils.shadows.ShadowNativeArray
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowNativeMap
import com.facebook.testutils.shadows.ShadowReadableNativeArray
import com.facebook.testutils.shadows.ShadowReadableNativeMap
import com.facebook.testutils.shadows.ShadowSoLoader
import com.facebook.testutils.shadows.ShadowWritableNativeArray
import com.facebook.testutils.shadows.ShadowWritableNativeMap
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.shadow.api.Shadow

@RunWith(RobolectricTestRunner::class)
@Config(
    shadows =
        [
            ShadowSoLoader::class,
            ShadowNativeLoader::class,
            ShadowNativeMap::class,
            ShadowNativeArray::class,
            ShadowReadableNativeMap::class,
            ShadowWritableNativeMap::class,
            ShadowReadableNativeArray::class,
            ShadowWritableNativeArray::class,
        ]
)
class ReadableValueEqualityNativeTest {
  @Test
  fun nativeAndJavaOnlyValuesHaveSymmetricEqualityAndHashes() {
    val maps = listOf<ReadableMap>(map(), nativeMap(map()))
    val arrays = listOf<ReadableArray>(array(), nativeArray(array()))
    for (a in maps) for (b in maps) {
      assertThat(a).isEqualTo(b)
      assertThat(a.hashCode()).isEqualTo(b.hashCode())
      assertThat(hashSetOf(a)).contains(b)
    }
    for (a in arrays) for (b in arrays) {
      assertThat(a).isEqualTo(b)
      assertThat(a.hashCode()).isEqualTo(b.hashCode())
      assertThat(hashSetOf(a)).contains(b)
    }
  }

  @Test
  fun nativeLongAccessRetainsItsValueWhileEqualityUsesDouble() {
    val native = nativeMap(JavaOnlyMap.of("value", Long.MAX_VALUE))
    assertThat(native.getLong("value")).isEqualTo(Long.MAX_VALUE)
    val rounded = JavaOnlyMap.of("value", Long.MAX_VALUE.toDouble())
    assertThat(native).isEqualTo(rounded)
    assertThat(rounded).isEqualTo(native)
    assertThat(native.hashCode()).isEqualTo(rounded.hashCode())
    val negative = nativeArray(JavaOnlyArray.of(-0.0))
    assertThat(negative).isNotEqualTo(JavaOnlyArray.of(0.0))
    assertThat(nativeArray(JavaOnlyArray.of(Double.NaN)))
        .isEqualTo(nativeArray(JavaOnlyArray.of(Float.NaN)))
  }

  internal companion object {
    fun array(): JavaOnlyArray =
        JavaOnlyArray.of(-0.0, Double.NaN, null, JavaOnlyMap.of("s", "value"))

    fun map(): JavaOnlyMap = JavaOnlyMap.of("n", 1, "list", array())

    fun nativeMap(value: JavaOnlyMap): WritableNativeMap =
        WritableNativeMap().also { Shadow.extract<ShadowNativeMap>(it).backingMap = value }

    fun nativeArray(value: JavaOnlyArray): WritableNativeArray =
        WritableNativeArray().also { Shadow.extract<ShadowNativeArray>(it).backingArray = value }
  }
}
