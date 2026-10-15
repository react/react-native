/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.views.image.readImageProp
import com.facebook.react.views.scroll.readScrollViewProp
import com.facebook.react.views.text.readParagraphProp
import org.assertj.core.api.Assertions.assertThat
import org.json.JSONArray
import org.json.JSONObject
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)
class BinaryCompactFixtureTest {
  @Test
  fun sharedCppFixturesHaveTheSameJavaValues() {
    val fixtures =
        JSONArray(checkNotNull(javaClass.getResource("binary-props-compact.json")).readText())
    val pointLabel =
        BinaryStructDescriptor(
                BinaryStructDescriptor.Field(0, "x", BinaryValueDescriptor.FLOAT32),
                BinaryStructDescriptor.Field(1, "label", BinaryValueDescriptor.STRING, true),
            )
            .value
    val doublePrefix =
        BinaryStructDescriptor(
                BinaryStructDescriptor.Field(0, "d", BinaryValueDescriptor.FLOAT64, true),
                BinaryStructDescriptor.Field(1, "i", BinaryValueDescriptor.INT32, true),
                BinaryStructDescriptor.Field(2, "after", BinaryValueDescriptor.STRING, true),
                BinaryStructDescriptor.Field(3, "tail", BinaryValueDescriptor.INT32, true),
            )
            .value
    val nullableEmpty =
        BinaryValueDescriptor.array(
            BinaryValueDescriptor.union(BinaryValueDescriptor.NULL, BinaryStructDescriptor().value)
        )
    val mixed =
        BinaryStructDescriptor(
                BinaryStructDescriptor.Field(0, "value", BinaryValueDescriptor.MIXED)
            )
            .value
    for (i in 0 until fixtures.length()) {
      val fixture = fixtures.getJSONObject(i)
      val layout =
          when (fixture.getString("layout")) {
            "hitSlop" -> ViewBinaryStructs.edgeInsetsLayout.value
            "accessibilityState" -> ViewBinaryStructs.accessibilityStateValue
            "backgroundImage" -> ViewBinaryStructs.backgroundImagesValue
            "accessibilityActions" -> ViewBinaryStructs.accessibilityActionsValue
            "pointLabel" -> pointLabel
            "doublePrefix" -> doublePrefix
            "nullableEmptyStructs" -> nullableEmpty
            "mixed" -> mixed
            "dimension" ->
                BinaryStructDescriptor(
                        BinaryStructDescriptor.Field(
                            0,
                            "width",
                            BinaryValueDescriptor.union(
                                BinaryValueDescriptor.FLOAT32,
                                BinaryValueDescriptor.PERCENT,
                            ),
                        )
                    )
                    .value
            "point" -> CoreBinaryStructs.pointLayout.value
            "size" -> CoreBinaryStructs.sizeLayout.value
            "maintainVisible" -> CoreBinaryStructs.maintainVisibleContentPositionLayout.value
            "imageSource" -> CoreBinaryStructs.imageSourceLayout.value
            "wide" ->
                BinaryStructDescriptor(
                        *(0 until fixture.getInt("fieldCount"))
                            .map {
                              BinaryStructDescriptor.Field(
                                  it,
                                  "f$it",
                                  BinaryValueDescriptor.INT32,
                                  true,
                              )
                            }
                            .toTypedArray()
                    )
                    .value
            else -> error(fixture.toString())
          }
      val words = fixture.getJSONArray("ints")
      val source = IntArray(words.length()) { words.getInt(it) }
      val value =
          when (layout.kind) {
            BinaryValueDescriptor.Kind.STRUCT ->
                BinaryCompactValues.readMap(source, 0, source.size, checkNotNull(layout.structure))
            BinaryValueDescriptor.Kind.ARRAY ->
                BinaryCompactValues.readArray(source, 0, source.size, checkNotNull(layout.element))
            else -> error("Expected compact container")
          }
      assertThat(plain(value))
          .describedAs(fixture.getString("name"))
          .isEqualTo(plain(fixture.get("value")))
      if (source[0] ushr 8 < 512) {
        assertThat(plain(readViewProp(source, 0)))
            .describedAs(fixture.getString("name") + " fallback")
            .isEqualTo(plain(value))
      }
      val fallback =
          when (fixture.optString("component")) {
            "Image" -> readImageProp(source, 0)
            "Paragraph" -> readParagraphProp(source, 0)
            "ScrollView" -> readScrollViewProp(source, 0)
            else -> null
          }
      if (fallback != null) assertThat(plain(fallback)).isEqualTo(plain(value))
      source.fill(0)
      assertThat(plain(value))
          .describedAs(fixture.getString("name") + " retained")
          .isEqualTo(plain(fixture.get("value")))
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
