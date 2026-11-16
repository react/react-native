/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableType
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.views.image.readImageProp
import com.facebook.react.views.scroll.readScrollViewProp
import com.facebook.react.views.text.readParagraphProp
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
            ShadowWritableNativeMap::class,
            ShadowReadableNativeMap::class,
            ShadowWritableNativeArray::class,
            ShadowReadableNativeArray::class,
        ],
)
class BinaryPropsTest {
  /** The ints BinaryPropsWriterTest.cpp pins: both pin the format. */
  private val records =
      intArrayOf(
          9 shl 8 or 3,
          0x3f000000,
          36 shl 8 or 2,
          1,
          33 shl 8 or 6,
          2,
          0xe9,
          0x1f600,
          23 shl 8 or 0,
          32 shl 8 or 9,
          4,
          8,
          0 shl 8 or 3,
          0x3f800000,
          1 shl 8 or 3,
          0x40000000,
          2 shl 8 or 3,
          0x40400000,
          3 shl 8 or 3,
          0x40800000,
          106 shl 8 or 7,
          1,
          3,
          6,
          1,
          'a'.code,
          88 shl 8 or 5,
          0x42480000,
      )

  @Test
  fun readsTheTokenLayoutCppWrites() {
    val starts =
        generateSequence(0) { BinaryProps.next(records, it) }.takeWhile { it < records.size }
    val values = starts.associate { BinaryProps.propId(records, it) to it }

    assertThat(values.keys).containsExactly(9, 36, 33, 23, 32, 106, 88)
    assertThat(BinaryProps.readFloat(records, values.getValue(9))).isEqualTo(0.5f)
    assertThat(
            BinaryProps.readEnum(
                records,
                values.getValue(36),
                BinaryPropIds.View.OVERFLOW_VALUES,
            )
        )
        .isEqualTo("hidden")
    assertThat(BinaryProps.readString(records, values.getValue(33))).isEqualTo("é😀")
    assertThat(BinaryProps.isNull(records, values.getValue(23))).isTrue()
    assertThat(readViewProp(records, values.getValue(32)))
        .isEqualTo(JavaOnlyMap.of("left", 1.0, "top", 2.0, "right", 3.0, "bottom", 4.0))
    assertThat(BinaryProps.readArray(records, values.getValue(106))?.toArrayList())
        .containsExactly("a")
    assertThat(BinaryProps.readLengthPercentage(records, values.getValue(88)))
        .isEqualTo(LengthPercentage(50f, LengthPercentageType.PERCENT))
  }

  @Test
  fun backgroundImagesReadConicAndUrlFields() {
    val conic =
        intArrayOf(
            BinaryProps.STRUCT,
            2,
            4,
            BinaryProps.INT,
            2,
            6 shl 8 or BinaryProps.FLOAT,
            45f.toRawBits(),
        )
    assertThat(readBackgroundImage(conic, 0).toHashMap())
        .isEqualTo(mapOf("type" to "conic-gradient", "from" to 45.0))
    val uri = "asset.png".codePoints().toArray()
    val url =
        intArrayOf(
            BinaryProps.STRUCT,
            4,
            8 + uri.size,
            BinaryProps.INT,
            3,
            7 shl 8 or BinaryProps.STRING,
            uri.size,
        ) +
            uri +
            intArrayOf(
                8 shl 8 or BinaryProps.FLOAT,
                100f.toRawBits(),
                9 shl 8 or BinaryProps.FLOAT,
                50f.toRawBits(),
            )
    assertThat(readBackgroundImage(url, 0).toHashMap())
        .isEqualTo(
            mapOf(
                "type" to "url",
                "uri" to "asset.png",
                "intrinsicWidth" to 100.0,
                "intrinsicHeight" to 50.0,
            )
        )
  }

  /** A struct's read function names its fields: an unset field is absent, an enum is a string. */
  @Test
  fun structFieldsAreNamedByTheirReadFunction() {
    val state =
        intArrayOf(
            BinaryPropIds.View.ACCESSIBILITY_STATE shl 8 or BinaryProps.STRUCT,
            3,
            6,
            0 shl 8 or BinaryProps.BOOL,
            1,
            2 shl 8 or BinaryProps.BOOL,
            0,
            4 shl 8 or BinaryProps.INT,
            0,
        )
    val map = readAccessibilityState(state, 0)

    assertThat(map.hasKey("selected")).isFalse()
    assertThat(map.getBoolean("disabled")).isTrue()
    assertThat(map.getType("checked")).isEqualTo(ReadableType.String)
    assertThat(map.getString("checked")).isEqualTo("mixed")
    assertThat(map.toHashMap())
        .isEqualTo(hashMapOf("disabled" to true, "busy" to false, "checked" to "mixed"))
  }

  /**
   * A raw record carries the length of its ints: readers skip it, and the map fallback rejects it.
   */
  @Test
  fun rawRecordsAreSkipped() {
    val buffer =
        intArrayOf(
            BinaryPropIds.View.OPACITY shl 8 or BinaryProps.FLOAT,
            0.5f.toRawBits(),
            BinaryPropIds.View.TRANSFORM shl 8 or BinaryProps.RAW,
            3,
            7,
            8,
            9,
            BinaryPropIds.View.Z_INDEX shl 8 or BinaryProps.INT,
            2,
        )
    val raw = mutableListOf<Int>()
    val ids = mutableListOf<Int>()
    BinaryPropReader.forEach(buffer, 0, buffer.size) { id, reader ->
      ids.add(id)
      if (id == BinaryPropIds.View.TRANSFORM) {
        raw.addAll(buffer.slice(reader.rawStart until reader.rawStart + reader.rawSize))
      }
    }

    assertThat(ids)
        .containsExactly(
            BinaryPropIds.View.OPACITY,
            BinaryPropIds.View.TRANSFORM,
            BinaryPropIds.View.Z_INDEX,
        )
    assertThat(raw).containsExactly(7, 8, 9)
    BinaryProps.decode(buffer, 0, buffer.size, "RCTView")
  }

  /**
   * The ints BinaryPropsWriterTest.cpp pins for a component's own section: its records and code
   * points read back.
   */
  @Test
  fun readsTheRecordsOfAComponentSection() {
    val buffer =
        intArrayOf(
            9 shl 8 or 3,
            0x3f000000,
            0 shl 8 or 10,
            7,
            1 shl 8 or 2,
            2,
            2 shl 8 or 10,
            3,
            2,
            0xe9,
            0x1f600,
        )
    val section = BinaryPropReader(buffer, 2, buffer.size)
    assertThat(section.next()).isTrue()
    assertThat(section.id).isEqualTo(BinaryPropIds.COMPONENT_SECTION)
    val records = section.records()
    assertThat(records.next()).isTrue()
    assertThat(records.id).isEqualTo(1)
    assertThat(records.readInt()).isEqualTo(2)
    assertThat(records.next()).isTrue()
    assertThat(records.id).isEqualTo(2)
    assertThat(BinaryPropReader.readCodePoints(buffer, records.rawStart))
        .isEqualTo("\u00e9\ud83d\ude00")
    assertThat(records.next()).isFalse()
  }

  /** The names, enum values and value reader of a component's records. */
  private class Component(
      val first: Int,
      val names: Array<String>,
      val enumValues: (Int) -> Array<String>?,
      val readProp: (IntArray, Int) -> Any?,
  )

  private val components =
      mapOf(
          "View" to
              Component(
                  1,
                  BinaryPropIds.View.NAMES,
                  BinaryPropIds.View::enumValues,
                  ::readViewProp,
              ),
          "Paragraph" to
              Component(
                  512,
                  BinaryPropIds.Paragraph.NAMES,
                  BinaryPropIds.Paragraph::enumValues,
                  ::readParagraphProp,
              ),
          "Image" to
              Component(
                  512,
                  BinaryPropIds.Image.NAMES,
                  BinaryPropIds.Image::enumValues,
                  ::readImageProp,
              ),
          "ScrollView" to
              Component(
                  512,
                  BinaryPropIds.ScrollView.NAMES,
                  BinaryPropIds.ScrollView::enumValues,
                  ::readScrollViewProp,
              ),
      )

  /**
   * binary-props-tables.json pins these tables and the C++ ones in BinaryPropsWriterTest.cpp: the
   * names, the enum values and the fields each struct read function names.
   */
  @Test
  fun tablesMatchTheSharedFixture() {
    val tables = BinaryPropsStructSamples.tables
    assertThat(BinaryPropIds.TransformOperation.NAMES.toList())
        .isEqualTo(strings(tables.getJSONArray("transformOperations")))
    val enums = tables.getJSONObject("enums")
    assertThat(keys(enums)).isEqualTo(components.keys)
    for ((componentName, component) in components) {
      assertThat(component.names.toList())
          .isEqualTo(strings(tables.getJSONObject("propNames").getJSONArray(componentName)))
      assertThat(
              component.names
                  .withIndex()
                  .mapNotNull { (index, name) ->
                    component.enumValues(component.first + index)?.let { name to it.toList() }
                  }
                  .toMap()
          )
          .isEqualTo(json(enums.getJSONObject(componentName)))
      for ((name, fields) in BinaryPropsStructSamples.structs(componentName)) {
        val id = component.names.indexOf(name) + component.first
        for ((token, value) in BinaryPropsStructSamples.samples(name, fields)) {
          val record = intArrayOf(id shl 8 or token[0]) + token.drop(1)
          assertThat(BinaryPropsStructSamples.plain(component.readProp(record, 0)))
              .describedAs("$componentName $name")
              .isEqualTo(value)
        }
      }
    }
  }

  private fun json(value: Any?): Any? =
      when (value) {
        is JSONObject -> keys(value).associateWith { json(value.get(it)) }
        is JSONArray -> List(value.length()) { json(value.get(it)) }
        else -> value
      }

  private fun strings(array: JSONArray): List<String> = List(array.length()) { array.getString(it) }

  private fun keys(json: JSONObject): Set<String> = json.keys().asSequence().toSet()

  @Test
  fun retainedBinaryArraysCompareValuesWithoutMaterializingCollections() {
    val floats =
        intArrayOf(
            BinaryProps.ARRAY,
            2,
            4,
            BinaryProps.FLOAT,
            0.5f.toRawBits(),
            BinaryProps.FLOAT,
            (-0.0f).toRawBits(),
        )
    val doubles =
        intArrayOf(
            BinaryProps.ARRAY,
            2,
            6,
            BinaryProps.DOUBLE,
            0x3fe00000,
            0,
            BinaryProps.DOUBLE,
            Int.MIN_VALUE,
            0,
        )
    val a = BinaryProps.readArray(floats, 0)!!
    val b = BinaryProps.readArray(doubles, 0)!!
    assertThat(a == b).isTrue()
    assertThat(a.hashCode()).isEqualTo(b.hashCode())
    doubles[7] = 0
    val different = BinaryProps.readArray(doubles, 0)!!
    assertThat(a == different).isFalse()
    assertThat(b.toArrayList()[1]).isEqualTo(-0.0)
  }

  @Test
  fun retainedTransformArraysCompareNestedValues() {
    fun transform(scale: Float): ReadableArray =
        BinaryProps.readArray(
            intArrayOf(
                BinaryProps.ARRAY,
                2,
                4,
                BinaryProps.INT,
                BinaryPropIds.TransformOperation.SCALE,
                BinaryProps.FLOAT,
                scale.toRawBits(),
            ),
            0,
        )!!
    val initial = transform(2f)
    assertThat(initial == transform(2f)).isTrue()
    assertThat(initial == transform(3f)).isFalse()
  }

  @Test
  fun retainedArraysKeepMapEqualityIndependentOfEntryOrder() {
    val x = intArrayOf(BinaryProps.STRING, 1, 'x'.code, BinaryProps.FLOAT, 2f.toRawBits())
    val y = intArrayOf(BinaryProps.STRING, 1, 'y'.code, BinaryProps.FLOAT, 3f.toRawBits())
    val prefix = intArrayOf(BinaryProps.ARRAY, 1, 13, BinaryProps.MAP, 2, 10)
    val a = BinaryProps.readArray(prefix + x + y, 0)!!
    val b = BinaryProps.readArray(prefix + y + x, 0)!!
    assertThat(a == b).isTrue()
    assertThat(a.hashCode()).isEqualTo(b.hashCode())
  }

  /** Retained struct arrays are maps of their fields, which compare by value. */
  @Test
  fun retainedStructArraysCompareTheirFields() {
    fun shadow(offsetY: Float): ReadableArray =
        BinaryProps.readStructArray(
            intArrayOf(
                BinaryProps.ARRAY,
                1,
                7,
                BinaryProps.STRUCT,
                2,
                4,
                0 shl 8 or BinaryProps.FLOAT,
                1f.toRawBits(),
                1 shl 8 or BinaryProps.FLOAT,
                offsetY.toRawBits(),
            ),
            0,
            ::readBoxShadow,
        )!!
    assertThat(shadow(2f) == shadow(2f)).isTrue()
    assertThat(shadow(2f) == shadow(3f)).isFalse()
    assertThat(shadow(2f).getMap(0)?.toHashMap())
        .isEqualTo(hashMapOf("offsetX" to 1.0, "offsetY" to 2.0))
  }
}
