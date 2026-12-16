/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/algorithm/grid/GridLayout.h>

namespace facebook::yoga {

GridTracks createGridTracks(
    yoga::Node* node,
    const ResolvedAutoPlacement& autoPlacement) {
  const auto& style = node->style();
  GridTracks tracks;
  tracks.columnTracks.reserve(
      static_cast<size_t>(
          autoPlacement.maxColumnEnd - autoPlacement.minColumnStart));
  tracks.rowTracks.reserve(
      static_cast<size_t>(autoPlacement.maxRowEnd - autoPlacement.minRowStart));

  // An implicit track is auto
  const auto addTracks = [](std::vector<GridTrack>& axisTracks,
                            const GridTrackList& explicitTracks,
                            int32_t minStart,
                            int32_t maxEnd) {
    const auto implicitBefore = static_cast<size_t>(-minStart);
    const auto implicitAfter =
        static_cast<size_t>(maxEnd) - explicitTracks.size();
    for (size_t i = 0; i < implicitBefore; i++) {
      axisTracks.emplace_back(GridTrackSize::auto_());
    }
    for (const auto& track : explicitTracks) {
      axisTracks.emplace_back(track);
    }
    for (size_t i = 0; i < implicitAfter; i++) {
      axisTracks.emplace_back(GridTrackSize::auto_());
    }
  };
  addTracks(
      tracks.columnTracks,
      style.gridTemplateColumns(),
      autoPlacement.minColumnStart,
      autoPlacement.maxColumnEnd);
  addTracks(
      tracks.rowTracks,
      style.gridTemplateRows(),
      autoPlacement.minRowStart,
      autoPlacement.maxRowEnd);

  return tracks;
}

} // namespace facebook::yoga
