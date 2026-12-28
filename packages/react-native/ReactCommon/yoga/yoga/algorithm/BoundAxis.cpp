/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/algorithm/BoundAxis.h>

namespace facebook::yoga {

FloatOptional boundAxisWithAuthoredBounds(
    const Style& style,
    Direction direction,
    Dimension dimension,
    FloatOptional value,
    float axisSize,
    float widthSize) {
  const auto max =
      style.resolvedMaxDimension(direction, dimension, axisSize, widthSize);
  if (max >= FloatOptional{0} && value > max) {
    return max;
  }

  const auto min =
      style.resolvedMinDimension(direction, dimension, axisSize, widthSize);
  if (min >= FloatOptional{0} && value < min) {
    return min;
  }
  return value;
}

} // namespace facebook::yoga
