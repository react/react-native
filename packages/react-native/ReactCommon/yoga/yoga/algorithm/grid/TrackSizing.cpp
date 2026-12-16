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
  // 1. First, the track sizing algorithm is used to resolve the sizes of the
  // grid columns.
  runTrackSizing(Dimension::Width);
  // 2. Next, the track sizing algorithm resolves the sizes of the grid rows.
  runTrackSizing(Dimension::Height);
}

// 11.3. Track Sizing Algorithm
// https://www.w3.org/TR/css-grid-1/#algo-track-sizing
void TrackSizing::runTrackSizing(Dimension dimension) {
  // Step 1: Initialize Track Sizes
  initializeTrackSizes(dimension);
}

// 11.4 Initialize Track Sizes
// https://www.w3.org/TR/css-grid-1/#algo-init
// Also records whether the axis has a percentage track

void TrackSizing::initializeTrackSizes(Dimension dimension) {
  auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  auto containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                     : containerInnerHeight;
  bool& hasPercentageTracks = dimension == Dimension::Width
      ? hasPercentageColumnTracks
      : hasPercentageRowTracks;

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
    } else if (isFlexibleSizingFunction(track.trackSize.maxSizingFunction)) {
      track.growthLimit = INFINITY;
    } else {
      // A maximum of no known kind does not limit the track
      track.growthLimit = INFINITY;
    }

    // In all cases, if the growth limit is less than the base size, increase
    // the growth limit to match the base size.
    if (track.growthLimit < track.baseSize) {
      track.growthLimit = track.baseSize;
    }
  }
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

} // namespace facebook::yoga
