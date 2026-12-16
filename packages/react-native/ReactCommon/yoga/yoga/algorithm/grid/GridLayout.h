/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/algorithm/grid/AutoPlacement.h>
#include <yoga/algorithm/grid/GridTrack.h>
#include <yoga/node/Node.h>
#include <vector>

namespace facebook::yoga {

// The tracks of a grid container, in order, columns and rows
struct GridTracks {
  std::vector<GridTrack> columnTracks;
  std::vector<GridTrack> rowTracks;
};
// The tracks of the implicit grid: the explicit tracks and the implicit ones
// that placement added on either side
GridTracks createGridTracks(
    yoga::Node* node,
    const ResolvedAutoPlacement& autoPlacement);

} // namespace facebook::yoga
