/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import androidx.collection.MutableLongObjectMap

/**
 * Primitive [Long]-keyed map storing [PreparedLayout] instances on the Java heap while C++
 * `PreparedTextLayout` handles reference them, avoiding JNI global references and key boxing.
 */
internal class PreparedLayoutCache(initialCapacity: Int = DEFAULT_INITIAL_CAPACITY) {
  private var entries: MutableLongObjectMap<PreparedLayout> = MutableLongObjectMap(initialCapacity)
  private var closed: Boolean = false

  @Synchronized
  fun put(cacheId: Long, layout: PreparedLayout) {
    if (closed || cacheId == EMPTY_KEY) {
      return
    }
    entries[cacheId] = layout
  }

  @Synchronized
  fun get(cacheId: Long): PreparedLayout? {
    if (cacheId == EMPTY_KEY) {
      return null
    }
    return entries[cacheId]
  }

  fun getWithReactTags(
      cacheId: Long,
      reactTags: IntArray?,
      evictIds: LongArray? = null,
  ): PreparedLayout? {
    val preparedLayout =
        synchronized(this) {
          if (evictIds != null && entries.isNotEmpty()) {
            for (evictId in evictIds) {
              if (evictId != EMPTY_KEY) {
                entries.remove(evictId)
              }
            }
          }
          if (cacheId == EMPTY_KEY) null else entries[cacheId]
        } ?: return null
    return if (reactTags != null) preparedLayout.withReactTags(reactTags) else preparedLayout
  }

  @Synchronized
  fun removeAll(cacheIds: LongArray?) {
    if (cacheIds == null || entries.isEmpty()) {
      return
    }
    for (cacheId in cacheIds) {
      if (cacheId != EMPTY_KEY) {
        entries.remove(cacheId)
      }
    }
  }

  @Synchronized
  fun close() {
    closed = true
    entries = EMPTY_ENTRIES
  }

  @Synchronized
  fun clear() {
    entries.clear()
  }

  private companion object {
    const val EMPTY_KEY: Long = 0L
    const val DEFAULT_INITIAL_CAPACITY: Int = 32
    val EMPTY_ENTRIES: MutableLongObjectMap<PreparedLayout> = MutableLongObjectMap(0)
  }
}
