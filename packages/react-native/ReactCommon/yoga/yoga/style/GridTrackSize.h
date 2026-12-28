/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/enums/GridAutoRepeat.h>
#include <yoga/style/StyleSizeLength.h>
#include <cstddef>
#include <vector>

namespace facebook::yoga {
// Represents a track size as defined in
// https://www.w3.org/TR/css-grid-1/#typedef-track-size
// and helper functions for creating common track sizes.
struct GridTrackSize {
  StyleSizeLength minSizingFunction;
  StyleSizeLength maxSizingFunction;

  // Static factory methods for common cases
  constexpr static GridTrackSize auto_() {
    return GridTrackSize{
        .minSizingFunction = StyleSizeLength::ofAuto(),
        .maxSizingFunction = StyleSizeLength::ofAuto()};
  }

  constexpr static GridTrackSize length(float points) {
    auto len = StyleSizeLength::points(points);
    return GridTrackSize{.minSizingFunction = len, .maxSizingFunction = len};
  }

  constexpr static GridTrackSize fr(float fraction) {
    // Flex sizing function is always a max sizing function
    return GridTrackSize{
        .minSizingFunction = StyleSizeLength::ofAuto(),
        .maxSizingFunction = StyleSizeLength::stretch(fraction)};
  }

  constexpr static GridTrackSize percent(float percentage) {
    return GridTrackSize{
        .minSizingFunction = StyleSizeLength::percent(percentage),
        .maxSizingFunction = StyleSizeLength::percent(percentage)};
  }

  constexpr static GridTrackSize maxContent() {
    return GridTrackSize{
        .minSizingFunction = StyleSizeLength::ofMaxContent(),
        .maxSizingFunction = StyleSizeLength::ofMaxContent()};
  }

  // https://www.w3.org/TR/css-grid-1/#valdef-grid-template-columns-fit-content
  constexpr static GridTrackSize fitContent(float limit) {
    return GridTrackSize{
        .minSizingFunction = StyleSizeLength::ofAuto(),
        .maxSizingFunction = StyleSizeLength::fitContent(limit)};
  }

  constexpr static GridTrackSize minmax(
      StyleSizeLength min,
      StyleSizeLength max) {
    return GridTrackSize{.minSizingFunction = min, .maxSizingFunction = max};
  }

  bool operator==(const GridTrackSize& other) const = default;
};

// Grid track list for grid-template-rows/columns properties
using GridTrackList = std::vector<GridTrackSize>;

// The `repeat(auto-fill | auto-fit, ...)` of a grid-template-rows/columns track
// list. The list holds the repeated tracks once, at [startIndex, startIndex +
// trackCount) https://www.w3.org/TR/css-grid-1/#auto-repeat
struct GridTrackRepeat {
  GridAutoRepeat type = GridAutoRepeat::None;
  size_t startIndex = 0;
  size_t trackCount = 0;

  // Whether the repeated tracks are tracks of a list of `listSize`
  constexpr bool isWithin(size_t listSize) const {
    return startIndex <= listSize && trackCount <= listSize - startIndex;
  }

  bool operator==(const GridTrackRepeat& other) const = default;
};

} // namespace facebook::yoga
