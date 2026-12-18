/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.common.mapbuffer

import java.nio.ByteBuffer
import java.nio.ByteOrder
import org.assertj.core.api.Assertions.assertThat
import org.assertj.core.api.Assertions.assertThatThrownBy
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)
class ByteBufferMapBufferTest {

  private fun buildMapBufferBytes(
      entries: List<Triple<Int, MapBuffer.DataType, Any>>,
  ): ByteArray {
    val sorted = entries.sortedBy { it.first }
    val headerAndBucketsSize = 2 + 12 * sorted.size
    val dynamicChunks = ArrayList<ByteArray>()
    var dynamicSize = 0
    val bucketSpecs = ArrayList<Triple<Int, Int, Long>>()

    for ((key, type, value) in sorted) {
      when (type) {
        MapBuffer.DataType.BOOL -> {
          val v = if (value as Boolean) 1L else 0L
          bucketSpecs.add(Triple(key, type.ordinal, v))
        }
        MapBuffer.DataType.INT -> {
          bucketSpecs.add(Triple(key, type.ordinal, (value as Int).toLong() and 0xFFFFFFFFL))
        }
        MapBuffer.DataType.LONG -> {
          bucketSpecs.add(Triple(key, type.ordinal, value as Long))
        }
        MapBuffer.DataType.DOUBLE -> {
          bucketSpecs.add(
              Triple(key, type.ordinal, java.lang.Double.doubleToRawLongBits(value as Double)),
          )
        }
        MapBuffer.DataType.STRING -> {
          val bytes = (value as String).toByteArray(Charsets.UTF_8)
          val offset = dynamicSize
          dynamicChunks.add(bytes)
          dynamicSize += bytes.size
          val packed = (offset.toLong() and 0xFFFFFFFFL) or (bytes.size.toLong() shl 32)
          bucketSpecs.add(Triple(key, type.ordinal, packed))
        }
        MapBuffer.DataType.MAP -> {
          val bytes = value as ByteArray
          val offset = dynamicSize
          dynamicChunks.add(bytes)
          dynamicSize += bytes.size
          val packed = (offset.toLong() and 0xFFFFFFFFL) or (bytes.size.toLong() shl 32)
          bucketSpecs.add(Triple(key, type.ordinal, packed))
        }
        else -> error("Unsupported test type: $type")
      }
    }

    val buf = ByteBuffer.allocate(headerAndBucketsSize + dynamicSize).order(ByteOrder.LITTLE_ENDIAN)
    buf.putShort(sorted.size.toShort())
    for ((key, typeOrd, rawVal) in bucketSpecs) {
      buf.putShort(key.toShort())
      buf.putShort(typeOrd.toShort())
      buf.putLong(rawVal)
    }
    for (chunk in dynamicChunks) {
      buf.put(chunk)
    }
    return buf.array()
  }

  @Test
  fun wrapByteBuffer_readsPrimitivesStringsAndNestedMaps() {
    val nested =
        buildMapBufferBytes(
            listOf(
                Triple(0, MapBuffer.DataType.STRING, "hello utf8 ✓"),
                Triple(5, MapBuffer.DataType.INT, 42),
            ),
        )
    val rootBytes =
        buildMapBufferBytes(
            listOf(
                Triple(0, MapBuffer.DataType.BOOL, true),
                Triple(1, MapBuffer.DataType.INT, -17),
                Triple(2, MapBuffer.DataType.LONG, 1234567890123L),
                Triple(3, MapBuffer.DataType.DOUBLE, 3.25),
                Triple(4, MapBuffer.DataType.STRING, "root-text"),
                Triple(10, MapBuffer.DataType.MAP, nested),
            ),
        )

    // Test both heap and direct ByteBuffers (native path uses DirectByteBuffer).
    val direct =
        ByteBuffer.allocateDirect(rootBytes.size).apply {
          put(rootBytes)
          rewind()
        }
    for (bb in listOf(ByteBuffer.wrap(rootBytes), direct)) {
      ByteBufferMapBuffer.wrap(bb).use { map ->
        assertThat(map.count).isEqualTo(6)
        assertThat(map.contains(0)).isTrue()
        assertThat(map.contains(99)).isFalse()
        assertThat(map.getKeyOffset(99)).isEqualTo(-1)

        assertThat(map.getBoolean(0)).isTrue()
        assertThat(map.getInt(1)).isEqualTo(-17)
        assertThat(map.getLong(2)).isEqualTo(1234567890123L)
        assertThat(map.getDouble(3)).isEqualTo(3.25)
        assertThat(map.getString(4)).isEqualTo("root-text")

        val childOffset = map.getKeyOffset(10)
        assertThat(childOffset).isGreaterThanOrEqualTo(0)
        val child = map.entryAt(childOffset).mapBufferValue
        assertThat(child.count).isEqualTo(2)
        assertThat(child.getString(0)).isEqualTo("hello utf8 ✓")
        assertThat(child.getInt(5)).isEqualTo(42)

        val keys = map.map { it.key }
        assertThat(keys).containsExactly(0, 1, 2, 3, 4, 10)
      }
    }
  }

  @Test
  fun close_invalidatesRootNestedViewsAndEntries() {
    val nested = buildMapBufferBytes(listOf(Triple(0, MapBuffer.DataType.STRING, "nested")))
    val rootBytes =
        buildMapBufferBytes(
            listOf(
                Triple(1, MapBuffer.DataType.INT, 7),
                Triple(2, MapBuffer.DataType.MAP, nested),
            ),
        )

    val map = ByteBufferMapBuffer.wrap(ByteBuffer.wrap(rootBytes))
    val child = map.getMapBuffer(2)
    val entry = map.entryAt(0)
    val iterator = map.iterator()
    assertThat(entry.intValue).isEqualTo(7)
    assertThat(child.getString(0)).isEqualTo("nested")
    assertThat(iterator.hasNext()).isTrue()

    map.close()

    assertThatThrownBy { error("Unexpected: ${map.count}") }
        .isInstanceOf(IllegalStateException::class.java)
    assertThatThrownBy { error("Unexpected: ${map.getInt(1)}") }
        .isInstanceOf(IllegalStateException::class.java)
    assertThatThrownBy {
          val text: String = map.toString()
          error("Unexpected: $text")
        }
        .isInstanceOf(IllegalStateException::class.java)
    assertThatThrownBy { error("Unexpected: ${child.getString(0)}") }
        .isInstanceOf(IllegalStateException::class.java)
    assertThatThrownBy { error("Unexpected: ${entry.key}") }
        .isInstanceOf(IllegalStateException::class.java)
    assertThatThrownBy { error("Unexpected: ${entry.type}") }
        .isInstanceOf(IllegalStateException::class.java)
    assertThatThrownBy { error("Unexpected: ${entry.intValue}") }
        .isInstanceOf(IllegalStateException::class.java)
    assertThatThrownBy {
          val hasNext: Boolean = iterator.hasNext()
          error("Unexpected: $hasNext")
        }
        .isInstanceOf(IllegalStateException::class.java)
    assertThatThrownBy {
          val nextEntry: MapBuffer.Entry = iterator.next()
          error("Unexpected: $nextEntry")
        }
        .isInstanceOf(IllegalStateException::class.java)
  }

  @Test
  fun nestedFactory_preservesCustomNestedMapTypesThroughEntriesAndIterator() {
    val nested = buildMapBufferBytes(listOf(Triple(0, MapBuffer.DataType.STRING, "child")))
    val rootBytes = buildMapBufferBytes(listOf(Triple(2, MapBuffer.DataType.MAP, nested)))
    val createdOffsets = ArrayList<Int>()
    val buf = ByteBuffer.wrap(rootBytes)
    val delegate =
        ByteBufferMapBuffer(buf, 0, null, null) { offset ->
          createdOffsets.add(offset)
          ByteBufferMapBuffer(buf, offset, null, null)
        }

    assertThat(delegate.entryAt(0).mapBufferValue.getString(0)).isEqualTo("child")
    assertThat(delegate.iterator().next().mapBufferValue.getString(0)).isEqualTo("child")
    assertThat(delegate.toString()).isEqualTo("{2={0=\"child\"}}")
    assertThat(createdOffsets).hasSize(3)
  }
}
