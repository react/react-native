/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/algorithm/SizingMode.h>
#include <yoga/algorithm/grid/GridItem.h>
#include <yoga/algorithm/grid/GridTrack.h>
#include <yoga/enums/Dimension.h>
#include <yoga/enums/Direction.h>
#include <yoga/node/Node.h>
#include <yoga/style/StyleSizeLength.h>
#include <vector>

namespace facebook::yoga {

// Sizes the tracks of a grid container, as css-grid-1 §11 describes.
//
// A TrackSizing holds what one run of the grid sizing algorithm reads: the
// container, its tracks, and the size of the container's content box as far as
// it is known. runGridSizingAlgorithm() sizes the columns and then the rows,
// and leaves the size of each track in GridTrack::baseSize. Each step of the
// track sizing algorithm is a private member function, named after its section
// of the specification and defined in that order in TrackSizing.cpp.
//
// Grid layout constructs one for each pass: a first pass to find the size of a
// container whose size is indefinite, and a second pass with that size
// resolved.
class TrackSizing {
 public:
  // The available size, sizing modes and containing block that an item is
  // laid out with.
  struct ItemConstraint {
    float width;
    float height;
    SizingMode widthSizingMode;
    SizingMode heightSizingMode;
    float containingBlockWidth;
    float containingBlockHeight;
  };

  TrackSizing(
      yoga::Node* node,
      std::vector<GridTrack>& columnTracks,
      std::vector<GridTrack>& rowTracks,
      float containerInnerWidth,
      float containerInnerHeight,
      Direction direction)
      : node(node),
        columnTracks(columnTracks),
        rowTracks(rowTracks),
        containerInnerWidth(containerInnerWidth),
        containerInnerHeight(containerInnerHeight),
        direction(direction) {}

  // Sizes the column tracks and then the row tracks (css-grid-1 §11.1).
  void runGridSizingAlgorithm();

  // The size of the grid in an axis: its tracks and the gaps between them.
  float getTotalBaseSize(Dimension dimension);

  bool hasPercentageTracks(Dimension dimension) const;

  // The constraints to lay an item out with in a grid area of the given size.
  // An undefined size is an area whose size is not known yet.
  ItemConstraint calculateItemConstraints(
      const GridItem& item,
      float containingBlockWidth,
      float containingBlockHeight);

 private:
  void runTrackSizing(Dimension dimension);

  void initializeTrackSizes(Dimension dimension);

  static bool isFixedSizingFunction(
      const StyleSizeLength& sizingFunction,
      float referenceLength);

  static bool isIntrinsicSizingFunction(
      const StyleSizeLength& sizingFunction,
      float referenceLength);

  static bool isAutoSizingFunction(
      const StyleSizeLength& sizingFunction,
      float referenceLength);

  static bool isFlexibleSizingFunction(const StyleSizeLength& sizingFunction);

  static bool isPercentageSizingFunction(const StyleSizeLength& sizingFunction);

  Node* node;
  std::vector<GridTrack>&
      columnTracks; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
  std::vector<GridTrack>&
      rowTracks; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
  float containerInnerWidth;
  float containerInnerHeight;
  Direction direction;
  // Whether an axis has a percentage track, which must be resolved again once
  // an indefinite container has its size
  bool hasPercentageColumnTracks = false;
  bool hasPercentageRowTracks = false;
};

} // namespace facebook::yoga
