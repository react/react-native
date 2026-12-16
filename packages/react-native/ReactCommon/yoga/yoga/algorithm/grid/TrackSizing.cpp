/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/algorithm/grid/TrackSizing.h>

#include <yoga/algorithm/Align.h>
#include <yoga/algorithm/BoundAxis.h>
#include <yoga/algorithm/CalculateLayout.h>
#include <yoga/algorithm/grid/GridLayout.h>
#include <yoga/numeric/Comparison.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace facebook::yoga {

// 11.1. Grid Sizing Algorithm
// https://www.w3.org/TR/css-grid-1/#algo-grid-sizing

void TrackSizing::runGridSizingAlgorithm() {
  computeItemTrackCrossingFlags();

  // 1. First, the track sizing algorithm is used to resolve the sizes of the
  // grid columns.
  auto rowHeightFromFixedTracks =
      fixedRowSizes(node->style().computeGapForDimension(
          Dimension::Height, containerInnerHeight));
  runTrackSizing(Dimension::Width, rowHeightFromFixedTracks);

  // 2. Next, the track sizing algorithm resolves the sizes of the grid rows.
  auto columnWidthFromBaseSizes = baseSizes(
      Dimension::Width,
      node->style().computeGapForDimension(
          Dimension::Width, containerInnerWidth));
  runTrackSizing(Dimension::Height, columnWidthFromBaseSizes);
}

// 11.3. Track Sizing Algorithm
// https://www.w3.org/TR/css-grid-1/#algo-track-sizing

void TrackSizing::runTrackSizing(
    Dimension dimension,
    const CrossAxisTrackSizes& crossAxisSizes) {
  crossAxisTrackSizes = &crossAxisSizes;

  // Step 1: Initialize Track Sizes
  initializeTrackSizes(dimension);
  // Step 2: Resolve Intrinsic Track Sizes
  resolveIntrinsicTrackSizes(dimension);

  crossAxisTrackSizes = nullptr;
}

// 11.4 Initialize Track Sizes
// https://www.w3.org/TR/css-grid-1/#algo-init
// Also records whether the axis has a percentage track, and from the
// intrinsic sizing step on which kinds of track it has

void TrackSizing::initializeTrackSizes(Dimension dimension) {
  auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  auto containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                     : containerInnerHeight;
  bool& hasPercentageTracks = dimension == Dimension::Width
      ? hasPercentageColumnTracks
      : hasPercentageRowTracks;
  hasOnlyFixedTracks = true;
  hasIntrinsicTracks = false;

  for (size_t i = 0; i < tracks.size(); i++) {
    auto& track = tracks[i];

    // detect percentage tracks for optimization purposes
    if (isPercentageSizingFunction(track.trackSize.minSizingFunction) ||
        isPercentageSizingFunction(track.trackSize.maxSizingFunction)) {
      hasPercentageTracks = true;
    }

    if (isFixedSizingFunction(
            track.trackSize.minSizingFunction, containerSize)) {
      auto resolved = track.trackSize.minSizingFunction.resolve(containerSize);
      track.baseSize = resolved.unwrap();
    } else if (isIntrinsicSizingFunction(
                   track.trackSize.minSizingFunction, containerSize)) {
      track.baseSize = 0;
      hasOnlyFixedTracks = false;
      hasIntrinsicTracks = true;
    } else {
      // A flexible minimum is not valid CSS; the track starts from zero
      track.baseSize = 0;
    }

    if (isFixedSizingFunction(
            track.trackSize.maxSizingFunction, containerSize)) {
      auto resolved = track.trackSize.maxSizingFunction.resolve(containerSize);
      track.growthLimit = resolved.unwrap();
    } else if (isIntrinsicSizingFunction(
                   track.trackSize.maxSizingFunction, containerSize)) {
      track.growthLimit = INFINITY;
      hasOnlyFixedTracks = false;
      hasIntrinsicTracks = true;
    } else if (isFlexibleSizingFunction(track.trackSize.maxSizingFunction)) {
      track.growthLimit = INFINITY;
      hasOnlyFixedTracks = false;
    } else {
      // A maximum of no known kind does not limit the track
      track.growthLimit = INFINITY;
    }

    // In all cases, if the growth limit is less than the base size, increase
    // the growth limit to match the base size.
    if (track.growthLimit < track.baseSize) {
      track.growthLimit = track.baseSize;
    }

    // minmax(20px, 40px) type of tracks are not fixed tracks
    if (track.baseSize < track.growthLimit) {
      hasOnlyFixedTracks = false;
    }
  }
}

// 11.5 Resolve Intrinsic Track Sizes
// https://www.w3.org/TR/css-grid-1/#algo-content

void TrackSizing::resolveIntrinsicTrackSizes(Dimension dimension) {
  auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;

  // Skip the step when every track has a fixed size
  if (hasOnlyFixedTracks) {
    return;
  }

  // Step 2: Size tracks to fit non-spanning items
  accommodateSpanningItemsCrossingContentSizedTracks(dimension);
  // Step 5. If any track still has an infinite growth limit (because, for
  // example, it had no items placed in it or it is a flexible track), set its
  // growth limit to its base size.
  for (auto& track : tracks) {
    if (track.growthLimit == INFINITY) {
      track.growthLimit = track.baseSize;
    }
  }
}

// https://www.w3.org/TR/css-grid-1/#algo-single-span-items

void TrackSizing::accommodateSpanningItemsCrossingContentSizedTracks(
    Dimension dimension) {
  if (!hasIntrinsicTracks) {
    return;
  }
  auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  auto containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                     : containerInnerHeight;
  auto startIndexKey = dimension == Dimension::Width ? &GridItem::columnStart
                                                     : &GridItem::rowStart;
  auto endIndexKey =
      dimension == Dimension::Width ? &GridItem::columnEnd : &GridItem::rowEnd;

  // 2. Size tracks to fit non-spanning items (span = 1 items)
  // https://www.w3.org/TR/css-grid-1/#algo-single-span-items
  for (const auto& item : gridItems) {
    if (item.crossesFlexibleTrack(dimension)) {
      continue;
    }
    auto startIndex = item.*startIndexKey;
    auto endIndex = item.*endIndexKey;
    size_t span = endIndex - startIndex;
    if (span == 1) {
      auto& track = tracks[startIndex];
      auto itemConstraints = calculateItemConstraints(item, dimension);
      // For auto minimums:
      if (isAutoSizingFunction(
              track.trackSize.minSizingFunction, containerSize)) {
        float contribution =
            minContentContribution(item, dimension, itemConstraints);
        track.baseSize = std::max(track.baseSize, contribution);
      }

      // For max-content maximums:
      if (isAutoSizingFunction(
              track.trackSize.maxSizingFunction, containerSize)) {
        float contribution =
            maxContentContribution(item, dimension, itemConstraints);
        if (track.growthLimit == INFINITY) {
          track.growthLimit = contribution;
        } else {
          track.growthLimit = std::max(track.growthLimit, contribution);
        }
      }
      // In all cases, if a track's growth limit is now less than its base
      // size, increase the growth limit to match the base size.
      if (track.growthLimit < track.baseSize) {
        track.growthLimit = track.baseSize;
      }
    }
  }
}

float TrackSizing::measureItem(
    const GridItem& item,
    Dimension dimension,
    const ItemConstraint& constraints) {
  calculateLayoutInternal(
      item.node,
      constraints.width,
      constraints.height,
      direction,
      constraints.widthSizingMode,
      constraints.heightSizingMode,
      constraints.containingBlockWidth,
      constraints.containingBlockHeight,
      false,
      LayoutPassReason::kMeasureChild,
      layoutMarkerData,
      depth + 1,
      generationCount);

  return item.node->getLayout().measuredDimension(dimension);
}

// Yoga cannot measure an item under a min-content constraint, so this is the
// max-content contribution
float TrackSizing::minContentContribution(
    const GridItem& item,
    Dimension dimension,
    const ItemConstraint& itemConstraints) {
  return maxContentContribution(item, dimension, itemConstraints);
}

float TrackSizing::maxContentContribution(
    const GridItem& item,
    Dimension dimension,
    const ItemConstraint& itemConstraints) {
  auto marginForAxis = item.node->style().computeMarginForAxis(
      dimension == Dimension::Width ? FlexDirection::Row
                                    : FlexDirection::Column,
      itemConstraints.containingBlockWidth);

  float contribution =
      measureItem(item, dimension, itemConstraints) + marginForAxis;

  return contribution;
}

bool TrackSizing::isFixedSizingFunction(
    const StyleSizeLength& sizingFunction,
    float referenceLength) {
  return sizingFunction.isDefined() &&
      sizingFunction.resolve(referenceLength).isDefined();
}

bool TrackSizing::isIntrinsicSizingFunction(
    const StyleSizeLength& sizingFunction,
    float referenceLength) {
  return isAutoSizingFunction(sizingFunction, referenceLength);
}

bool TrackSizing::isAutoSizingFunction(
    const StyleSizeLength& sizingFunction,
    float referenceLength) {
  return sizingFunction.isAuto() ||
      (sizingFunction.isPercent() && !yoga::isDefined(referenceLength));
}

bool TrackSizing::isFlexibleSizingFunction(
    const StyleSizeLength& sizingFunction) {
  return sizingFunction.isStretch();
}

bool TrackSizing::isPercentageSizingFunction(
    const StyleSizeLength& sizingFunction) {
  return sizingFunction.isPercent();
}

float TrackSizing::getTotalBaseSize(Dimension dimension) {
  auto containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                     : containerInnerHeight;
  const auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  auto gap = node->style().computeGapForDimension(dimension, containerSize);

  float totalBaseSize = 0.0f;
  for (size_t i = 0; i < tracks.size(); i++) {
    totalBaseSize += tracks[i].baseSize;
    if (i < tracks.size() - 1) {
      totalBaseSize += gap;
    }
  }
  return totalBaseSize;
}

bool TrackSizing::hasPercentageTracks(Dimension dimension) const {
  return dimension == Dimension::Width ? hasPercentageColumnTracks
                                       : hasPercentageRowTracks;
}

TrackSizing::ItemConstraint TrackSizing::calculateItemConstraints(
    const GridItem& item,
    Dimension dimension) {
  float containingBlockWidth = YGUndefined;
  float containingBlockHeight = YGUndefined;
  if (dimension == Dimension::Width) {
    containingBlockHeight = crossAxisTrackSizes->areaSize(item);
  } else {
    containingBlockWidth = crossAxisTrackSizes->areaSize(item);
  }

  return calculateItemConstraints(
      item, containingBlockWidth, containingBlockHeight);
}

TrackSizing::ItemConstraint TrackSizing::calculateItemConstraints(
    const GridItem& item,
    float containingBlockWidth,
    float containingBlockHeight) {
  auto availableWidth = YGUndefined;
  auto availableHeight = YGUndefined;
  auto itemWidthSizingMode = SizingMode::MaxContent;
  auto itemHeightSizingMode = SizingMode::MaxContent;
  auto hasDefiniteWidth =
      item.node->hasDefiniteLength(Dimension::Width, containingBlockWidth);
  auto hasDefiniteHeight =
      item.node->hasDefiniteLength(Dimension::Height, containingBlockHeight);

  if (yoga::isDefined(containingBlockWidth)) {
    itemWidthSizingMode = SizingMode::FitContent;
    availableWidth = containingBlockWidth;
  }

  if (yoga::isDefined(containingBlockHeight)) {
    itemHeightSizingMode = SizingMode::FitContent;
    availableHeight = containingBlockHeight;
  }

  const auto marginInline = item.node->style().computeMarginForAxis(
      FlexDirection::Row, containingBlockWidth);
  if (hasDefiniteWidth) {
    itemWidthSizingMode = SizingMode::StretchFit;
    auto resolvedWidth = item.node
                             ->getResolvedDimension(
                                 direction,
                                 Dimension::Width,
                                 containingBlockWidth,
                                 containingBlockWidth)
                             .unwrap();
    resolvedWidth = boundAxis(
        item.node,
        FlexDirection::Row,
        direction,
        resolvedWidth,
        containingBlockWidth,
        containingBlockWidth);
    availableWidth = resolvedWidth + marginInline;
  }

  const auto marginBlock = item.node->style().computeMarginForAxis(
      FlexDirection::Column, containingBlockWidth);
  if (hasDefiniteHeight) {
    itemHeightSizingMode = SizingMode::StretchFit;
    auto resolvedHeight = item.node
                              ->getResolvedDimension(
                                  direction,
                                  Dimension::Height,
                                  containingBlockHeight,
                                  containingBlockWidth)
                              .unwrap();
    resolvedHeight = boundAxis(
        item.node,
        FlexDirection::Column,
        direction,
        resolvedHeight,
        containingBlockHeight,
        containingBlockWidth);
    availableHeight = resolvedHeight + marginBlock;
  }

  // Treat an item without a definite size as having the size of its grid
  // area, which it stretches to fill.
  const auto& itemStyle = item.node->style();

  if (yoga::isDefined(containingBlockWidth) && !hasDefiniteWidth) {
    itemWidthSizingMode = SizingMode::StretchFit;
    availableWidth = containingBlockWidth;
  }

  if (yoga::isDefined(containingBlockHeight) && !hasDefiniteHeight) {
    itemHeightSizingMode = SizingMode::StretchFit;
    availableHeight = containingBlockHeight;
  }

  if (itemStyle.aspectRatio().isDefined() &&
      !yoga::inexactEquals(itemStyle.aspectRatio().unwrap(), 0.0f)) {
    const float aspectRatio = itemStyle.aspectRatio().unwrap();
    if (itemWidthSizingMode == SizingMode::StretchFit &&
        itemHeightSizingMode == SizingMode::StretchFit) {
      if (!hasDefiniteWidth && !hasDefiniteHeight) {
        auto resolvedWidth = (availableHeight - marginBlock) * aspectRatio;
        resolvedWidth = boundAxis(
            item.node,
            FlexDirection::Row,
            direction,
            resolvedWidth,
            containingBlockWidth,
            containingBlockWidth);
        availableWidth = resolvedWidth + marginInline;
      }
    } else if (
        itemWidthSizingMode == SizingMode::StretchFit &&
        itemHeightSizingMode != SizingMode::StretchFit) {
      auto resolvedHeight = (availableWidth - marginInline) / aspectRatio;
      resolvedHeight = boundAxis(
          item.node,
          FlexDirection::Column,
          direction,
          resolvedHeight,
          containingBlockHeight,
          containingBlockWidth);
      availableHeight = resolvedHeight + marginBlock;
      itemHeightSizingMode = SizingMode::StretchFit;
    } else if (
        itemHeightSizingMode == SizingMode::StretchFit &&
        itemWidthSizingMode != SizingMode::StretchFit) {
      auto resolvedWidth = (availableHeight - marginBlock) * aspectRatio;
      resolvedWidth = boundAxis(
          item.node,
          FlexDirection::Row,
          direction,
          resolvedWidth,
          containingBlockWidth,
          containingBlockWidth);
      availableWidth = resolvedWidth + marginInline;
      itemWidthSizingMode = SizingMode::StretchFit;
    }
  }

  constrainMaxSizeForMode(
      item.node,
      direction,
      FlexDirection::Row,
      containingBlockWidth,
      containingBlockWidth,
      &itemWidthSizingMode,
      &availableWidth);
  constrainMaxSizeForMode(
      item.node,
      direction,
      FlexDirection::Column,
      containingBlockHeight,
      containingBlockWidth,
      &itemHeightSizingMode,
      &availableHeight);

  return ItemConstraint{
      .width = availableWidth,
      .height = availableHeight,
      .widthSizingMode = itemWidthSizingMode,
      .heightSizingMode = itemHeightSizingMode,
      .containingBlockWidth = containingBlockWidth,
      .containingBlockHeight = containingBlockHeight};
}

void TrackSizing::computeItemTrackCrossingFlags() {
  for (auto& item : gridItems) {
    item.crossesFlexibleColumn = false;
    item.crossesFlexibleRow = false;

    for (size_t i = item.columnStart; i < item.columnEnd; i++) {
      if (isFlexibleSizingFunction(
              columnTracks[i].trackSize.maxSizingFunction)) {
        item.crossesFlexibleColumn = true;
      }
    }

    for (size_t i = item.rowStart; i < item.rowEnd; i++) {
      if (isFlexibleSizingFunction(rowTracks[i].trackSize.maxSizingFunction)) {
        item.crossesFlexibleRow = true;
      }
    }
  }
}

TrackSizing::CrossAxisTrackSizes TrackSizing::fixedRowSizes(float gap) const {
  CrossAxisTrackSizes sizes{
      .dimension = Dimension::Height, .trackSizes = {}, .gap = gap};
  sizes.trackSizes.reserve(rowTracks.size());
  for (const auto& track : rowTracks) {
    const auto& maxSizingFunction = track.trackSize.maxSizingFunction;
    sizes.trackSizes.push_back(
        isFixedSizingFunction(maxSizingFunction, containerInnerHeight)
            ? maxSizingFunction.resolve(containerInnerHeight).unwrap()
            : YGUndefined);
  }
  return sizes;
}

TrackSizing::CrossAxisTrackSizes TrackSizing::baseSizes(
    Dimension dimension,
    float gap) const {
  const auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  CrossAxisTrackSizes sizes{
      .dimension = dimension, .trackSizes = {}, .gap = gap};
  sizes.trackSizes.reserve(tracks.size());
  for (const auto& track : tracks) {
    sizes.trackSizes.push_back(track.baseSize);
  }
  return sizes;
}

float TrackSizing::CrossAxisTrackSizes::areaSize(const GridItem& item) const {
  const size_t start =
      dimension == Dimension::Width ? item.columnStart : item.rowStart;
  const size_t end =
      dimension == Dimension::Width ? item.columnEnd : item.rowEnd;
  float size = 0.0f;
  for (size_t i = start; i < end && i < trackSizes.size(); i++) {
    if (yoga::isUndefined(trackSizes[i])) {
      return YGUndefined;
    }
    size += trackSizes[i];
    if (i < end - 1) {
      size += gap;
    }
  }
  return size;
}

} // namespace facebook::yoga
