/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.common.mapbuffer

import com.facebook.react.common.annotations.UnstableReactNativeAPI
import java.nio.ByteBuffer
import java.nio.ByteOrder
import javax.annotation.concurrent.NotThreadSafe

/**
 * Lightweight, non-[com.facebook.jni.HybridData] [MapBuffer] view over a [ByteBuffer] whose backing
 * storage is kept alive by the caller for the duration of a synchronous call (such as text
 * measurement or layout preparation). Unlike [ReadableMapBuffer], neither the root view nor nested
 * map sub-views register JNI destructors or duplicate the underlying [ByteBuffer].
 */
@UnstableReactNativeAPI
@NotThreadSafe
public class ByteBufferMapBuffer
private constructor(
    private val buffer: ByteBuffer,
    private val offsetToMapBuffer: Int,
) : MapBuffer {

  override val count: Int

  private val offsetForDynamicData: Int

  init {
    if (buffer.order() !== ByteOrder.LITTLE_ENDIAN) {
      buffer.order(ByteOrder.LITTLE_ENDIAN)
    }
    count = buffer.getShort(offsetToMapBuffer).toInt() and 0xFFFF
    offsetForDynamicData = offsetToMapBuffer + HEADER_SIZE + BUCKET_SIZE * count
  }

  private fun getBucketIndexForKey(intKey: Int): Int {
    if (intKey < 0 || intKey > 0xFFFF) {
      return -1
    }
    var lo = 0
    var hi = count - 1
    while (lo <= hi) {
      val mid = (lo + hi) ushr 1
      val midVal = buffer.getShort(getKeyOffsetForBucketIndex(mid)).toInt() and 0xFFFF
      when {
        midVal < intKey -> lo = mid + 1
        midVal > intKey -> hi = mid - 1
        else -> return mid
      }
    }
    return -1
  }

  private fun readDataType(bucketIndex: Int): MapBuffer.DataType {
    val value =
        buffer.getShort(getKeyOffsetForBucketIndex(bucketIndex) + TYPE_OFFSET).toInt() and 0xFFFF
    return DATA_TYPES[value]
  }

  private fun getTypedValueOffsetForKey(key: Int, expected: MapBuffer.DataType): Int {
    val bucketIndex = getBucketIndexForKey(key)
    require(bucketIndex != -1) { "Key not found: $key" }
    val dataType = readDataType(bucketIndex)
    check(dataType === expected) { "Expected $expected for key: $key, found $dataType instead." }
    return getKeyOffsetForBucketIndex(bucketIndex) + VALUE_OFFSET
  }

  private fun readStringValue(bufferPosition: Int): String {
    val offset = offsetForDynamicData + buffer.getInt(bufferPosition)
    val sizeOfString = buffer.getInt(bufferPosition + Int.SIZE_BYTES)
    val result = ByteArray(sizeOfString)
    if (buffer.hasArray()) {
      System.arraycopy(buffer.array(), buffer.arrayOffset() + offset, result, 0, sizeOfString)
    } else {
      buffer.position(offset)
      buffer.get(result, 0, sizeOfString)
    }
    return String(result, Charsets.UTF_8)
  }

  private fun readMapBufferValue(position: Int): MapBuffer {
    val offset = offsetForDynamicData + buffer.getInt(position)
    return ByteBufferMapBuffer(buffer, offset)
  }

  private fun readMapBufferListValue(position: Int): List<MapBuffer> {
    val result = ArrayList<MapBuffer>()
    val offset = offsetForDynamicData + buffer.getInt(position)
    val sizeMapBufferList = buffer.getInt(position + Int.SIZE_BYTES)
    var curLen = 0
    while (curLen < sizeMapBufferList) {
      val sizeMapBuffer = buffer.getInt(offset + curLen)
      curLen += Int.SIZE_BYTES
      result.add(ByteBufferMapBuffer(buffer, offset + curLen))
      curLen += sizeMapBuffer
    }
    return result
  }

  private fun readIntBufferValue(bufferPosition: Int): IntArray {
    val offset = offsetForDynamicData + buffer.getInt(bufferPosition)
    val byteLength = buffer.getInt(bufferPosition + Int.SIZE_BYTES)
    val length = byteLength / Int.SIZE_BYTES
    val result = IntArray(length)
    buffer
        .duplicate()
        .order(ByteOrder.LITTLE_ENDIAN)
        .apply { position(offset) }
        .asIntBuffer()
        .get(result)
    return result
  }

  private fun readDoubleBufferValue(bufferPosition: Int): DoubleArray {
    val offset = offsetForDynamicData + buffer.getInt(bufferPosition)
    val byteLength = buffer.getInt(bufferPosition + Int.SIZE_BYTES)
    val length = byteLength / Double.SIZE_BYTES
    val result = DoubleArray(length)
    buffer
        .duplicate()
        .order(ByteOrder.LITTLE_ENDIAN)
        .apply { position(offset) }
        .asDoubleBuffer()
        .get(result)
    return result
  }

  private fun getKeyOffsetForBucketIndex(bucketIndex: Int): Int =
      offsetToMapBuffer + HEADER_SIZE + BUCKET_SIZE * bucketIndex

  override fun contains(key: Int): Boolean = getBucketIndexForKey(key) != -1

  override fun getKeyOffset(key: Int): Int = getBucketIndexForKey(key)

  override fun entryAt(offset: Int): MapBuffer.Entry = Entry(getKeyOffsetForBucketIndex(offset))

  override fun getType(key: Int): MapBuffer.DataType {
    val bucketIndex = getBucketIndexForKey(key)
    require(bucketIndex != -1) { "Key not found: $key" }
    return readDataType(bucketIndex)
  }

  override fun getInt(key: Int): Int =
      buffer.getInt(getTypedValueOffsetForKey(key, MapBuffer.DataType.INT))

  override fun getLong(key: Int): Long =
      buffer.getLong(getTypedValueOffsetForKey(key, MapBuffer.DataType.LONG))

  override fun getDouble(key: Int): Double =
      buffer.getDouble(getTypedValueOffsetForKey(key, MapBuffer.DataType.DOUBLE))

  override fun getString(key: Int): String =
      readStringValue(getTypedValueOffsetForKey(key, MapBuffer.DataType.STRING))

  override fun getBoolean(key: Int): Boolean =
      buffer.getInt(getTypedValueOffsetForKey(key, MapBuffer.DataType.BOOL)) == 1

  override fun getMapBuffer(key: Int): MapBuffer =
      readMapBufferValue(getTypedValueOffsetForKey(key, MapBuffer.DataType.MAP))

  override fun getMapBufferList(key: Int): List<MapBuffer> =
      readMapBufferListValue(getTypedValueOffsetForKey(key, MapBuffer.DataType.MAP_BUFFER_LIST))

  override fun getIntBuffer(key: Int): IntArray =
      readIntBufferValue(getTypedValueOffsetForKey(key, MapBuffer.DataType.INT_BUFFER))

  override fun getDoubleBuffer(key: Int): DoubleArray =
      readDoubleBufferValue(getTypedValueOffsetForKey(key, MapBuffer.DataType.DOUBLE_BUFFER))

  override fun iterator(): Iterator<MapBuffer.Entry> =
      object : Iterator<MapBuffer.Entry> {
        var current = 0
        val last = count - 1

        override fun hasNext(): Boolean = current <= last

        override fun next(): MapBuffer.Entry = Entry(getKeyOffsetForBucketIndex(current++))
      }

  private inner class Entry(private val bucketOffset: Int) : MapBuffer.Entry {
    private fun assertType(expected: MapBuffer.DataType) {
      val dataType = type
      check(expected === dataType) { "Expected $expected for key: $key found $dataType instead." }
    }

    override val key: Int
      get() = buffer.getShort(bucketOffset).toInt() and 0xFFFF

    override val type: MapBuffer.DataType
      get() = DATA_TYPES[buffer.getShort(bucketOffset + TYPE_OFFSET).toInt() and 0xFFFF]

    override val doubleValue: Double
      get() {
        assertType(MapBuffer.DataType.DOUBLE)
        return buffer.getDouble(bucketOffset + VALUE_OFFSET)
      }

    override val intValue: Int
      get() {
        assertType(MapBuffer.DataType.INT)
        return buffer.getInt(bucketOffset + VALUE_OFFSET)
      }

    override val longValue: Long
      get() {
        assertType(MapBuffer.DataType.LONG)
        return buffer.getLong(bucketOffset + VALUE_OFFSET)
      }

    override val booleanValue: Boolean
      get() {
        assertType(MapBuffer.DataType.BOOL)
        return buffer.getInt(bucketOffset + VALUE_OFFSET) == 1
      }

    override val stringValue: String
      get() {
        assertType(MapBuffer.DataType.STRING)
        return readStringValue(bucketOffset + VALUE_OFFSET)
      }

    override val mapBufferValue: MapBuffer
      get() {
        assertType(MapBuffer.DataType.MAP)
        return readMapBufferValue(bucketOffset + VALUE_OFFSET)
      }

    override val intBufferValue: IntArray
      get() {
        assertType(MapBuffer.DataType.INT_BUFFER)
        return readIntBufferValue(bucketOffset + VALUE_OFFSET)
      }

    override val doubleBufferValue: DoubleArray
      get() {
        assertType(MapBuffer.DataType.DOUBLE_BUFFER)
        return readDoubleBufferValue(bucketOffset + VALUE_OFFSET)
      }

    override val mapBufferListValue: List<MapBuffer>
      get() {
        assertType(MapBuffer.DataType.MAP_BUFFER_LIST)
        return readMapBufferListValue(bucketOffset + VALUE_OFFSET)
      }
  }

  @UnstableReactNativeAPI
  public companion object {
    private const val HEADER_SIZE = 2
    private const val BUCKET_SIZE = 12
    private const val TYPE_OFFSET = 2
    private const val VALUE_OFFSET = 4
    private val DATA_TYPES = MapBuffer.DataType.values()

    /**
     * Wraps a caller-owned [ByteBuffer] containing serialized [MapBuffer] bytes without allocating
     * a JNI [com.facebook.jni.HybridClassBase] destructor. The caller must keep [buffer]'s backing
     * memory valid for the lifetime of the returned [MapBuffer] and any nested sub-views.
     */
    @JvmStatic public fun wrap(buffer: ByteBuffer): MapBuffer = ByteBufferMapBuffer(buffer, 0)
  }
}
