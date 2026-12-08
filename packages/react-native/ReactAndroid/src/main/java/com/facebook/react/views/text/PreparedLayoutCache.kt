/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

/**
 * Primitive [Long]-keyed map storing [PreparedLayout] instances on the Java heap while C++
 * `PreparedTextLayout` handles reference them, avoiding JNI global references and key boxing.
 */
internal class PreparedLayoutCache(initialCapacity: Int = DEFAULT_INITIAL_CAPACITY) {
  private val baseCapacity: Int = nextPowerOfTwo(maxOf(MIN_CAPACITY, initialCapacity))
  private var keys: LongArray = LongArray(baseCapacity)
  private var values: Array<PreparedLayout?> = arrayOfNulls(baseCapacity)
  private var mask: Int = baseCapacity - 1
  private var size: Int = 0
  private var closed: Boolean = false

  @Synchronized
  fun put(cacheId: Long, layout: PreparedLayout) {
    if (closed || cacheId == EMPTY_KEY) {
      return
    }
    if (size >= (keys.size ushr 1) && keys.size < MAX_CAPACITY) {
      rehash(keys.size shl 1)
    }
    var bucket = hash(cacheId, mask)
    while (true) {
      val existing = keys[bucket]
      if (existing == EMPTY_KEY) {
        keys[bucket] = cacheId
        values[bucket] = layout
        size++
        return
      }
      if (existing == cacheId) {
        values[bucket] = layout
        return
      }
      bucket = (bucket + 1) and mask
    }
  }

  @Synchronized fun get(cacheId: Long): PreparedLayout? = getLocked(cacheId)

  fun getWithReactTags(
      cacheId: Long,
      reactTags: IntArray?,
      evictIds: LongArray? = null,
  ): PreparedLayout? {
    val preparedLayout =
        synchronized(this) {
          if (evictIds != null && size > 0) {
            for (evictId in evictIds) {
              removeLocked(evictId)
            }
          }
          getLocked(cacheId)
        } ?: return null
    return if (reactTags != null) preparedLayout.withReactTags(reactTags) else preparedLayout
  }

  @Synchronized
  fun removeAll(cacheIds: LongArray?) {
    if (cacheIds == null || size == 0) {
      return
    }
    for (cacheId in cacheIds) {
      removeLocked(cacheId)
    }
  }

  @Synchronized
  fun close() {
    closed = true
    clearLocked()
  }

  @Synchronized
  fun clear() {
    clearLocked()
  }

  private fun clearLocked() {
    if (size == 0) {
      return
    }
    keys = LongArray(baseCapacity)
    values = arrayOfNulls(baseCapacity)
    mask = baseCapacity - 1
    size = 0
  }

  private fun getLocked(cacheId: Long): PreparedLayout? {
    if (cacheId == EMPTY_KEY || size == 0) {
      return null
    }
    var bucket = hash(cacheId, mask)
    while (true) {
      val existing = keys[bucket]
      if (existing == EMPTY_KEY) {
        return null
      }
      if (existing == cacheId) {
        return values[bucket]
      }
      bucket = (bucket + 1) and mask
    }
  }

  private fun removeLocked(cacheId: Long) {
    if (cacheId == EMPTY_KEY || size == 0) {
      return
    }
    var bucket = hash(cacheId, mask)
    while (true) {
      val existing = keys[bucket]
      if (existing == EMPTY_KEY) {
        return
      }
      if (existing == cacheId) {
        size--
        var hole = bucket
        var curr = (hole + 1) and mask
        while (keys[curr] != EMPTY_KEY) {
          val currKey = keys[curr]
          val ideal = hash(currKey, mask)
          if (((curr - ideal) and mask) >= ((curr - hole) and mask)) {
            keys[hole] = currKey
            values[hole] = values[curr]
            hole = curr
          }
          curr = (curr + 1) and mask
        }
        keys[hole] = EMPTY_KEY
        values[hole] = null
        return
      }
      bucket = (bucket + 1) and mask
    }
  }

  private fun rehash(newCapacity: Int) {
    val newKeys = LongArray(newCapacity)
    val newValues = arrayOfNulls<PreparedLayout>(newCapacity)
    val newMask = newCapacity - 1
    for (i in keys.indices) {
      val key = keys[i]
      if (key != EMPTY_KEY) {
        var bucket = hash(key, newMask)
        while (newKeys[bucket] != EMPTY_KEY) {
          bucket = (bucket + 1) and newMask
        }
        newKeys[bucket] = key
        newValues[bucket] = values[i]
      }
    }
    keys = newKeys
    values = newValues
    mask = newMask
  }

  private companion object {
    const val EMPTY_KEY: Long = 0L
    const val MIN_CAPACITY: Int = 8
    const val DEFAULT_INITIAL_CAPACITY: Int = 32
    const val MAX_CAPACITY: Int = 1 shl 30

    fun hash(key: Long, mask: Int): Int {
      val mixed = key xor (key ushr 33)
      return ((mixed * -49064778989728563L) ushr 32).toInt() and mask
    }

    fun nextPowerOfTwo(value: Int): Int {
      var capacity = 1
      while (capacity < value) {
        capacity = capacity shl 1
      }
      return capacity
    }
  }
}
