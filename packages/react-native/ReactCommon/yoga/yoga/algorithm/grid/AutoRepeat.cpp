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

} // namespace facebook::yoga
