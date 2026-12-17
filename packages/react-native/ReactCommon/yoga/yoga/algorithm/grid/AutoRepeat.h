/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/style/GridTrackSize.h>

namespace facebook::yoga {

// Expands the `repeat(auto-fill, ...)` of a track list. The repetitions fill
// `sizeToFill` without overflowing it, or with `coverSize` are the fewest
// that cover it. With nothing to fill, the tracks repeat once.
// https://www.w3.org/TR/css-grid-1/#auto-repeat
GridTrackList expandAutoRepeat(
    const GridTrackList& tracks,
    const GridTrackRepeat& repeat,
    float gap,
    float sizeToFill,
    bool coverSize);

} // namespace facebook::yoga
