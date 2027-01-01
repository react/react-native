/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/algorithm/FlexDirection.h>
#include <yoga/enums/Dimension.h>
#include <yoga/enums/FlexDirection.h>
#include <yoga/node/Node.h>
#include <yoga/numeric/Comparison.h>
#include <yoga/numeric/FloatOptional.h>

namespace facebook::yoga {

inline float paddingAndBorderForAxis(
    const yoga::Node* const node,
    const FlexDirection axis,
    const Direction direction,
    const float widthSize) {
  if (!node->style().hasPaddingOrBorder()) {
    return 0.0f;
  }
  return node->style().computeInlineStartPaddingAndBorder(
             axis, direction, widthSize) +
      node->style().computeInlineEndPaddingAndBorder(
          axis, direction, widthSize);
}

FloatOptional boundAxisWithAuthoredBounds(
    const Style& style,
    Direction direction,
    Dimension dimension,
    FloatOptional value,
    float axisSize,
    float widthSize);

inline FloatOptional boundAxisWithinMinAndMax(
    const yoga::Node* const node,
    const Direction direction,
    const FlexDirection axis,
    const FloatOptional value,
    const float axisSize,
    const float widthSize) {
  const auto& style = node->style();
  const auto dimension = isColumn(axis) ? Dimension::Height : Dimension::Width;
  if (!style.hasMinOrMaxDimension(dimension) ||
      (dimension == Dimension::Width && !isRow(axis))) {
    return value;
  }
  return boundAxisWithAuthoredBounds(
      style, direction, dimension, value, axisSize, widthSize);
}

// Like boundAxisWithinMinAndMax but also ensures that the value doesn't
// go below the padding and border amount.
#if __has_cpp_attribute(gnu::always_inline)
[[gnu::always_inline]]
#endif
inline float boundAxis(
    const yoga::Node* const node,
    const FlexDirection axis,
    const Direction direction,
    const float value,
    const float axisSize,
    const float widthSize) {
  return yoga::maxOrDefined(
      boundAxisWithinMinAndMax(
          node, direction, axis, FloatOptional{value}, axisSize, widthSize)
          .unwrap(),
      paddingAndBorderForAxis(node, axis, direction, widthSize));
}

} // namespace facebook::yoga
