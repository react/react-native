/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.yoga

import java.util.Collections

/**
 * The track sizes of `grid-template-columns`, `grid-template-rows`, `grid-auto-columns` or
 * `grid-auto-rows`, in order.
 */
public class YogaGridTrackList {
  private val trackValues = ArrayList<YogaGridTrackValue>()

  public fun addTrack(track: YogaGridTrackValue) {
    trackValues.add(track)
  }

  public fun getTracks(): List<YogaGridTrackValue> = Collections.unmodifiableList(trackValues)

  public fun size(): Int = trackValues.size

  public operator fun get(index: Int): YogaGridTrackValue = trackValues[index]
}
