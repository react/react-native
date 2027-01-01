/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

/** Provides prefetched image resources keyed by surface ID and React tag. */
public fun interface PrefetchedResourceProvider<T> {
  /** Returns a previously prefetched resource for [surfaceId] and [reactTag], or `null` if none. */
  public fun getPrefetchedResource(surfaceId: Int, reactTag: Int): T?
}
