/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.common.mapbuffer

import com.facebook.jni.HybridClassBase
import com.facebook.proguard.annotations.DoNotStrip
import com.facebook.react.common.annotations.StableReactNativeAPI
import java.nio.ByteBuffer
import javax.annotation.concurrent.NotThreadSafe

/**
 * Read-only implementation of the [MapBuffer], imported from C++ environment. Use
 * `<react/common/mapbuffer/JReadableMapBuffer.h>` to create it.
 *
 * See [MapBuffer] documentation for more details.
 */
@StableReactNativeAPI
@NotThreadSafe
@DoNotStrip
public class ReadableMapBuffer
private constructor(
    // Byte data of the mapBuffer
    private val buffer: ByteBuffer,
    // Keeps the root ReadableMapBuffer (which owns the native JReadableMapBuffer) reachable
    // from nested clones created via getMapBuffer / getMapBufferList.
    @Suppress("unused") private val owner: ReadableMapBuffer?,
    private val delegate: ByteBufferMapBuffer,
) : HybridClassBase(), MapBuffer by delegate {

  @DoNotStrip
  private constructor(
      buffer: ByteBuffer,
      offsetToMapBuffer: Int,
  ) : this(buffer, null, ByteBufferMapBuffer(buffer, offsetToMapBuffer, null, null))

  init {
    delegate.owner = owner ?: this
    delegate.nestedFactory = ::cloneWithOffset
  }

  private fun rootOwner(): ReadableMapBuffer = owner ?: this

  private fun cloneWithOffset(offset: Int): ReadableMapBuffer {
    val duplicated = buffer.duplicate().apply { position(offset) }
    val root = rootOwner()
    return ReadableMapBuffer(
        duplicated,
        root,
        ByteBufferMapBuffer(duplicated, offset, null, root),
    )
  }

  override fun getMapBuffer(key: Int): ReadableMapBuffer =
      cloneWithOffset(delegate.getMapBufferOffset(key))

  override fun getMapBufferList(key: Int): List<ReadableMapBuffer> =
      delegate.mapBufferList(key, ::cloneWithOffset)

  override fun hashCode(): Int {
    buffer.rewind()
    return buffer.hashCode()
  }

  override fun equals(other: Any?): Boolean {
    if (other !is ReadableMapBuffer) {
      return false
    }
    val thisByteBuffer = buffer
    val otherByteBuffer = other.buffer
    if (thisByteBuffer === otherByteBuffer) {
      return true
    }
    thisByteBuffer.rewind()
    otherByteBuffer.rewind()
    return thisByteBuffer == otherByteBuffer
  }

  override fun toString(): String = delegate.toString()

  public companion object
}
