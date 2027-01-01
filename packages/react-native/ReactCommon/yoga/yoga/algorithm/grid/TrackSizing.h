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
#include <yoga/event/event.h>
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
  struct ContentDistribution {
    float startOffset = 0.0f;
    float betweenTracksOffset = 0.0f;
    float effectiveGap = 0.0f;
  };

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
      std::vector<GridItem>& gridItems,
      SizingMode widthSizingMode,
      SizingMode heightSizingMode,
      Direction direction,
      LayoutData& layoutMarkerData,
      uint32_t depth,
      uint32_t generationCount)
      : node(node),
        columnTracks(columnTracks),
        rowTracks(rowTracks),
        containerInnerWidth(containerInnerWidth),
        containerInnerHeight(containerInnerHeight),
        gridItems(gridItems),
        widthSizingMode(widthSizingMode),
        heightSizingMode(heightSizingMode),
        direction(direction),
        layoutMarkerData(layoutMarkerData),
        depth(depth),
        generationCount(generationCount) {}

  // Sizes the column tracks and then the row tracks (css-grid-1 §11.1).
  void runGridSizingAlgorithm();

  // Sizes the tracks of one axis alone, for a layout whose other axis has no
  // tracks to size, as grid lanes has. The size of an item's area in the other
  // axis is then not known.
  void runTrackSizingInOneAxis(Dimension dimension);

  // The size of the grid in an axis: its tracks and the gaps between them.
  float getTotalBaseSize(Dimension dimension);

  bool hasPercentageTracks(Dimension dimension) const;

  // The columns' total before any free space is distributed to them. With an
  // indefinite container width this stands in for the container's min-content
  // width: under a min-content constraint the free space and the flex fraction
  // are zero (css-grid-1 §11.6, §11.7). It is as small as the items' minimum
  // contributions, which are measured at the items' max-content size (see
  // minContentContribution()), so content that could wrap does not shrink it.
  float getMinContentWidth() const {
    return minContentWidth;
  }

  // Sets the width of the container's content box for the next run, once the
  // container has clamped the width that a run without one found.
  void setContainerInnerWidth(float width) {
    containerInnerWidth = width;
  }

  void setContainerInnerHeight(float height) {
    containerInnerHeight = height;
  }

  ContentDistribution calculateContentDistribution(
      Dimension dimension,
      float freeSpace);

  // The constraints to lay an item out with in a grid area of the given size.
  // An undefined size is an area whose size is not known yet.
  ItemConstraint calculateItemConstraints(
      const GridItem& item,
      float containingBlockWidth,
      float containingBlockHeight);

 private:
  // Which size of a track a distribution of extra space increases (css-grid-1
  // §11.5.1)
  enum class AffectedSize { BaseSize, GrowthLimit };

  // The tracks that a step of css-grid-1 §11.5.1 distributes extra space to,
  // among those an item spans, by their sizing function for the affected size
  enum class AffectedTracks {
    Intrinsic,
    MaxContent,
    // The max-content maximums, without the fit-content() tracks that have
    // reached their limit
    MaxContentBelowFitContentLimit,
  };

  // The sizes of the tracks of one axis, as far as they are known while the
  // other axis is being sized, and the gap between them. Sizing the tracks of
  // an axis measures the items, and the size of an item can depend on the size
  // of its grid area in the other axis (css-grid-1 §11.1).
  struct CrossAxisTrackSizes {
    Dimension dimension;
    // Undefined for a track whose size is not known yet
    std::vector<float> trackSizes;
    float gap = 0.0f;

    // The size of the item's grid area in this axis, or undefined if the size
    // of a track the item spans is not known yet.
    float areaSize(const GridItem& item) const;
  };

  // An item whose contribution is being accommodated, with the tracks it spans
  // that may grow to fit it
  struct ItemSizeContribution {
    const GridItem* item;
    float sizeContribution;
  };

  void runTrackSizing(
      Dimension dimension,
      const CrossAxisTrackSizes& crossAxisTrackSizes);

  void initializeTrackSizes(Dimension dimension);

  void resolveIntrinsicTrackSizes(Dimension dimension);

  void shimBaselineAlignedItems();

  void accommodateSpanningItemsCrossingContentSizedTracks(Dimension dimension);

  void accommodateSpanningItemsCrossingFlexibleTracks(Dimension dimension);

  void distributeExtraSpaceAcrossSpannedTracks(
      Dimension dimension,
      const std::vector<ItemSizeContribution>& gridItemSizeContributions,
      AffectedSize affectedSizeType,
      AffectedTracks affectedTracks);

  void distributeSpaceToFlexibleTracksForItems(
      Dimension dimension,
      const std::vector<ItemSizeContribution>& gridItemSizeContributions);

  void maximizeTrackSizes(Dimension dimension);

  void expandFlexibleTracks(Dimension dimension);

  float findFrSize(
      Dimension dimension,
      size_t startIndex,
      size_t endIndex,
      float spaceToFill,
      std::vector<bool>& treatedAsInflexible);

  void stretchAutoTracks(Dimension dimension);

  float calculateFreeSpace(Dimension dimension);

  // The constraints to lay an item out with while the given axis is sized, in
  // a grid area whose size in the other axis is the current estimate.
  ItemConstraint calculateItemConstraints(
      const GridItem& item,
      Dimension dimension);

  float measureItem(
      const GridItem& item,
      Dimension dimension,
      const ItemConstraint& constraints);

  float minContentContribution(
      const GridItem& item,
      Dimension dimension,
      const ItemConstraint& itemConstraints);

  float maxContentContribution(
      const GridItem& item,
      Dimension dimension,
      const ItemConstraint& itemConstraints);

  float minimumContribution(
      const GridItem& item,
      Dimension dimension,
      const ItemConstraint& itemConstraints);

  float automaticMinimumSize(
      const GridItem& item,
      Dimension dimension,
      const ItemConstraint& itemConstraints);

  float contentBasedMinimum(
      const GridItem& item,
      Dimension dimension,
      const ItemConstraint& itemConstraints);

  float limitedMinContentContribution(
      const GridItem& item,
      Dimension dimension,
      const ItemConstraint& itemConstraints);

  // `fitContentIsFixed` counts the argument of a fit-content() maximum as a
  // fixed limit, which a limited min-content contribution does (css-grid-1
  // §11.5).
  float computeFixedTracksLimit(
      const GridItem& item,
      Dimension dimension,
      bool fitContentIsFixed = false);

  static bool isFixedSizingFunction(
      const StyleSizeLength& sizingFunction,
      float referenceLength);

  static bool isIntrinsicSizingFunction(
      const StyleSizeLength& sizingFunction,
      float referenceLength);

  // Whether a max track sizing function takes max-content contributions.
  // `auto` and `fit-content()` are treated as `max-content` there, which with
  // no `min-content` is every intrinsic one.
  static bool isMaxContentMaximum(
      const StyleSizeLength& sizingFunction,
      float referenceLength);

  // https://www.w3.org/TR/css-grid-1/#valdef-grid-template-columns-fit-content
  static void clampGrowthLimitToFitContent(GridTrack& track);

  static bool isAutoSizingFunction(
      const StyleSizeLength& sizingFunction,
      float referenceLength);

  static bool isFlexibleSizingFunction(const StyleSizeLength& sizingFunction);

  static bool isPercentageSizingFunction(const StyleSizeLength& sizingFunction);

  float calculateEffectiveRowGapForEstimation();

  float calculateEffectiveGapFromBaseSizes(Dimension dimension);

  bool contributionsChanged(
      Dimension dimension,
      const CrossAxisTrackSizes& before,
      const CrossAxisTrackSizes& after);

  bool itemSizeDependsOnIntrinsicTracks(const GridItem& item) const;

  void computeItemTrackCrossingFlags();

  CrossAxisTrackSizes fixedRowSizes(float gap) const;

  CrossAxisTrackSizes baseSizes(Dimension dimension, float gap) const;

  Node* node;
  std::vector<GridTrack>&
      columnTracks; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
  std::vector<GridTrack>&
      rowTracks; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
  float containerInnerWidth;
  float containerInnerHeight;
  std::vector<GridItem>&
      gridItems; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
  SizingMode widthSizingMode;
  SizingMode heightSizingMode;
  Direction direction;
  LayoutData&
      layoutMarkerData; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
  uint32_t depth;
  uint32_t generationCount;
  // The other axis's track sizes while runTrackSizing runs, and null otherwise
  const CrossAxisTrackSizes* crossAxisTrackSizes = nullptr;
  // Whether the rows shim their baseline-aligned items, which a layout that
  // sizes one axis alone does not do
  bool alignsBaselines = true;
  // Set by runTrackSizing for the columns
  float minContentWidth = 0.0f;
  // Set by initializeTrackSizes for the axis being sized, to skip steps that
  // cannot apply
  bool hasPercentageColumnTracks = false;
  bool hasPercentageRowTracks = false;
  bool hasOnlyFixedTracks = false;
  bool hasIntrinsicTracks = false;
  bool hasFlexibleTracks = false;
};

} // namespace facebook::yoga
