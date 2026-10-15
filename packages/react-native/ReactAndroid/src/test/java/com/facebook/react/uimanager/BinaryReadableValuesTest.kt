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
import com.facebook.react.bridge.NoSuchKeyException
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableType
import com.facebook.react.bridge.UnexpectedNativeTypeException
import org.assertj.core.api.Assertions.assertThat
import org.assertj.core.api.Assertions.assertThatThrownBy
import org.junit.Test

class BinaryReadableValuesTest {
  private fun ownedBuffer(map: ReadableMap): IntArray =
      BinaryReadableMap::class.java.getDeclaredField("buffer").let {
        it.isAccessible = true
        it.get(map) as IntArray
      }

  private val point =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "x", BinaryValueDescriptor.FLOAT32),
          BinaryStructDescriptor.Field(1, "label", BinaryValueDescriptor.STRING, true),
      )

  private fun readMap(buffer: IntArray, layout: BinaryStructDescriptor): ReadableMap {
    var result: ReadableMap? = null
    BinaryPropReader.forEach(buffer, 0, buffer.size) { _, reader ->
      result = reader.readMap(layout)
    }
    return checkNotNull(result)
  }

  @Test
  fun rootCopiesOnlyItsPropAndChildrenRetainOwnedStorage() {
    val layout =
        BinaryStructDescriptor(
            BinaryStructDescriptor.Field(0, "child", point.value),
            BinaryStructDescriptor.Field(1, "missing", BinaryValueDescriptor.BOOL, true),
            BinaryStructDescriptor.Field(
                2,
                "nullable",
                BinaryValueDescriptor.union(
                    BinaryValueDescriptor.NULL,
                    BinaryValueDescriptor.INT32,
                ),
            ),
        )
    val source =
        intArrayOf(
            512 shl 8 or 11,
            8,
            5,
            5,
            3,
            1f.toBits(),
            2,
            'a'.code,
            'b'.code,
            0,
            9 shl 8 or 3,
            0,
        )
    var map: ReadableMap? = null
    BinaryPropReader.forEach(source, 0, 10) { _, reader -> map = reader.readMap(layout) }
    val root = checkNotNull(map)
    val child = checkNotNull(root.getMap("child"))
    assertThat(ownedBuffer(root).size).isEqualTo(10)
    assertThat(ownedBuffer(child)).isSameAs(ownedBuffer(root))
    val dynamic = child.getDynamic("label")
    val entry = root.entryIterator.next()
    source.fill(0)
    assertThat(child.getDouble("x")).isEqualTo(1.0)
    assertThat(child.getString("label")).isEqualTo("ab")
    assertThat(dynamic.asString()).isEqualTo("ab")
    dynamic.recycle()
    assertThat((entry.value as ReadableMap).getString("label")).isEqualTo("ab")
    assertThat(root.hasKey("missing")).isFalse()
    assertThat(root.hasKey("nullable")).isTrue()
    assertThat(root.isNull("nullable")).isTrue()
    assertThatThrownBy { root.isNull("missing") }.isInstanceOf(NoSuchKeyException::class.java)
    assertThatThrownBy { root.getType("missing") }.isInstanceOf(NoSuchKeyException::class.java)
    assertThatThrownBy { root.getInt("nullable") }
        .isInstanceOf(UnexpectedNativeTypeException::class.java)
    assertThat(root.getString("missing")).isNull()
    assertThat(root.getArray("missing")).isNull()
    assertThat(root.getMap("missing")).isNull()
    assertThatThrownBy { root.getArray("child") }
        .isInstanceOf(UnexpectedNativeTypeException::class.java)
    val plain = root.toHashMap()
    (plain["child"] as MutableMap<*, *>).clear()
    assertThat(child.getString("label")).isEqualTo("ab")
  }

  @Test
  fun typedTaggedArraysRetainNestedCompactChildren() {
    val source = intArrayOf(512 shl 8 or 7, 1, 6, 12, 1, 3, 2, 1, 7f.toBits())
    val element =
        BinaryValueDescriptor.array(
            BinaryStructDescriptor(
                    BinaryStructDescriptor.Field(0, "x", BinaryValueDescriptor.FLOAT32)
                )
                .value
        )
    val root = checkNotNull(BinaryCompactValues.readArray(source, 0, source.size, element))
    val nested = checkNotNull(root.getArray(0))
    val map = checkNotNull(nested.getMap(0))
    assertThat((root as BinaryReadableArray).buffer.size).isEqualTo(source.size)
    assertThat((nested as BinaryReadableArray).buffer).isSameAs(root.buffer)
    assertThat(ownedBuffer(map)).isSameAs(root.buffer)
    source.fill(0)
    assertThat(map.getDouble("x")).isEqualTo(7.0)
  }

  @Test
  fun percentStringsMatchMapRounding() {
    for ((value, expected) in
        listOf(
            25f to "25%",
            0.03125f to "0.0312%",
            -0f to "-0%",
            0.00015f to "0.0002%",
            -0.00001f to "-0%",
            1e20f to "100000002004087734272%",
        )) {
      assertThat(BinaryPercent.format(value)).isEqualTo(expected)
    }
  }

  @Test
  fun checkedArmsAndPercentHaveTheirLogicalTypes() {
    val checked =
        BinaryValueDescriptor.union(
            BinaryValueDescriptor.BOOL,
            BinaryValueDescriptor.enumeration("mixed", "none"),
        )
    val dimension =
        BinaryValueDescriptor.union(BinaryValueDescriptor.FLOAT32, BinaryValueDescriptor.PERCENT)
    val layout =
        BinaryStructDescriptor(
            BinaryStructDescriptor.Field(4, "checked", checked),
            BinaryStructDescriptor.Field(2, "width", dimension),
        )
    val map = readMap(intArrayOf(512 shl 8 or 11, 5, 3, 1, 0, 1, 25f.toBits()), layout)
    assertThat(map.getType("checked")).isEqualTo(ReadableType.String)
    assertThat(map.getString("checked")).isEqualTo("mixed")
    assertThat(map.getString("width")).isEqualTo("25%")
    val expected = JavaOnlyMap.of("checked", "mixed", "width", "25%")
    assertThat(map).isEqualTo(expected)
    assertThat(expected).isEqualTo(map)
    assertThat(map.hashCode()).isEqualTo(expected.hashCode())
    assertThat(HashSet(listOf(map, expected))).hasSize(1)
    val keys = map.keySetIterator()
    assertThat(keys.nextKey()).isEqualTo("checked")
    assertThat(keys.nextKey()).isEqualTo("width")
    assertThatThrownBy { keys.nextKey() }.isInstanceOf(NoSuchElementException::class.java)
    val entries = map.entryIterator
    entries.next()
    entries.next()
    assertThatThrownBy { entries.next() }.isInstanceOf(NoSuchElementException::class.java)
  }

  @Test
  fun taggedArraysCheckBoundsNullAndWrongReferenceTypes() {
    val source = intArrayOf(7, 3, 5, 0, 2, 1, 6, 0)
    val array = checkNotNull(BinaryProps.readArray(source, 0))
    assertThat(array.getInt(1)).isEqualTo(1)
    assertThat(array.getLong(1)).isEqualTo(1L)
    assertThat(array.getString(0)).isNull()
    assertThatThrownBy { array.getInt(0) }.isInstanceOf(UnexpectedNativeTypeException::class.java)
    assertThatThrownBy { array.getMap(1) }.isInstanceOf(UnexpectedNativeTypeException::class.java)
    assertThatThrownBy { array.getArray(1) }.isInstanceOf(UnexpectedNativeTypeException::class.java)
    for (index in listOf(-1, 3)) {
      assertThatThrownBy { array.getType(index) }
          .isInstanceOf(IndexOutOfBoundsException::class.java)
      assertThatThrownBy { array.getDynamic(index) }
          .isInstanceOf(IndexOutOfBoundsException::class.java)
      assertThatThrownBy { array.isNull(index) }.isInstanceOf(IndexOutOfBoundsException::class.java)
    }
    val expected = JavaOnlyArray.of(null, 1.0, "")
    assertThat(array).isEqualTo(expected)
    assertThat(expected).isEqualTo(array)
    assertThat(array.hashCode()).isEqualTo(expected.hashCode())
  }

  @Test
  fun variableStructArraySupportsForwardRepeatedAndBackwardAccess() {
    val fields =
        BinaryStructDescriptor(
            BinaryStructDescriptor.Field(0, "label", BinaryValueDescriptor.STRING)
        )
    val payload = ArrayList<Int>()
    for (i in 0 until 1000) {
      val text = i.toString()
      payload.add(2 + text.length)
      payload.add(1)
      payload.add(text.length)
      for (c in text) payload.add(c.code)
    }
    val source = (listOf(512 shl 8 or 12, 1000, payload.size) + payload).toIntArray()
    val array = checkNotNull(BinaryCompactValues.readArray(source, 0, source.size, fields.value))
    source.fill(0)
    val binary = array as BinaryReadableArray
    var skips = 0
    for (i in 0 until 1000) {
      binary.at(i) { position ->
        skips++
        BinaryBody.skip(binary.buffer, position, fields.value)
      }
      assertThat(array.getMap(i)?.getString("label")).isEqualTo(i.toString())
      assertThat(array.getType(i)).isEqualTo(ReadableType.Map)
    }
    assertThat(skips).isEqualTo(999)
    assertThat(array.getMap(0)?.getString("label")).isEqualTo("0")
    assertThat(array.getMap(999)?.getString("label")).isEqualTo("999")
    val first = array.toArrayList()
    first.clear()
    assertThat(array.size()).isEqualTo(1000)
  }

  @Test
  fun malformedCompactValueCannotReadTheFollowingPropOrCallItsSetter() {
    val malformed = intArrayOf(512 shl 8 or 11, 1, 1, 9 shl 8 or 3, 1f.toBits())
    var applied = false
    assertThatThrownBy {
          BinaryPropReader.forEach(malformed, 0, malformed.size) { _, reader ->
            reader.readMap(point)
            applied = true
          }
        }
        .isInstanceOf(IllegalArgumentException::class.java)
    assertThat(applied).isFalse()
    assertThat(malformed[3]).isEqualTo(9 shl 8 or 3)
  }

  @Test
  fun masksSupportZeroThroughMultipleWordsAndDistinguishEmptyFromNull() {
    for (count in listOf(0, 1, 31, 32, 33, 65)) {
      val layout =
          BinaryStructDescriptor(
              *(0 until count)
                  .map {
                    BinaryStructDescriptor.Field(it, "field$it", BinaryValueDescriptor.INT32, true)
                  }
                  .toTypedArray()
          )
      val masks = IntArray((count + 31) / 32)
      for (i in 0 until count) masks[i / 32] = masks[i / 32] or (1 shl (i % 32))
      val body = masks.toList() + (0 until count).toList()
      val source = (listOf(512 shl 8 or 11, body.size) + body).toIntArray()
      val map = readMap(source, layout)
      assertThat(map.toHashMap()).hasSize(count)
      if (count > 0) assertThat(map.getInt("field${count - 1}")).isEqualTo(count - 1)
      assertThat(map.hasKey("unknown")).isFalse()
      if (count % 32 != 0) {
        source[1 + masks.size] = source[1 + masks.size] or (1 shl (count % 32))
        assertThatThrownBy { readMap(source, layout) }
            .isInstanceOf(IllegalArgumentException::class.java)
      }
    }
    assertThat(BinaryCompactValues.readMap(intArrayOf(0), 0, 1, BinaryStructDescriptor())).isNull()
    assertThat(readMap(intArrayOf(11, 0), BinaryStructDescriptor()).toHashMap()).isEmpty()
  }

  @Test
  fun descriptorArrayCountDoesNotBecomeAPropHeader() {
    val count = BinaryPropIds.View.TRANSFORM shl 8 or BinaryProps.ARRAY
    val source = intArrayOf(count, 0)
    BinaryBody.validateArray(source, 0, source.size, BinaryValueDescriptor.NULL)
    val array = BinaryReadableArray(source, 0, BinaryValueDescriptor.NULL)
    assertThat(BinaryProps.isTransformRecord(array)).isFalse()
    assertThatThrownBy {
          BinaryCompactValues.readArray(intArrayOf(12, count, 0), 0, 3, BinaryValueDescriptor.NULL)
        }
        .isInstanceOf(IllegalArgumentException::class.java)
  }
}
