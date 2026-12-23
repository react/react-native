/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.common.mapbuffer

import com.facebook.proguard.annotations.DoNotStrip
import java.lang.StringBuilder
import java.nio.ByteBuffer
import java.nio.ByteOrder
import javax.annotation.concurrent.NotThreadSafe

/**
 * Lightweight, non-[com.facebook.jni.HybridData] [MapBuffer] reader over a [ByteBuffer].
 *
 * Used both as the shared binary reader backing [ReadableMapBuffer] (where [owner] keeps the owning
 * [ReadableMapBuffer] reachable and [lifetime] is `null`) and directly from C++ via
 * `JReadableMapBuffer::ScopedMapBuffer` for synchronous JNI calls backed by caller-owned native
 * memory.
 *
 * Instances created via [wrap] carry a shared [BorrowedLifetime] propagated to every nested
 * [MapBuffer] sub-view and [MapBuffer.Entry]. The C++ `ScopedMapBuffer` RAII guard unconditionally
 * invokes [close] before releasing the backing native buffer; any subsequent read on the root view,
 * a nested sub-view, or an entry throws [IllegalStateException].
 */
@NotThreadSafe
@DoNotStrip
internal class ByteBufferMapBuffer
internal constructor(
    private val buffer: ByteBuffer,
    private val offsetToMapBuffer: Int,
    private val lifetime: BorrowedLifetime?,
    // Keeps the owning HybridClassBase (if any) strongly reachable from nested views without
    // allocating a HybridData destructor per sub-view.
    @Suppress("unused") internal var owner: Any?,
    // Optional factory used by ReadableMapBuffer so Entry/iterator-derived nested maps preserve
    // its ReadableMapBuffer runtime type and byte-content equals/hashCode semantics.
    internal var nestedFactory: ((Int) -> MapBuffer)? = null,
) : MapBuffer, AutoCloseable {

  internal class BorrowedLifetime {
    @Volatile var valid: Boolean = true

    fun invalidate() {
      valid = false
    }
  }

  private val entryCount: Int

  private val offsetForDynamicData: Int

  init {
    if (buffer.order() !== ByteOrder.LITTLE_ENDIAN) {
      buffer.order(ByteOrder.LITTLE_ENDIAN)
    }
    entryCount = buffer.getShort(offsetToMapBuffer).toInt() and 0xFFFF
    offsetForDynamicData = offsetToMapBuffer + HEADER_SIZE + BUCKET_SIZE * entryCount
  }

  private fun checkValid() {
    if (lifetime != null && !lifetime.valid) {
      throw IllegalStateException(
          "Borrowed ByteBufferMapBuffer has been closed and its backing memory is no longer valid"
      )
    }
  }

  override val count: Int
    get() {
      checkValid()
      return entryCount
    }

  @DoNotStrip
  override fun close() {
    lifetime?.invalidate()
  }

  private fun getBucketIndexForKey(intKey: Int): Int {
    checkValid()
    if (intKey < 0 || intKey > 0xFFFF) {
      return -1
    }
    var lo = 0
    var hi = entryCount - 1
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
    checkValid()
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

  internal fun getMapBufferOffset(key: Int): Int {
    val position = getTypedValueOffsetForKey(key, MapBuffer.DataType.MAP)
    return offsetForDynamicData + buffer.getInt(position)
  }

  internal inline fun <T> mapBufferList(key: Int, factory: (Int) -> T): List<T> {
    val position = getTypedValueOffsetForKey(key, MapBuffer.DataType.MAP_BUFFER_LIST)
    return readMapBufferListValues(position, factory)
  }

  private fun createNested(offset: Int): MapBuffer =
      nestedFactory?.invoke(offset) ?: ByteBufferMapBuffer(buffer, offset, lifetime, owner)

  private fun readMapBufferValue(position: Int): MapBuffer {
    checkValid()
    val offset = offsetForDynamicData + buffer.getInt(position)
    return createNested(offset)
  }

  private inline fun <T> readMapBufferListValues(position: Int, factory: (Int) -> T): List<T> {
    checkValid()
    val result = ArrayList<T>()
    val offset = offsetForDynamicData + buffer.getInt(position)
    val sizeMapBufferList = buffer.getInt(position + Int.SIZE_BYTES)
    var curLen = 0
    while (curLen < sizeMapBufferList) {
      val sizeMapBuffer = buffer.getInt(offset + curLen)
      curLen += Int.SIZE_BYTES
      result.add(factory(offset + curLen))
      curLen += sizeMapBuffer
    }
    return result
  }

  private fun readIntBufferValue(bufferPosition: Int): IntArray {
    checkValid()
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
    checkValid()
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

  override fun entryAt(offset: Int): MapBuffer.Entry {
    checkValid()
    return Entry(getKeyOffsetForBucketIndex(offset))
  }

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
      readMapBufferListValues(
          getTypedValueOffsetForKey(key, MapBuffer.DataType.MAP_BUFFER_LIST),
          ::createNested,
      )

  override fun getIntBuffer(key: Int): IntArray =
      readIntBufferValue(getTypedValueOffsetForKey(key, MapBuffer.DataType.INT_BUFFER))

  override fun getDoubleBuffer(key: Int): DoubleArray =
      readDoubleBufferValue(getTypedValueOffsetForKey(key, MapBuffer.DataType.DOUBLE_BUFFER))

  override fun toString(): String {
    checkValid()
    val builder = StringBuilder("{")
    joinTo(builder) { entry ->
      StringBuilder().apply {
        append(entry.key)
        append('=')
        when (entry.type) {
          MapBuffer.DataType.BOOL -> append(entry.booleanValue)
          MapBuffer.DataType.INT -> append(entry.intValue)
          MapBuffer.DataType.LONG -> append(entry.longValue)
          MapBuffer.DataType.DOUBLE -> append(entry.doubleValue)
          MapBuffer.DataType.STRING -> {
            append('"')
            append(entry.stringValue)
            append('"')
          }
          MapBuffer.DataType.MAP -> append(entry.mapBufferValue.toString())
          MapBuffer.DataType.INT_BUFFER -> append(entry.intBufferValue.contentToString())
          MapBuffer.DataType.DOUBLE_BUFFER -> append(entry.doubleBufferValue.contentToString())
          MapBuffer.DataType.MAP_BUFFER_LIST -> append(entry.mapBufferListValue.toString())
        }
      }
    }
    builder.append('}')
    return builder.toString()
  }

  override fun iterator(): Iterator<MapBuffer.Entry> {
    checkValid()
    return object : Iterator<MapBuffer.Entry> {
      var current = 0
      val last = entryCount - 1

      override fun hasNext(): Boolean {
        checkValid()
        return current <= last
      }

      override fun next(): MapBuffer.Entry {
        checkValid()
        return Entry(getKeyOffsetForBucketIndex(current++))
      }
    }
  }

  private inner class Entry(private val bucketOffset: Int) : MapBuffer.Entry {
    private fun assertType(expected: MapBuffer.DataType) {
      val dataType = type
      check(expected === dataType) { "Expected $expected for key: $key found $dataType instead." }
    }

    override val key: Int
      get() {
        checkValid()
        return buffer.getShort(bucketOffset).toInt() and 0xFFFF
      }

    override val type: MapBuffer.DataType
      get() {
        checkValid()
        return DATA_TYPES[buffer.getShort(bucketOffset + TYPE_OFFSET).toInt() and 0xFFFF]
      }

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
        return readMapBufferListValues(bucketOffset + VALUE_OFFSET, ::createNested)
      }
  }

  @DoNotStrip
  internal companion object {
    private const val HEADER_SIZE = 2
    private const val BUCKET_SIZE = 12
    private const val TYPE_OFFSET = 2
    private const val VALUE_OFFSET = 4
    private val DATA_TYPES = MapBuffer.DataType.values()

    /**
     * Wraps a caller-owned [ByteBuffer] containing serialized [MapBuffer] bytes without allocating
     * a JNI [com.facebook.jni.HybridClassBase] destructor. Invoked only by C++
     * `JReadableMapBuffer::ScopedMapBuffer` (and unit tests), which guarantees [close] runs before
     * the backing native memory is released.
     */
    @DoNotStrip
    @JvmStatic
    @JvmName("wrap")
    internal fun wrap(buffer: ByteBuffer): ByteBufferMapBuffer =
        ByteBufferMapBuffer(buffer, 0, BorrowedLifetime(), null)
  }
}
