/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import com.facebook.react.common.mapbuffer.MapBuffer
import com.facebook.react.common.mapbuffer.ReadableMapBuffer
import org.mockito.AdditionalAnswers.delegatesTo
import org.mockito.Mockito.doReturn
import org.mockito.Mockito.mock

/**
 * A [ReadableMapBuffer] that reads [buffer], for code that takes one. A real one needs native code.
 */
internal fun readable(buffer: MapBuffer): ReadableMapBuffer {
  val result = mock(ReadableMapBuffer::class.java, delegatesTo<Any>(buffer))
  for (entry in buffer) {
    if (entry.type == MapBuffer.DataType.MAP) {
      doReturn(readable(entry.mapBufferValue)).`when`(result).getMapBuffer(entry.key)
    }
  }
  return result
}
