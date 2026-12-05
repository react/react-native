/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.util.LruCache

internal class PreparedLayoutCache(maxSize: Int) {
  private val cache: LruCache<Long, PreparedLayout>? = if (maxSize > 0) LruCache(maxSize) else null

  fun put(cacheId: Long, layout: PreparedLayout) {
    cache?.put(cacheId, layout)
  }

  fun get(cacheId: Long): PreparedLayout? = cache?.get(cacheId)

  fun getWithReactTags(cacheId: Long, reactTags: IntArray?): PreparedLayout? {
    val preparedLayout = get(cacheId) ?: return null
    return if (reactTags != null) preparedLayout.withReactTags(reactTags) else preparedLayout
  }

  fun clear() {
    cache?.evictAll()
  }
}
