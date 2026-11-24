/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import com.facebook.react.bridge.ReactSoftExceptionLogger
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowNativeMap
import com.facebook.testutils.shadows.ShadowReadableNativeArray
import com.facebook.testutils.shadows.ShadowReadableNativeMap
import com.facebook.testutils.shadows.ShadowSoLoader
import com.facebook.testutils.shadows.ShadowWritableNativeArray
import com.facebook.testutils.shadows.ShadowWritableNativeMap
import org.assertj.core.api.Assertions.assertThat
import org.json.JSONArray
import org.json.JSONObject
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
            ShadowReadableNativeMap::class,
            ShadowWritableNativeMap::class,
            ShadowReadableNativeArray::class,
            ShadowWritableNativeArray::class,
        ]
)
class BinarySchemaFixtureTest {
  @Test
  fun registrySchemasDecodeCppCompactRecordsAndCacheLayouts() {
    val fixtures =
        JSONArray(
            checkNotNull(javaClass.getResource("binary-props-generated-compact.json")).readText()
        )
    for (i in 0 until fixtures.length()) {
      val fixture = fixtures.getJSONObject(i)
      fixture.optJSONArray("percentCases")?.let { values ->
        for (index in 0 until values.length()) {
          val entry = values.getJSONObject(index)
          assertThat(BinaryPercent.format(Float.fromBits(entry.getInt("bits")), true))
              .isEqualTo(entry.getString("value"))
          assertThat(BinaryPercent.format(Float.fromBits(entry.getInt("bits"))))
              .isEqualTo(entry.getString("fixed"))
        }
      }
      val cache = BinaryPropSchemaCache()
      var loads = 0
      val words = fixture.getJSONArray("ints")
      val source = IntArray(words.length()) { words.getInt(it) }
      repeat(2) {
        val input = source.clone()
        val actual =
            BinaryProps.decode(
                input,
                0,
                input.size,
                fixture.getString("component"),
                schemaCache = cache,
                loadSchema = {
                  loads++
                  fixture.getJSONObject("schema").toString()
                },
            )
        input.fill(0)
        assertThat(plain(actual)).isEqualTo(plain(fixture.getJSONObject("value")))
      }
      assertThat(loads).isEqualTo(1)
    }
  }

  @Test
  fun droppedRawSectionsReportOncePerComponentAndKeepBaseProps() {
    val messages = ArrayList<String?>()
    val listener =
        ReactSoftExceptionLogger.ReactSoftExceptionListener { _, cause ->
          messages.add(cause.message)
        }
    ReactSoftExceptionLogger.addListener(listener)
    try {
      val cache = BinaryPropSchemaCache()
      val source = intArrayOf(10, 0, BinaryPropIds.View.OPACITY shl 8 or 3, .5f.toBits())
      repeat(2) {
        val map = BinaryProps.decode(source, 0, source.size, "LibraryOne", schemaCache = cache)
        assertThat(map.toHashMap()).containsOnlyKeys("opacity")
        assertThat(map.getDouble("opacity")).isEqualTo(.5)
      }
      BinaryProps.decode(source, 0, source.size, "LibraryTwo", schemaCache = cache)
      assertThat(messages)
          .containsExactly("Skipping LibraryOne prop 0", "Skipping LibraryTwo prop 0")
    } finally {
      ReactSoftExceptionLogger.removeListener(listener)
    }
  }

  private fun plain(value: Any?): Any? =
      when (value) {
        null,
        JSONObject.NULL -> null
        is ReadableMap -> plain(value.toHashMap())
        is ReadableArray -> plain(value.toArrayList())
        is JSONObject -> value.keys().asSequence().associateWith { plain(value.get(it)) }
        is JSONArray -> (0 until value.length()).map { plain(value.get(it)) }
        is Map<*, *> -> value.mapValues { plain(it.value) }
        is List<*> -> value.map { plain(it) }
        is Number -> value.toDouble()
        else -> value
      }
}
