/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/algorithm/grid/GridItem.h>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace facebook::yoga {

struct AutoPlacement {
  // A grid item's placement in the algorithm's signed coordinate space.
  struct AutoPlacementItem {
    int32_t columnStart;
    int32_t columnEnd;
    int32_t rowStart;
    int32_t rowEnd;
    Node* node;
  };

  std::vector<AutoPlacementItem> gridItems;
  int32_t minColumnStart;
  int32_t minRowStart;
  int32_t maxColumnEnd;
  int32_t maxRowEnd;

  // Runs the four-step auto-placement algorithm
  // (https://www.w3.org/TR/css-grid-1/#auto-placement-algo) over node's in-flow
  // children. Children that are display: none or absolutely positioned are
  // ignored. The counts are of the explicit tracks once auto-fill repetitions
  // are expanded, which is what line numbers count.
  static AutoPlacement performAutoPlacement(
      Node* node,
      size_t explicitColumnCount,
      size_t explicitRowCount);
};

struct ResolvedAutoPlacement {
  // Items with resolved 0-based positions, in placement order.
  std::vector<GridItem> gridItems;

  // The bounds of the implicit grid in line numbers relative to the explicit
  // grid: minColumnStart is 0 or negative, and -minColumnStart implicit columns
  // precede the explicit ones
  int32_t minColumnStart = 0;
  int32_t minRowStart = 0;
  int32_t maxColumnEnd = 0;
  int32_t maxRowEnd = 0;

  // Runs the placement algorithm and shifts its output so that the first
  // implicit line is 0.
  static ResolvedAutoPlacement resolveGridItemPlacements(
      Node* node,
      size_t explicitColumnCount,
      size_t explicitRowCount);

  // The same for a placement that has already run, which grid layout changes
  // before it is resolved when auto-fit tracks collapse.
  static ResolvedAutoPlacement resolveGridItemPlacements(
      const AutoPlacement& autoPlacement);
};

} // namespace facebook::yoga
