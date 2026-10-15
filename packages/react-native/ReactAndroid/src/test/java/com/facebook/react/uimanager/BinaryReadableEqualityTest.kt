/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableValueEqualityNativeTest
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
class BinaryReadableEqualityTest {
  @Test
  fun allThreeMapAndArrayImplementationsAgreeInBothDirections() {
    val source =
        BinaryPropsLibraryWire.raw(
            mapOf("n" to 1, "list" to listOf(-0.0, Double.NaN, null, mapOf("s" to "value")))
        )
    var binary: ReadableMap? = null
    BinaryPropReader.forEach(source, 0, source.size) { _, section ->
      val records = section.records()
      check(records.next())
      binary = records.readMap()
    }
    val owned = checkNotNull(binary)
    source.fill(0)
    val maps =
        listOf<ReadableMap>(
            ReadableValueEqualityNativeTest.map(),
            ReadableValueEqualityNativeTest.nativeMap(ReadableValueEqualityNativeTest.map()),
            owned,
        )
    val arrays =
        listOf<ReadableArray>(
            ReadableValueEqualityNativeTest.array(),
            ReadableValueEqualityNativeTest.nativeArray(ReadableValueEqualityNativeTest.array()),
            checkNotNull(owned.getArray("list")),
        )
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
    for (map in maps) {
      assertThat(map).isNotEqualTo(JavaOnlyMap.of("n", 1))
      assertThat(map).isNotEqualTo(map.toHashMap())
    }
    for (array in arrays) assertThat(array).isNotEqualTo(array.toArrayList())
    val withNull = JavaOnlyMap.of("missing", null)
    assertThat(owned).isNotEqualTo(withNull)
    assertThat(withNull).isNotEqualTo(owned)
  }
}
