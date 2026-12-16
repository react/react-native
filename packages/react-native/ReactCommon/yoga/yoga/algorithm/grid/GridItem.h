/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/enums/Dimension.h>
#include <yoga/node/Node.h>
#include <cstddef>
#include <vector>

namespace facebook::yoga {

// A grid item with its resolved position in the grid. Positions are set by the
// auto-placement algorithm and consumed by the track sizing algorithm.
struct GridItem {
  const size_t columnStart;
  const size_t columnEnd;
  const size_t rowStart;
  const size_t rowEnd;
  // Track sizing lays the node out to measure the item, and reads its sizes,
  // margins and alignment from its style, so the item refers to the node
  // instead of copying what each step needs.
  yoga::Node* const node;

  // Additional offset added to item to align baselines
  // https://www.w3.org/TR/css-grid-1/#algo-baseline-shims
  float baselineShim = 0.0f;

  // Flags used for optimizations in track sizing algorithm.
  bool crossesIntrinsicRow = false;
  bool crossesIntrinsicColumn = false;
  bool crossesFlexibleRow = false;
  bool crossesFlexibleColumn = false;

  GridItem(
      size_t columnStart,
      size_t columnEnd,
      size_t rowStart,
      size_t rowEnd,
      yoga::Node* node,
      float baselineShim = 0.0f)
      : columnStart(columnStart),
        columnEnd(columnEnd),
        rowStart(rowStart),
        rowEnd(rowEnd),
        node(node),
        baselineShim(baselineShim) {}

  // Helper functions used by the track sizing algorithm
  bool crossesIntrinsicTrack(Dimension dimension) const {
    return dimension == Dimension::Width ? crossesIntrinsicColumn
                                         : crossesIntrinsicRow;
  }
  bool crossesFlexibleTrack(Dimension dimension) const {
    return dimension == Dimension::Width ? crossesFlexibleColumn
                                         : crossesFlexibleRow;
  }
};

} // namespace facebook::yoga
