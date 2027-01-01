/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/algorithm/grid/AutoPlacement.h>
#include <yoga/enums/Dimension.h>
#include <yoga/style/GridTrackSize.h>

namespace facebook::yoga {

// Expands the `repeat(auto-fill | auto-fit, ...)` of a track list. The
// repetitions fill `sizeToFill` without overflowing it, or with `coverSize` are
// the fewest that cover it. With nothing to fill, the tracks repeat once.
// https://www.w3.org/TR/css-grid-1/#auto-repeat
GridTrackList expandAutoRepeat(
    const GridTrackList& tracks,
    const GridTrackRepeat& repeat,
    float gap,
    float sizeToFill,
    bool coverSize);

// Removes the tracks of a `repeat(auto-fit, ...)` that no item is in, from the
// expanded track list of one axis and from the placement, and renumbers the
// items' lines to match. A collapsed track is 0px and the gutters on either
// side of it collapse into one, so the grid is laid out as if the track were
// not there. Placement is not run again: the items keep the tracks that their
// lines resolved to in the expanded list.
// https://www.w3.org/TR/css-grid-1/#auto-repeat
void collapseEmptyAutoFitTracks(
    GridTrackList& explicitTracks,
    const GridTrackList& templateTracks,
    const GridTrackRepeat& repeat,
    AutoPlacement& autoPlacement,
    Dimension dimension);

} // namespace facebook::yoga
