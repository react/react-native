/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/algorithm/grid/AutoRepeat.h>

#include <yoga/numeric/Comparison.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace facebook::yoga {

namespace {

// What a track takes up when auto-fill repetitions are counted: its max track
// sizing function if that is definite, else its min track sizing function.
// https://www.w3.org/TR/css-grid-1/#auto-repeat
float autoRepeatTrackSize(const GridTrackSize& track, float containerSize) {
  const FloatOptional max = track.maxSizingFunction.resolve(containerSize);
  const FloatOptional min = track.minSizingFunction.resolve(containerSize);
  // As when the track is sized, a max below the min is the min
  return yoga::maxOrDefined(max.unwrap(), min.unwrap());
}

} // namespace

GridTrackList expandAutoRepeat(
    const GridTrackList& tracks,
    const GridTrackRepeat& repeat,
    float gap,
    float sizeToFill,
    bool coverSize) {
  if (repeat.type == GridAutoRepeat::None || repeat.trackCount == 0 ||
      !repeat.isWithin(tracks.size())) {
    return tracks;
  }
  const size_t repeatEnd = repeat.startIndex + repeat.trackCount;

  // Bounds the tracks that a huge container or a tiny track can ask for
  constexpr float kMaxRepetitions = 10000.0f;
  // Track sizes are floored, so that a zero-sized track can be counted. The
  // specification suggests this floor.
  constexpr float kMinRepeatedTrackSize = 1.0f;

  size_t repetitions = 1;
  if (yoga::isDefined(sizeToFill)) {
    float fixedSize = 0.0f;
    float repeatedSize = 0.0f;
    for (size_t i = 0; i < tracks.size(); i++) {
      const float size = autoRepeatTrackSize(tracks[i], sizeToFill);
      if (i >= repeat.startIndex && i < repeatEnd) {
        repeatedSize += yoga::maxOrDefined(size, kMinRepeatedTrackSize);
      } else if (yoga::isDefined(size)) {
        fixedSize += size;
      }
    }
    // n repetitions and the other tracks take up
    //   fixedSize + n * repeatedSize + gap * (fixedCount + n * trackCount - 1)
    const auto fixedCount =
        static_cast<float>(tracks.size() - repeat.trackCount);
    const float fit = (sizeToFill - fixedSize - gap * (fixedCount - 1.0f)) /
        (repeatedSize + gap * static_cast<float>(repeat.trackCount));
    repetitions = static_cast<size_t>(std::clamp(
        coverSize ? std::ceil(fit) : std::floor(fit), 1.0f, kMaxRepetitions));
  }

  GridTrackList expanded;
  expanded.reserve(tracks.size() + (repetitions - 1) * repeat.trackCount);
  const auto begin = tracks.begin();
  const auto repeatBegin = begin + static_cast<ptrdiff_t>(repeat.startIndex);
  const auto repeatEndIt = begin + static_cast<ptrdiff_t>(repeatEnd);
  expanded.insert(expanded.end(), begin, repeatBegin);
  for (size_t i = 0; i < repetitions; i++) {
    expanded.insert(expanded.end(), repeatBegin, repeatEndIt);
  }
  expanded.insert(expanded.end(), repeatEndIt, tracks.end());
  return expanded;
}

void collapseEmptyAutoFitTracks(
    GridTrackList& explicitTracks,
    const GridTrackList& templateTracks,
    const GridTrackRepeat& repeat,
    AutoPlacement& autoPlacement,
    Dimension dimension) {
  if (repeat.type != GridAutoRepeat::AutoFit ||
      !repeat.isWithin(templateTracks.size())) {
    return;
  }
  using Item = AutoPlacement::AutoPlacementItem;
  const bool isColumns = dimension == Dimension::Width;
  const auto itemStart = isColumns ? &Item::columnStart : &Item::rowStart;
  const auto itemEnd = isColumns ? &Item::columnEnd : &Item::rowEnd;
  const int32_t minStart =
      isColumns ? autoPlacement.minColumnStart : autoPlacement.minRowStart;
  int32_t& maxEnd =
      isColumns ? autoPlacement.maxColumnEnd : autoPlacement.maxRowEnd;

  // Count the tracks from the first implicit track, which is at minStart
  const auto trackIndex = [minStart](int32_t line) {
    return static_cast<size_t>(line - minStart);
  };
  const size_t firstExplicit = trackIndex(0);
  const size_t repeatBegin = firstExplicit + repeat.startIndex;
  const size_t repeatEnd = repeatBegin + repeat.trackCount +
      (explicitTracks.size() - templateTracks.size());

  std::vector<bool> occupied(trackIndex(maxEnd), false);
  for (const auto& item : autoPlacement.gridItems) {
    std::fill(
        occupied.begin() + static_cast<ptrdiff_t>(trackIndex(item.*itemStart)),
        occupied.begin() + static_cast<ptrdiff_t>(trackIndex(item.*itemEnd)),
        true);
  }

  // The line before each track, once the collapsed tracks before it are gone
  std::vector<int32_t> lineAfterCollapse(occupied.size() + 1);
  int32_t line = minStart;
  GridTrackList remainingTracks;
  remainingTracks.reserve(explicitTracks.size());
  for (size_t track = 0; track < occupied.size(); track++) {
    lineAfterCollapse[track] = line;
    const bool isCollapsed =
        track >= repeatBegin && track < repeatEnd && !occupied[track];
    if (!isCollapsed) {
      line++;
      if (track >= firstExplicit &&
          track - firstExplicit < explicitTracks.size()) {
        remainingTracks.push_back(explicitTracks[track - firstExplicit]);
      }
    }
  }
  lineAfterCollapse.back() = line;

  for (auto& item : autoPlacement.gridItems) {
    item.*itemStart = lineAfterCollapse[trackIndex(item.*itemStart)];
    item.*itemEnd = lineAfterCollapse[trackIndex(item.*itemEnd)];
  }
  maxEnd = line;
  explicitTracks = std::move(remainingTracks);
}

} // namespace facebook::yoga
