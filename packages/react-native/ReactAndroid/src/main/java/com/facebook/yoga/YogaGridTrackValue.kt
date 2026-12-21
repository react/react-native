/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.yoga

/**
 * One track size of a grid track list: `auto`, a length, a percentage, a flex factor, or `minmax()`
 * of two of those.
 */
public class YogaGridTrackValue
private constructor(
    public val type: YogaGridTrackType,
    public val value: Float,
    public val minValue: YogaGridTrackValue?,
    public val maxValue: YogaGridTrackValue?,
) {
  public companion object {
    @JvmStatic
    public fun auto(): YogaGridTrackValue =
        YogaGridTrackValue(YogaGridTrackType.AUTO, 0f, null, null)

    @JvmStatic
    public fun points(points: Float): YogaGridTrackValue =
        YogaGridTrackValue(YogaGridTrackType.POINTS, points, null, null)

    @JvmStatic
    public fun percent(percent: Float): YogaGridTrackValue =
        YogaGridTrackValue(YogaGridTrackType.PERCENT, percent, null, null)

    @JvmStatic
    public fun fr(fr: Float): YogaGridTrackValue =
        YogaGridTrackValue(YogaGridTrackType.FR, fr, null, null)

    @JvmStatic
    public fun minMax(min: YogaGridTrackValue, max: YogaGridTrackValue): YogaGridTrackValue {
      require(min.type != YogaGridTrackType.MINMAX && max.type != YogaGridTrackType.MINMAX) {
        "minMax() was given a minMax() track size as one of its sides. CSS minmax() does not nest. " +
            "Pass auto(), points(), percent() or fr() for each side."
      }
      return YogaGridTrackValue(YogaGridTrackType.MINMAX, 0f, min, max)
    }
  }
}
