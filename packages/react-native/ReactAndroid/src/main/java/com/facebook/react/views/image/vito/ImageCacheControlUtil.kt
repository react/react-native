/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import com.facebook.react.modules.fresco.ImageCacheControl

internal fun imageCacheControlFromString(cacheControl: String?): ImageCacheControl {
  return when (cacheControl) {
    null,
    "default" -> ImageCacheControl.DEFAULT
    "reload" -> ImageCacheControl.RELOAD
    "force-cache" -> ImageCacheControl.FORCE_CACHE
    "only-if-cached" -> ImageCacheControl.ONLY_IF_CACHED
    else -> ImageCacheControl.DEFAULT
  }
}
