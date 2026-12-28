/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/algorithm/grid/TrackSizing.h>

#include <yoga/algorithm/Align.h>
#include <yoga/algorithm/Baseline.h>
#include <yoga/algorithm/BoundAxis.h>
#include <yoga/algorithm/CalculateLayout.h>
#include <yoga/algorithm/grid/GridLayout.h>
#include <yoga/numeric/Comparison.h>
#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

namespace facebook::yoga {

namespace {

// The flex factor of a flexible track, or undefined for any other track
float flexFactor(const GridTrack& track) {
  const auto& maxSizingFunction = track.trackSize.maxSizingFunction;
  return maxSizingFunction.isStretch() ? maxSizingFunction.value().unwrap()
                                       : YGUndefined;
}

} // namespace

// 11.1. Grid Sizing Algorithm
// https://www.w3.org/TR/css-grid-1/#algo-grid-sizing

void TrackSizing::runGridSizingAlgorithm() {
  computeItemTrackCrossingFlags();

  // 1. First, the track sizing algorithm is used to resolve the sizes of the
  // grid columns.
  auto rowHeightFromFixedTracks =
      fixedRowSizes(calculateEffectiveRowGapForEstimation());
  runTrackSizing(Dimension::Width, rowHeightFromFixedTracks);

  // 2. Next, the track sizing algorithm resolves the sizes of the grid rows.
  auto columnWidthFromBaseSizes = baseSizes(
      Dimension::Width, calculateEffectiveGapFromBaseSizes(Dimension::Width));
  runTrackSizing(Dimension::Height, columnWidthFromBaseSizes);

  // 3. Size the columns again if the row sizes of step 2 changed the
  // min-content contribution of an item, which they do when its width follows
  // from its height.
  {
    auto rowHeightFromBaseSizes = baseSizes(
        Dimension::Height,
        calculateEffectiveGapFromBaseSizes(Dimension::Height));
    if (contributionsChanged(
            Dimension::Width,
            rowHeightFromFixedTracks,
            rowHeightFromBaseSizes)) {
      runTrackSizing(Dimension::Width, rowHeightFromBaseSizes);
      // 4. Size the rows again if the new column sizes changed a contribution
      auto newColumnWidthFromBaseSizes = baseSizes(
          Dimension::Width,
          calculateEffectiveGapFromBaseSizes(Dimension::Width));
      if (contributionsChanged(
              Dimension::Height,
              columnWidthFromBaseSizes,
              newColumnWidthFromBaseSizes)) {
        runTrackSizing(Dimension::Height, newColumnWidthFromBaseSizes);
      }
    }
  }
}

void TrackSizing::runTrackSizingInOneAxis(Dimension dimension) {
  // Items that stack along the other axis share no baseline
  alignsBaselines = false;
  computeItemTrackCrossingFlags();

  const auto& crossAxisTracks =
      dimension == Dimension::Width ? rowTracks : columnTracks;
  const CrossAxisTrackSizes unknownSizes{
      .dimension =
          dimension == Dimension::Width ? Dimension::Height : Dimension::Width,
      .trackSizes = std::vector<float>(crossAxisTracks.size(), YGUndefined),
      .gap = 0.0f};
  runTrackSizing(dimension, unknownSizes);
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
  if (dimension == Dimension::Width) {
    minContentWidth = getTotalBaseSize(Dimension::Width);
  }
  // Step 3: Maximize Track Sizes
  maximizeTrackSizes(dimension);
  // Step 4: Expand Flexible Tracks
  expandFlexibleTracks(dimension);
  // Step 5: Stretch Auto Tracks
  stretchAutoTracks(dimension);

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
  hasFlexibleTracks = false;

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
      hasFlexibleTracks = true;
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

  // Step 1: Shim baseline-aligned items (only for height dimension i.e.
  // align-items/align-self)
  if (dimension == Dimension::Height && alignsBaselines) {
    shimBaselineAlignedItems();
  }

  // Skip the step when every track has a fixed size
  if (hasOnlyFixedTracks) {
    return;
  }

  // Step 2. and Step 3 Increase sizes to accommodate spanning items
  accommodateSpanningItemsCrossingContentSizedTracks(dimension);
  // Step 4. Increase sizes to accommodate spanning items crossing flexible
  // tracks
  accommodateSpanningItemsCrossingFlexibleTracks(dimension);
  // Step 5. If any track still has an infinite growth limit (because, for
  // example, it had no items placed in it or it is a flexible track), set its
  // growth limit to its base size.
  for (auto& track : tracks) {
    if (track.growthLimit == INFINITY) {
      track.growthLimit = track.baseSize;
    }
  }
}

// https://www.w3.org/TR/css-grid-1/#algo-baseline-shims

void TrackSizing::shimBaselineAlignedItems() {
  // An item with an auto margin in the block axis is not aligned: the margin
  // takes the free space (css-grid-1 §10.2)
  const auto isBaselineAligned = [this](const GridItem& item) {
    const auto& style = item.node->style();
    return resolveChildAlignment(node, item.node) == Align::Baseline &&
        !style.inlineStartMarginIsAuto(FlexDirection::Column, direction) &&
        !style.inlineEndMarginIsAuto(FlexDirection::Column, direction);
  };
  if (std::none_of(gridItems.begin(), gridItems.end(), isBaselineAligned)) {
    return;
  }

  // The distance from the top of each item's margin box to its baseline,
  // undefined for an item that does not take part, and the largest distance
  // among the items that start in each row, which share a baseline
  // (css-align-3 §9.2). A negative margin can make every distance of a row
  // negative, so the largest starts below any of them.
  std::vector<float> itemBaselines(gridItems.size(), YGUndefined);
  std::vector<float> rowBaselines(rowTracks.size(), -INFINITY);

  for (size_t i = 0; i < gridItems.size(); i++) {
    const auto& item = gridItems[i];
    if (!isBaselineAligned(item) || itemSizeDependsOnIntrinsicTracks(item)) {
      continue;
    }

    auto itemConstraints = calculateItemConstraints(
        item, crossAxisTrackSizes->areaSize(item), YGUndefined);

    calculateLayoutInternal(
        item.node,
        itemConstraints.width,
        itemConstraints.height,
        direction,
        itemConstraints.widthSizingMode,
        itemConstraints.heightSizingMode,
        itemConstraints.containingBlockWidth,
        itemConstraints.containingBlockHeight,
        true,
        LayoutPassReason::kGridLayout,
        layoutMarkerData,
        depth,
        generationCount);

    itemBaselines[i] = calculateBaseline(item.node) +
        item.node->style().computeInlineStartMargin(
            FlexDirection::Column,
            direction,
            itemConstraints.containingBlockWidth);
    rowBaselines[item.rowStart] =
        std::max(rowBaselines[item.rowStart], itemBaselines[i]);
  }

  for (size_t i = 0; i < gridItems.size(); i++) {
    if (yoga::isDefined(itemBaselines[i])) {
      gridItems[i].baselineShim =
          rowBaselines[gridItems[i].rowStart] - itemBaselines[i];
    }
  }
}

// https://www.w3.org/TR/css-grid-1/#algo-single-span-items
// https://www.w3.org/TR/css-grid-1/#algo-spanning-items

void TrackSizing::accommodateSpanningItemsCrossingContentSizedTracks(
    Dimension dimension) {
  if (!hasIntrinsicTracks) {
    return;
  }
  auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  auto containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                     : containerInnerHeight;
  auto sizingMode =
      dimension == Dimension::Width ? widthSizingMode : heightSizingMode;

  auto startIndexKey = dimension == Dimension::Width ? &GridItem::columnStart
                                                     : &GridItem::rowStart;
  auto endIndexKey =
      dimension == Dimension::Width ? &GridItem::columnEnd : &GridItem::rowEnd;

  // 2. Size tracks to fit non-spanning items (span = 1 items)
  // https://www.w3.org/TR/css-grid-1/#algo-single-span-items
  std::vector<size_t> spanningItemIndices;
  spanningItemIndices.reserve(gridItems.size());
  for (size_t index = 0; index < gridItems.size(); index++) {
    const auto& item = gridItems[index];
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
        float contribution = sizingMode == SizingMode::MaxContent
            ? limitedMinContentContribution(item, dimension, itemConstraints)
            : minimumContribution(item, dimension, itemConstraints);
        track.baseSize = std::max(track.baseSize, contribution);
      }
      // For max-content minimums:
      else if (track.trackSize.minSizingFunction.isMaxContent()) {
        track.baseSize = std::max(
            track.baseSize,
            maxContentContribution(item, dimension, itemConstraints));
      }

      // For max-content maximums:
      if (isMaxContentMaximum(
              track.trackSize.maxSizingFunction, containerSize)) {
        float contribution =
            maxContentContribution(item, dimension, itemConstraints);
        if (track.growthLimit == INFINITY) {
          track.growthLimit = contribution;
        } else {
          track.growthLimit = std::max(track.growthLimit, contribution);
        }
        // For fit-content() maximums, furthermore clamp this growth limit by
        // the fit-content() argument.
        clampGrowthLimitToFitContent(track);
      }
      // In all cases, if a track's growth limit is now less than its base
      // size, increase the growth limit to match the base size.
      if (track.growthLimit < track.baseSize) {
        track.growthLimit = track.baseSize;
      }
    } else {
      spanningItemIndices.push_back(index);
    }
  }

  // 3. Increase sizes to accommodate spanning items crossing content-sized
  // tracks: https://www.w3.org/TR/css-grid-1/#algo-spanning-items
  if (spanningItemIndices.empty()) {
    return;
  }

  std::sort(
      spanningItemIndices.begin(),
      spanningItemIndices.end(),
      [&](size_t i, size_t j) {
        const auto& a = gridItems[i];
        const auto& b = gridItems[j];
        return (a.*endIndexKey - a.*startIndexKey) <
            (b.*endIndexKey - b.*startIndexKey);
      });

  size_t previousSpan = 1;
  std::vector<ItemSizeContribution> itemsForIntrinsicMin;
  std::vector<ItemSizeContribution> itemsForMaxContentMin;
  std::vector<ItemSizeContribution> itemsForIntrinsicMax;
  std::vector<ItemSizeContribution> itemsForMaxContentMax;
  itemsForIntrinsicMin.reserve(spanningItemIndices.size());
  itemsForMaxContentMin.reserve(spanningItemIndices.size());
  itemsForIntrinsicMax.reserve(spanningItemIndices.size());
  itemsForMaxContentMax.reserve(spanningItemIndices.size());

  auto distributeSpaceToTracksForItemsWithTheSameSpan = [&]() {
    // Step 1: For intrinsic minimums
    if (!itemsForIntrinsicMin.empty()) {
      distributeExtraSpaceAcrossSpannedTracks(
          dimension,
          itemsForIntrinsicMin,
          AffectedSize::BaseSize,
          AffectedTracks::Intrinsic);
      itemsForIntrinsicMin.clear();
    }

    // Skip the step for content-based minimums, which needs min-content track
    // sizes

    // Step 3: For max-content minimums
    if (!itemsForMaxContentMin.empty()) {
      distributeExtraSpaceAcrossSpannedTracks(
          dimension,
          itemsForMaxContentMin,
          AffectedSize::BaseSize,
          AffectedTracks::MaxContent);
      itemsForMaxContentMin.clear();
    }

    // Step 4: If at this point any track's growth limit is now less than its
    // base size, increase its growth limit to match its base size
    for (auto& track : tracks) {
      if (track.growthLimit < track.baseSize) {
        track.growthLimit = track.baseSize;
      }

      // Reset the flag that step 5 sets for step 6
      // https://www.w3.org/TR/css-grid-1/#infinitely-growable
      track.infinitelyGrowable = false;
    }

    // Step 5: For intrinsic maximums
    if (!itemsForIntrinsicMax.empty()) {
      distributeExtraSpaceAcrossSpannedTracks(
          dimension,
          itemsForIntrinsicMax,
          AffectedSize::GrowthLimit,
          AffectedTracks::Intrinsic);
      itemsForIntrinsicMax.clear();
    }

    // Step 6: For max-content maximums. A fit-content() track takes no space
    // past its limit, so what its clamp takes back is distributed again among
    // the item's tracks that are not at their limits.
    if (!itemsForMaxContentMax.empty()) {
      auto affectedTracks = AffectedTracks::MaxContent;
      while (true) {
        distributeExtraSpaceAcrossSpannedTracks(
            dimension,
            itemsForMaxContentMax,
            AffectedSize::GrowthLimit,
            affectedTracks);
        bool clamped = false;
        for (auto& track : tracks) {
          const float growthLimit = track.growthLimit;
          clampGrowthLimitToFitContent(track);
          clamped = clamped || track.growthLimit != growthLimit;
        }
        if (!clamped) {
          break;
        }
        affectedTracks = AffectedTracks::MaxContentBelowFitContentLimit;
      }
      itemsForMaxContentMax.clear();
    }
  };

  for (const size_t index : spanningItemIndices) {
    const auto& item = gridItems[index];

    auto startIndex = item.*startIndexKey;
    auto endIndex = item.*endIndexKey;
    size_t span = endIndex - startIndex;

    if (span > previousSpan) {
      distributeSpaceToTracksForItemsWithTheSameSpan();
      previousSpan = span;
    }

    bool spansIntrinsicMinimum = false;
    bool spansMaxContentMinimum = false;
    bool spansIntrinsicMaximum = false;
    bool spansMaxContentMaximum = false;
    for (size_t i = startIndex; i < endIndex; i++) {
      spansIntrinsicMinimum =
          spansIntrinsicMinimum ||
          isIntrinsicSizingFunction(
              tracks[i].trackSize.minSizingFunction, containerSize);
      spansMaxContentMinimum = spansMaxContentMinimum ||
          tracks[i].trackSize.minSizingFunction.isMaxContent();
      spansIntrinsicMaximum =
          spansIntrinsicMaximum ||
          isIntrinsicSizingFunction(
              tracks[i].trackSize.maxSizingFunction, containerSize);
      spansMaxContentMaximum = spansMaxContentMaximum ||
          isMaxContentMaximum(tracks[i].trackSize.maxSizingFunction,
                              containerSize);
    }

    auto itemConstraints = calculateItemConstraints(item, dimension);
    if (spansIntrinsicMinimum) {
      auto minContribution = sizingMode == SizingMode::MaxContent
          ? limitedMinContentContribution(item, dimension, itemConstraints)
          : minimumContribution(item, dimension, itemConstraints);
      itemsForIntrinsicMin.push_back(
          {.item = &item, .sizeContribution = minContribution});
    }

    if (spansIntrinsicMaximum) {
      itemsForIntrinsicMax.push_back(
          {.item = &item,
           .sizeContribution =
               minContentContribution(item, dimension, itemConstraints)});
    }

    if (spansMaxContentMinimum || spansMaxContentMaximum) {
      const float maxContent =
          maxContentContribution(item, dimension, itemConstraints);
      if (spansMaxContentMinimum) {
        itemsForMaxContentMin.push_back(
            {.item = &item, .sizeContribution = maxContent});
      }
      if (spansMaxContentMaximum) {
        itemsForMaxContentMax.push_back(
            {.item = &item, .sizeContribution = maxContent});
      }
    }
  }

  // Process last span
  distributeSpaceToTracksForItemsWithTheSameSpan();
}

// https://www.w3.org/TR/css-grid-1/#algo-spanning-flex-items

void TrackSizing::accommodateSpanningItemsCrossingFlexibleTracks(
    Dimension dimension) {
  if (!hasFlexibleTracks) {
    return;
  }

  std::vector<ItemSizeContribution> itemsSpanningFlexible;
  itemsSpanningFlexible.reserve(gridItems.size());

  for (const auto& item : gridItems) {
    if (!item.crossesFlexibleTrack(dimension)) {
      continue;
    }

    auto itemConstraints = calculateItemConstraints(item, dimension);
    // Under a min- or max-content constraint the specification asks for the
    // limited min-content contribution here. Chrome uses the minimum
    // contribution under every constraint, which is what lets a `0fr` track
    // collapse to its items' minimum sizes.
    auto minContribution =
        minimumContribution(item, dimension, itemConstraints);
    itemsSpanningFlexible.push_back(
        {.item = &item, .sizeContribution = minContribution});
  }

  if (!itemsSpanningFlexible.empty()) {
    distributeSpaceToFlexibleTracksForItems(dimension, itemsSpanningFlexible);
  }
}

// https://www.w3.org/TR/css-grid-1/#extra-space

void TrackSizing::distributeExtraSpaceAcrossSpannedTracks(
    Dimension dimension,
    const std::vector<ItemSizeContribution>& gridItemSizeContributions,
    AffectedSize affectedSizeType,
    AffectedTracks affectedTracks) {
  auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  auto startIndexKey = dimension == Dimension::Width ? &GridItem::columnStart
                                                     : &GridItem::rowStart;
  auto endIndexKey =
      dimension == Dimension::Width ? &GridItem::columnEnd : &GridItem::rowEnd;
  auto containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                     : containerInnerHeight;
  auto gap = node->style().computeGapForDimension(dimension, containerSize);
  // The tracks an item affects are the ones it spans whose sizing function for
  // the affected size is of the kind the step names
  const auto isAffected = [&](const GridTrack& track) {
    if (affectedSizeType == AffectedSize::BaseSize) {
      const auto& minSizingFunction = track.trackSize.minSizingFunction;
      return affectedTracks == AffectedTracks::Intrinsic
          ? isIntrinsicSizingFunction(minSizingFunction, containerSize)
          : minSizingFunction.isMaxContent();
    }
    const auto& maxSizingFunction = track.trackSize.maxSizingFunction;
    switch (affectedTracks) {
      case AffectedTracks::Intrinsic:
        return isIntrinsicSizingFunction(maxSizingFunction, containerSize);
      case AffectedTracks::MaxContent:
        return isMaxContentMaximum(maxSizingFunction, containerSize);
      case AffectedTracks::MaxContentBelowFitContentLimit:
        return isMaxContentMaximum(maxSizingFunction, containerSize) &&
            !(maxSizingFunction.isFitContent() &&
              track.growthLimit >= maxSizingFunction.value().unwrap());
    }
    return false;
  };
  // Undefined for a track that no item affects
  std::vector<float> plannedIncrease(tracks.size(), YGUndefined);
  std::vector<float> itemIncurredIncrease(tracks.size(), 0.0f);
  std::vector<bool> frozen(tracks.size(), false);

  // 2. For each accommodated item, considering only tracks the item spans:
  for (const auto& itemSizeContribution : gridItemSizeContributions) {
    auto start = itemSizeContribution.item->*startIndexKey;
    auto end = std::min<size_t>(
        itemSizeContribution.item->*endIndexKey, tracks.size());
    size_t affectedCount = 0;
    size_t affectedWithIntrinsicMaximum = 0;
    // 2.1 Find the space to distribute
    float totalSpannedTracksSize = 0.0f;
    for (size_t i = start; i < end; i++) {
      auto& track = tracks[i];
      if (isAffected(track)) {
        affectedCount++;
        if (isIntrinsicSizingFunction(
                track.trackSize.maxSizingFunction, containerSize)) {
          affectedWithIntrinsicMaximum++;
        }
        // 1. Maintain separately for each affected track a planned increase,
        // initially set to 0.
        if (yoga::isUndefined(plannedIncrease[i])) {
          plannedIncrease[i] = 0.0f;
        }
      }
      itemIncurredIncrease[i] = 0.0f;
      frozen[i] = false;
      if (affectedSizeType == AffectedSize::BaseSize) {
        totalSpannedTracksSize += track.baseSize;
      } else {
        // For infinite growth limits, substitute the track's base size
        totalSpannedTracksSize +=
            track.growthLimit == INFINITY ? track.baseSize : track.growthLimit;
      }
      if (i < itemSizeContribution.item->*endIndexKey - 1) {
        // gaps are treated as tracks of fixed size. Item can span over gaps.
        totalSpannedTracksSize += gap;
      }
    }
    size_t frozenCount = 0;

    float spaceToDistribute = std::max(
        0.0f, itemSizeContribution.sizeContribution - totalSpannedTracksSize);

    // 2.2. Distribute space up to limits
    while (frozenCount < affectedCount && spaceToDistribute > 0.0f &&
           !yoga::inexactEquals(spaceToDistribute, 0.0f)) {
      auto distributionPerTrack =
          spaceToDistribute / static_cast<float>(affectedCount - frozenCount);

      for (size_t i = start; i < end; i++) {
        auto* track = &tracks[i];
        if (!isAffected(*track) || frozen[i]) {
          continue;
        }

        float limit;
        float affectedSize;

        if (affectedSizeType == AffectedSize::BaseSize) {
          affectedSize = track->baseSize;
          limit = track->growthLimit;
        } else {
          affectedSize = track->growthLimit;
          limit = INFINITY;

          // Freeze only when the growth limit is finite and the track is
          // not marked infinitely growable
          if (affectedSize != INFINITY && !track->infinitelyGrowable) {
            frozen[i] = true;
            frozenCount++;
            continue;
          }
        }

        if (affectedSize + distributionPerTrack + itemIncurredIncrease[i] >
            limit) {
          frozen[i] = true;
          frozenCount++;
          auto increase = limit - affectedSize - itemIncurredIncrease[i];
          itemIncurredIncrease[i] += increase;
          spaceToDistribute -= increase;
        } else {
          itemIncurredIncrease[i] += distributionPerTrack;
          spaceToDistribute -= distributionPerTrack;
        }
      }
    }

    // 2.3. Distribute space to non-affected tracks:
    // Currently, browsers do not implement this step.
    // https://github.com/w3c/csswg-drafts/issues/3648

    // 2.4. Distribute space beyond limits, to the affected tracks with an
    // intrinsic maximum, or to all affected tracks if there are none
    const bool onlyIntrinsicMaximum = affectedWithIntrinsicMaximum > 0;
    const size_t growingCount =
        onlyIntrinsicMaximum ? affectedWithIntrinsicMaximum : affectedCount;
    while (spaceToDistribute > 0.0f &&
           !yoga::inexactEquals(spaceToDistribute, 0.0f) && growingCount > 0) {
      auto distributionPerTrack =
          spaceToDistribute / static_cast<float>(growingCount);
      for (size_t i = start; i < end; i++) {
        if (!isAffected(tracks[i]) ||
            (onlyIntrinsicMaximum &&
             !isIntrinsicSizingFunction(
                 tracks[i].trackSize.maxSizingFunction, containerSize))) {
          continue;
        }
        itemIncurredIncrease[i] += distributionPerTrack;
        spaceToDistribute -= distributionPerTrack;
      }
    }

    // 2.5. For each affected track, if the track's item-incurred increase is
    // larger than the track's planned increase set the track's planned
    // increase to that value.
    for (size_t i = start; i < end; i++) {
      if (isAffected(tracks[i]) &&
          itemIncurredIncrease[i] > plannedIncrease[i]) {
        plannedIncrease[i] = itemIncurredIncrease[i];
      }
    }
  }

  // 3. Update the tracks affected sizes
  for (size_t i = 0; i < tracks.size(); i++) {
    if (yoga::isUndefined(plannedIncrease[i])) {
      continue;
    }
    auto* track = &tracks[i];
    const float increase = plannedIncrease[i];
    if (affectedSizeType == AffectedSize::BaseSize) {
      track->baseSize += increase;
    } else {
      if (track->growthLimit == INFINITY) {
        track->growthLimit = track->baseSize + increase;
        track->infinitelyGrowable = true;
      } else {
        track->growthLimit += increase;
      }
    }
  }
}

// https://www.w3.org/TR/css-grid-1/#extra-space
// Shares what each item needs among the flexible tracks it crosses, by flex
// factor. Only base sizes grow, and no track has a limit.

void TrackSizing::distributeSpaceToFlexibleTracksForItems(
    Dimension dimension,
    const std::vector<ItemSizeContribution>& gridItemSizeContributions) {
  auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  auto containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                     : containerInnerHeight;
  auto gap = node->style().computeGapForDimension(dimension, containerSize);
  auto startIndexKey = dimension == Dimension::Width ? &GridItem::columnStart
                                                     : &GridItem::rowStart;
  auto endIndexKey =
      dimension == Dimension::Width ? &GridItem::columnEnd : &GridItem::rowEnd;

  const auto affectedFlexFactor = [&](const GridTrack& track) {
    return isIntrinsicSizingFunction(
               track.trackSize.minSizingFunction, containerSize)
        ? flexFactor(track)
        : YGUndefined;
  };

  // Zero for a track that no item affects
  std::vector<float> plannedIncrease(tracks.size(), 0.0f);

  for (const auto& itemSizeContribution : gridItemSizeContributions) {
    auto start = itemSizeContribution.item->*startIndexKey;
    auto end = std::min<size_t>(
        itemSizeContribution.item->*endIndexKey, tracks.size());
    float totalSpannedTracksSize = 0.0f;
    float sumOfFlexFactors = 0.0f;
    size_t flexibleCount = 0;
    for (size_t i = start; i < end; i++) {
      totalSpannedTracksSize += tracks[i].baseSize;
      if (i < itemSizeContribution.item->*endIndexKey - 1) {
        // gaps are treated as tracks of fixed size. Item can span over gaps.
        totalSpannedTracksSize += gap;
      }
      const float factor = affectedFlexFactor(tracks[i]);
      if (yoga::isDefined(factor)) {
        sumOfFlexFactors += factor;
        flexibleCount++;
      }
    }

    float spaceToDistribute = std::max(
        0.0f, itemSizeContribution.sizeContribution - totalSpannedTracksSize);

    for (size_t i = start; i < end; i++) {
      const float factor = affectedFlexFactor(tracks[i]);
      if (yoga::isUndefined(factor)) {
        continue;
      }
      // Share by ratio whenever the factors sum to more than zero, as Chrome
      // does; css-grid-1 §11.5 step 4 shares part of it equally when they sum
      // to less than 1. Share equally when every factor is zero.
      const float increase = sumOfFlexFactors > 0.0f
          ? spaceToDistribute * factor / sumOfFlexFactors
          : spaceToDistribute / static_cast<float>(flexibleCount);
      plannedIncrease[i] = std::max(plannedIncrease[i], increase);
    }
  }

  for (size_t i = 0; i < tracks.size(); i++) {
    tracks[i].baseSize += plannedIncrease[i];
  }
}

// 11.6. Maximize Tracks
// https://www.w3.org/TR/css-grid-1/#algo-grow-tracks

void TrackSizing::maximizeTrackSizes(Dimension dimension) {
  // Skip the step when every track has a fixed size
  if (hasOnlyFixedTracks) {
    return;
  }

  auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  auto containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                     : containerInnerHeight;
  auto sizingMode =
      dimension == Dimension::Width ? widthSizingMode : heightSizingMode;

  // Under a max-content constraint the free space is infinite, so each track
  // takes its growth limit. No growth limit is infinite here: the last step of
  // resolveIntrinsicTrackSizes set those to the base size.
  //
  // A grid container's auto block size is its max-content size (css-grid-1
  // §5.2), so under either constraint the rows grow to their limits, whatever
  // the available height. That holds when the container has a max-height
  // too: §11.6 would size the rows again within it, but Chrome and WebKit do
  // not, and let them overflow.
  //
  // A fit-content width is the max-content width clamped by the available
  // width. The columns grow to their limits to find the max-content width,
  // and fill the width once the container has clamped it.
  if (sizingMode == SizingMode::MaxContent ||
      (sizingMode == SizingMode::FitContent &&
       (dimension == Dimension::Height || yoga::isUndefined(containerSize)))) {
    for (auto& track : tracks) {
      track.baseSize = track.growthLimit;
    }
    return;
  }

  if (yoga::isUndefined(containerSize)) {
    return;
  }

  // Distribute the free space equally to the base sizes, freezing each track
  // as it reaches its growth limit and continuing with the others
  float extraSpace =
      std::max(0.0f, containerSize - getTotalBaseSize(dimension));
  std::vector<bool> frozen(tracks.size(), false);
  size_t frozenCount = 0;

  while (frozenCount < tracks.size() && extraSpace > 0.0f &&
         !yoga::inexactEquals(extraSpace, 0.0f)) {
    auto distributionPerTrack =
        extraSpace / static_cast<float>(tracks.size() - frozenCount);

    for (size_t i = 0; i < tracks.size(); i++) {
      auto& track = tracks[i];
      if (frozen[i]) {
        continue;
      }

      if (track.baseSize + distributionPerTrack > track.growthLimit) {
        auto increase = std::max(0.0f, track.growthLimit - track.baseSize);
        track.baseSize += increase;
        extraSpace -= increase;
        frozen[i] = true;
        frozenCount++;
      } else {
        track.baseSize += distributionPerTrack;
        extraSpace -= distributionPerTrack;
      }
    }
  }
}

// 11.7. Expand Flexible Tracks
// https://www.w3.org/TR/css-grid-1/#algo-flex-tracks

void TrackSizing::expandFlexibleTracks(Dimension dimension) {
  if (!hasFlexibleTracks) {
    return;
  }

  auto& gridTracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  auto containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                     : containerInnerHeight;

  float flexFraction = 0.0f;
  std::vector<bool> treatedAsInflexible(gridTracks.size(), false);
  // With definite free space, the flex fraction is the size of an fr over all
  // the tracks, with the container's size as the space to fill.
  if (yoga::isDefined(containerSize)) {
    flexFraction = findFrSize(
        dimension, 0, gridTracks.size(), containerSize, treatedAsInflexible);
  }
  // With indefinite free space, the flex fraction is the largest of each
  // flexible track's base size over its flex factor, counting a factor below
  // 1 as 1, and of the size of an fr for each item that crosses a flexible
  // track, over the tracks it crosses, with the item's max-content
  // contribution as the space to fill.
  else {
    for (const auto& track : gridTracks) {
      const float factor = flexFactor(track);
      if (yoga::isDefined(factor)) {
        flexFraction = std::max(
            flexFraction,
            factor > 1.0f ? track.baseSize / factor : track.baseSize);
      }
    }

    for (const auto& item : gridItems) {
      if (!item.crossesFlexibleTrack(dimension)) {
        continue;
      }
      auto itemConstraints = calculateItemConstraints(item, dimension);
      flexFraction = std::max(
          flexFraction,
          findFrSize(
              dimension,
              dimension == Dimension::Width ? item.columnStart : item.rowStart,
              dimension == Dimension::Width ? item.columnEnd : item.rowEnd,
              maxContentContribution(item, dimension, itemConstraints),
              treatedAsInflexible));
    }
  }

  // Give each flexible track its flex factor times the flex fraction, if that
  // is more than its base size
  for (auto& track : gridTracks) {
    const float factor = flexFactor(track);
    if (yoga::isDefined(factor)) {
      track.baseSize = std::max(track.baseSize, flexFraction * factor);
    }
  }
}

// 11.7.1. Find the Size of an fr
// https://www.w3.org/TR/css-grid-1/#algo-find-fr-size

float TrackSizing::findFrSize(
    Dimension dimension,
    size_t startIndex,
    size_t endIndex,
    float spaceToFill,
    std::vector<bool>& treatedAsInflexible) {
  auto containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                     : containerInnerHeight;
  auto gap = node->style().computeGapForDimension(dimension, containerSize);
  auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  // The flexible tracks that an earlier pass found too small for their base
  // size, which the algorithm then treats as inflexible
  std::fill(
      treatedAsInflexible.begin() + static_cast<ptrdiff_t>(startIndex),
      treatedAsInflexible.begin() + static_cast<ptrdiff_t>(endIndex),
      false);

  while (true) {
    // Let leftover space be the space to fill minus the base sizes of the
    // non-flexible grid tracks, and flex factor sum be the sum of the flex
    // factors of the flexible tracks.
    auto leftoverSpace = spaceToFill;
    auto flexFactorSum = 0.0f;
    for (size_t i = startIndex; i < endIndex; i++) {
      if (i < endIndex - 1) {
        // A gap is treated as a non-flexible track
        leftoverSpace -= gap;
      }

      const float factor = flexFactor(tracks[i]);
      if (yoga::isUndefined(factor) || treatedAsInflexible[i]) {
        leftoverSpace -= tracks[i].baseSize;
      } else {
        flexFactorSum += factor;
      }
    }

    // If this value is less than 1, set it to 1 instead.
    if (flexFactorSum < 1.0f) {
      flexFactorSum = 1.0f;
    }

    // Let the hypothetical fr size be the leftover space divided by the flex
    // factor sum. If the product of the hypothetical fr size and a flexible
    // track's flex factor is less than the track's base size, restart this
    // algorithm treating all such tracks as inflexible.
    auto hypotheticalFrSize = leftoverSpace / flexFactorSum;
    bool restart = false;
    for (size_t i = startIndex; i < endIndex; i++) {
      const float factor = flexFactor(tracks[i]);
      if (yoga::isDefined(factor) && !treatedAsInflexible[i] &&
          hypotheticalFrSize * factor < tracks[i].baseSize) {
        treatedAsInflexible[i] = true;
        restart = true;
      }
    }

    if (!restart) {
      return hypotheticalFrSize;
    }
  }
}

// 11.8. Stretch auto Tracks
// https://www.w3.org/TR/css-grid-1/#algo-stretch
//
// The specification also stretches into a definite minimum size when the free
// space is indefinite. Grid layout sizes the tracks again once a minimum size
// has clamped the container, so that case arrives here with definite free
// space.

void TrackSizing::stretchAutoTracks(Dimension dimension) {
  const auto justifyContent = node->style().justifyContent();
  const auto alignContent = node->style().alignContent();
  const bool stretches = dimension == Dimension::Width
      ? justifyContent == Justify::Auto || justifyContent == Justify::Stretch
      : alignContent == Align::Auto || alignContent == Align::Stretch;
  if (!stretches || hasOnlyFixedTracks) {
    return;
  }

  auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  const float containerSize = dimension == Dimension::Width
      ? containerInnerWidth
      : containerInnerHeight;
  const auto hasAutoMax = [containerSize](const GridTrack& track) {
    return isAutoSizingFunction(
        track.trackSize.maxSizingFunction, containerSize);
  };
  const auto autoTrackCount =
      std::count_if(tracks.begin(), tracks.end(), hasAutoMax);
  const float freeSpace = calculateFreeSpace(dimension);
  if (autoTrackCount == 0 || !yoga::isDefined(freeSpace)) {
    return;
  }

  const float share = freeSpace / static_cast<float>(autoTrackCount);
  for (auto& track : tracks) {
    if (hasAutoMax(track)) {
      track.baseSize += share;
    }
  }
}

// https://www.w3.org/TR/css-grid-1/#free-space

float TrackSizing::calculateFreeSpace(Dimension dimension) {
  float freeSpace = YGUndefined;
  auto containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                     : containerInnerHeight;
  if (yoga::isDefined(containerSize)) {
    auto totalBaseSize = getTotalBaseSize(dimension);
    freeSpace = std::max(0.0f, containerSize - totalBaseSize);
  }

  return freeSpace;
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
      depth,
      generationCount);

  return item.node->getLayout().measuredDimension(dimension);
}

// There are 4 size contribution types used for intrinsic track sizing
// 1. minContentContribution - item's min-content size + margins
// 2. maxContentContribution - item's max-content size + margins
// 3. minimumContribution - the outer size with the item's minimum size as
// its size
// 4. limitedMinContentContribution - min-content clamped by fixed track
// limits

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

  if (dimension == Dimension::Height) {
    contribution += item.baselineShim;
  }
  return contribution;
}

// Minimum contribution: the smallest outer size the item can have
// https://www.w3.org/TR/css-grid-1/#minimum-contribution

float TrackSizing::minimumContribution(
    const GridItem& item,
    Dimension dimension,
    const ItemConstraint& itemConstraints) {
  auto containingBlockSize = dimension == Dimension::Width
      ? itemConstraints.containingBlockWidth
      : itemConstraints.containingBlockHeight;

  auto marginForAxis = item.node->style().computeMarginForAxis(
      dimension == Dimension::Width ? FlexDirection::Row
                                    : FlexDirection::Column,
      itemConstraints.containingBlockWidth);

  auto preferredSize = item.node->style().dimension(dimension);
  auto minSize = item.node->style().minDimension(dimension);

  // An item with a definite size contributes its content size
  if (!preferredSize.isAuto() && !preferredSize.isPercent()) {
    return minContentContribution(item, dimension, itemConstraints);
  }

  float minimumSize = 0.0f;
  if (minSize.isDefined() && !minSize.isAuto()) {
    // As a border-box size, whatever the item's box-sizing
    minimumSize = item.node->style()
                      .resolvedMinDimension(
                          direction,
                          dimension,
                          containingBlockSize,
                          itemConstraints.containingBlockWidth)
                      .unwrap();
  } else {
    minimumSize = automaticMinimumSize(item, dimension, itemConstraints);
  }

  // The contribution is an outer size, and a box is no smaller than its
  // padding and border, whatever its minimum size
  float contribution =
      yoga::maxOrDefined(
          minimumSize,
          paddingAndBorderForAxis(
              item.node,
              dimension == Dimension::Width ? FlexDirection::Row
                                            : FlexDirection::Column,
              direction,
              itemConstraints.containingBlockWidth)) +
      marginForAxis;

  // The baseline shim is not added here: Chrome leaves it out of a minimum
  // that does not come from the item's content
  return contribution;
}

// https://www.w3.org/TR/css-grid-1/#min-size-auto

float TrackSizing::automaticMinimumSize(
    const GridItem& item,
    Dimension dimension,
    const ItemConstraint& itemConstraints) {
  const auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  size_t startIndex =
      dimension == Dimension::Width ? item.columnStart : item.rowStart;
  size_t endIndex =
      dimension == Dimension::Width ? item.columnEnd : item.rowEnd;

  // The automatic minimum size is the content-based minimum if the item is not
  // a scroll container, spans a track with an auto minimum, and, when it spans
  // several tracks, spans no flexible one. Otherwise it is zero.
  auto overflow = item.node->style().overflow();
  if (overflow == Overflow::Scroll || overflow == Overflow::Hidden) {
    return 0.0f;
  }

  bool spansAutoMinTrack = false;
  for (size_t i = startIndex; i < endIndex; i++) {
    // TODO: Treat a percentage track of an indefinite container as auto here
    // too (css-grid-1 §7.2.1)
    if (tracks[i].trackSize.minSizingFunction.isAuto()) {
      spansAutoMinTrack = true;
      break;
    }
  }
  if (!spansAutoMinTrack) {
    return 0.0f;
  }

  if ((endIndex - startIndex) > 1 && item.crossesFlexibleTrack(dimension)) {
    return 0.0f;
  }

  return contentBasedMinimum(item, dimension, itemConstraints);
}

// https://www.w3.org/TR/css-grid-1/#content-based-minimum-size

float TrackSizing::contentBasedMinimum(
    const GridItem& item,
    Dimension dimension,
    const ItemConstraint& itemConstraints) {
  const float baselineShim =
      dimension == Dimension::Height ? item.baselineShim : 0.0f;
  float result = measureItem(item, dimension, itemConstraints);
  auto fixedLimit = computeFixedTracksLimit(item, dimension);
  if (yoga::isDefined(fixedLimit)) {
    // Limit the size to the grid area less the margins and baseline shim when
    // every track the item spans has a fixed maximum
    const float margin = item.node->style().computeMarginForAxis(
        dimension == Dimension::Width ? FlexDirection::Row
                                      : FlexDirection::Column,
        itemConstraints.containingBlockWidth);
    const float minimumBorderBoxSize = baselineShim == 0.0f
        ? 0.0f
        : item.node->style().computePaddingAndBorderForDimension(
              direction, dimension, itemConstraints.containingBlockWidth);
    result = std::min(
        result,
        std::max(minimumBorderBoxSize, fixedLimit - margin - baselineShim));
  }
  return result + baselineShim;
}

// https://www.w3.org/TR/css-grid-1/#limited-contribution

float TrackSizing::limitedMinContentContribution(
    const GridItem& item,
    Dimension dimension,
    const ItemConstraint& itemConstraints) {
  auto fixedLimit =
      computeFixedTracksLimit(item, dimension, /*fitContentIsFixed*/ true);
  auto minContent = minContentContribution(item, dimension, itemConstraints);
  auto minimum = minimumContribution(item, dimension, itemConstraints);

  if (yoga::isDefined(fixedLimit)) {
    return std::max(std::min(minContent, fixedLimit), minimum);
  }

  return std::max(minContent, minimum);
}

// The size of the tracks an item spans, with the gaps between them, if every
// one has a fixed maximum; undefined otherwise
float TrackSizing::computeFixedTracksLimit(
    const GridItem& item,
    Dimension dimension,
    bool fitContentIsFixed) {
  const auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;
  float containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                      : containerInnerHeight;
  size_t startIndex =
      dimension == Dimension::Width ? item.columnStart : item.rowStart;
  size_t endIndex =
      dimension == Dimension::Width ? item.columnEnd : item.rowEnd;
  auto gap = node->style().computeGapForDimension(dimension, containerSize);

  float limit = 0.0f;
  for (size_t i = startIndex; i < endIndex; i++) {
    const auto& maxSizingFunction = tracks[i].trackSize.maxSizingFunction;
    if (fitContentIsFixed && maxSizingFunction.isFitContent()) {
      limit += maxSizingFunction.value().unwrap();
    } else if (!isFixedSizingFunction(maxSizingFunction, containerSize)) {
      return YGUndefined;
    } else {
      limit += maxSizingFunction.resolve(containerSize).unwrap();
    }
    if (i < endIndex - 1) {
      limit += gap;
    }
  }
  return limit;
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
  return isAutoSizingFunction(sizingFunction, referenceLength) ||
      sizingFunction.isMaxContent() || sizingFunction.isFitContent();
}

bool TrackSizing::isMaxContentMaximum(
    const StyleSizeLength& sizingFunction,
    float referenceLength) {
  return isIntrinsicSizingFunction(sizingFunction, referenceLength);
}

void TrackSizing::clampGrowthLimitToFitContent(GridTrack& track) {
  const auto& maxSizingFunction = track.trackSize.maxSizingFunction;
  // An infinite growth limit is one that no item has set
  if (maxSizingFunction.isFitContent() && track.growthLimit != INFINITY) {
    track.growthLimit = std::max(
        track.baseSize,
        std::min(track.growthLimit, maxSizingFunction.value().unwrap()));
  }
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

TrackSizing::ContentDistribution TrackSizing::calculateContentDistribution(
    Dimension dimension,
    float freeSpace) {
  auto numTracks = static_cast<float>(
      dimension == Dimension::Width ? columnTracks.size() : rowTracks.size());
  auto containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                     : containerInnerHeight;
  auto baseGap = node->style().computeGapForDimension(dimension, containerSize);

  ContentDistribution result;
  result.effectiveGap = baseGap;

  if (yoga::inexactEquals(freeSpace, 0.0f)) {
    return result;
  }

  // When the tracks overflow, the fallback alignment applies (css-align-3
  // §4.3): the distributed values start-align, and center and end overflow on
  // both sides or at the start
  if (dimension == Dimension::Width) {
    const Justify justifyContent = freeSpace > 0.0f
        ? node->style().justifyContent()
        : fallbackAlignment(node->style().justifyContent());

    switch (justifyContent) {
      case Justify::Center:
        result.startOffset = freeSpace / 2.0f;
        break;

      case Justify::End:
      case Justify::FlexEnd:
        result.startOffset = freeSpace;
        break;

      case Justify::SpaceBetween:
        if (numTracks > 1) {
          result.betweenTracksOffset = freeSpace / (numTracks - 1);
        }
        break;

      case Justify::SpaceAround:
        if (numTracks > 0) {
          result.betweenTracksOffset = freeSpace / numTracks;
          result.startOffset = result.betweenTracksOffset / 2.0f;
        }
        break;

      case Justify::SpaceEvenly:
        result.betweenTracksOffset = freeSpace / (numTracks + 1);
        result.startOffset = result.betweenTracksOffset;
        break;

      case Justify::Start:
      case Justify::FlexStart:
      case Justify::Stretch:
      case Justify::Auto:
      default:
        break;
    }
  } else {
    const auto alignContent = freeSpace > 0.0f
        ? node->style().alignContent()
        : fallbackAlignment(node->style().alignContent());
    switch (alignContent) {
      case Align::Center:
        result.startOffset = freeSpace / 2.0f;
        break;
      case Align::End:
      case Align::FlexEnd:
        result.startOffset = freeSpace;
        break;
      case Align::SpaceBetween:
        if (numTracks > 1) {
          result.betweenTracksOffset =
              std::max(0.0f, freeSpace / (numTracks - 1));
        }
        break;

      case Align::SpaceAround:
        if (numTracks > 0) {
          result.betweenTracksOffset = freeSpace / numTracks;
          result.startOffset = result.betweenTracksOffset / 2.0f;
        }
        break;

      case Align::SpaceEvenly:
        result.betweenTracksOffset = freeSpace / (numTracks + 1);
        result.startOffset = result.betweenTracksOffset;
        break;

      case Align::Auto:
      case Align::FlexStart:
      case Align::Stretch:
      case Align::Baseline:
      case Align::Start:
      default:
        break;
    }
  }

  result.effectiveGap = baseGap + result.betweenTracksOffset;
  return result;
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

  auto justifySelf = resolveChildJustification(node, item.node);
  auto alignSelf = resolveChildAlignment(node, item.node);

  bool hasMarginInlineAuto = item.node->style().inlineStartMarginIsAuto(
                                 FlexDirection::Row, direction) ||
      item.node->style().inlineEndMarginIsAuto(FlexDirection::Row, direction);
  bool hasMarginBlockAuto = item.node->style().inlineStartMarginIsAuto(
                                FlexDirection::Column, direction) ||
      item.node->style().inlineEndMarginIsAuto(
          FlexDirection::Column, direction);

  // For stretch-aligned items with a definite containing block size and no
  // auto margins, treat the item as having a definite size in that axis (it
  // will stretch to fill).
  const auto& itemStyle = item.node->style();

  if (yoga::isDefined(containingBlockWidth) && !hasDefiniteWidth &&
      justifySelf == Justify::Stretch && !hasMarginInlineAuto) {
    itemWidthSizingMode = SizingMode::StretchFit;
    availableWidth = containingBlockWidth;
  }

  if (yoga::isDefined(containingBlockHeight) && !hasDefiniteHeight &&
      alignSelf == Align::Stretch && !hasMarginBlockAuto) {
    itemHeightSizingMode = SizingMode::StretchFit;
    availableHeight = containingBlockHeight;
  }

  if (itemStyle.aspectRatio().isDefined() &&
      !yoga::inexactEquals(itemStyle.aspectRatio().unwrap(), 0.0f)) {
    const float aspectRatio = itemStyle.aspectRatio().unwrap();
    if (itemHeightSizingMode == SizingMode::StretchFit &&
        (itemWidthSizingMode != SizingMode::StretchFit ||
         (!hasDefiniteWidth && !hasDefiniteHeight))) {
      const auto resolvedHeight = boundAxis(
          item.node,
          FlexDirection::Column,
          direction,
          availableHeight - marginBlock,
          containingBlockHeight,
          containingBlockWidth);
      auto resolvedWidth = boundAxis(
          item.node,
          FlexDirection::Row,
          direction,
          resolvedHeight * aspectRatio,
          containingBlockWidth,
          containingBlockWidth);
      availableWidth = resolvedWidth + marginInline;
      itemWidthSizingMode = SizingMode::StretchFit;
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

float TrackSizing::calculateEffectiveRowGapForEstimation() {
  auto rowGap = node->style().computeGapForDimension(
      Dimension::Height, containerInnerHeight);

  if (!yoga::isDefined(containerInnerHeight)) {
    return rowGap;
  }

  float totalTrackSize = 0.0f;
  for (auto& track : rowTracks) {
    if (isFixedSizingFunction(
            track.trackSize.maxSizingFunction, containerInnerHeight)) {
      totalTrackSize +=
          track.trackSize.maxSizingFunction.resolve(containerInnerHeight)
              .unwrap();
    } else {
      return rowGap;
    }
  }

  float totalGapSize = rowTracks.size() > 1
      ? rowGap * static_cast<float>(rowTracks.size() - 1)
      : 0.0f;
  float freeSpace = containerInnerHeight - totalTrackSize - totalGapSize;

  auto distribution =
      calculateContentDistribution(Dimension::Height, freeSpace);

  return distribution.effectiveGap;
}

float TrackSizing::calculateEffectiveGapFromBaseSizes(Dimension dimension) {
  auto containerSize = dimension == Dimension::Width ? containerInnerWidth
                                                     : containerInnerHeight;
  auto gap = node->style().computeGapForDimension(dimension, containerSize);
  const auto& tracks = dimension == Dimension::Width ? columnTracks : rowTracks;

  if (!yoga::isDefined(containerSize)) {
    return gap;
  }

  float totalTrackSize = 0.0f;
  for (auto& track : tracks) {
    totalTrackSize += track.baseSize;
  }

  float totalGapSize =
      tracks.size() > 1 ? gap * static_cast<float>(tracks.size() - 1) : 0.0f;
  float freeSpace = containerSize - totalTrackSize - totalGapSize;

  auto distribution = calculateContentDistribution(dimension, freeSpace);

  return distribution.effectiveGap;
}

bool TrackSizing::contributionsChanged(
    Dimension dimension,
    const CrossAxisTrackSizes& before,
    const CrossAxisTrackSizes& after) {
  const float containerSize = dimension == Dimension::Width
      ? containerInnerWidth
      : containerInnerHeight;
  const bool expandsFlexibleTracksFromContent =
      yoga::isUndefined(containerSize) &&
      node->style().dimension(dimension).isMaxContent();
  for (const auto& item : gridItems) {
    if (!item.crossesIntrinsicTrack(dimension) &&
        !(expandsFlexibleTracksFromContent &&
          item.crossesFlexibleTrack(dimension))) {
      continue;
    }

    // A non-grid leaf without a measure function or aspect ratio has a
    // width contribution that does not depend on its grid area's height.
    const auto* child = item.node;
    if (dimension == Dimension::Width && child->getChildCount() == 0 &&
        child->style().display() != Display::Grid && !child->hasMeasureFunc() &&
        child->style().aspectRatio().isUndefined()) {
      continue;
    }

    float crossDimBefore = before.areaSize(item);
    float crossDimAfter = after.areaSize(item);

    // If cross dimension hasn't changed, contribution depending on it won't
    // change
    if (yoga::inexactEquals(crossDimBefore, crossDimAfter)) {
      continue;
    }

    float containingBlockWidth =
        dimension == Dimension::Width ? YGUndefined : crossDimBefore;
    float containingBlockHeight =
        dimension == Dimension::Width ? crossDimBefore : YGUndefined;
    auto constraintsBefore = calculateItemConstraints(
        item, containingBlockWidth, containingBlockHeight);
    float contributionBefore =
        minContentContribution(item, dimension, constraintsBefore);

    containingBlockWidth =
        dimension == Dimension::Width ? YGUndefined : crossDimAfter;
    containingBlockHeight =
        dimension == Dimension::Width ? crossDimAfter : YGUndefined;
    auto constraintsAfter = calculateItemConstraints(
        item, containingBlockWidth, containingBlockHeight);
    float contributionAfter =
        minContentContribution(item, dimension, constraintsAfter);

    if (!yoga::inexactEquals(contributionBefore, contributionAfter)) {
      return true;
    }
  }
  return false;
}

bool TrackSizing::itemSizeDependsOnIntrinsicTracks(const GridItem& item) const {
  auto heightStyle = item.node->style().dimension(Dimension::Height);
  if (heightStyle.isPercent()) {
    for (size_t i = item.rowStart; i < item.rowEnd && i < rowTracks.size();
         i++) {
      if (isIntrinsicSizingFunction(
              rowTracks[i].trackSize.minSizingFunction, containerInnerHeight) ||
          isIntrinsicSizingFunction(
              rowTracks[i].trackSize.maxSizingFunction, containerInnerHeight)) {
        return true;
      }
    }
  }
  return false;
}

void TrackSizing::computeItemTrackCrossingFlags() {
  for (auto& item : gridItems) {
    item.crossesFlexibleColumn = false;
    item.crossesIntrinsicColumn = false;
    item.crossesFlexibleRow = false;
    item.crossesIntrinsicRow = false;

    for (size_t i = item.columnStart; i < item.columnEnd; i++) {
      if (isFlexibleSizingFunction(
              columnTracks[i].trackSize.maxSizingFunction)) {
        item.crossesFlexibleColumn = true;
      } else if (isIntrinsicSizingFunction(
                     columnTracks[i].trackSize.maxSizingFunction,
                     containerInnerWidth)) {
        item.crossesIntrinsicColumn = true;
      }
      if (isIntrinsicSizingFunction(
              columnTracks[i].trackSize.minSizingFunction,
              containerInnerWidth)) {
        item.crossesIntrinsicColumn = true;
      }
    }

    for (size_t i = item.rowStart; i < item.rowEnd; i++) {
      if (isFlexibleSizingFunction(rowTracks[i].trackSize.maxSizingFunction)) {
        item.crossesFlexibleRow = true;
      } else if (isIntrinsicSizingFunction(
                     rowTracks[i].trackSize.maxSizingFunction,
                     containerInnerHeight)) {
        item.crossesIntrinsicRow = true;
      }
      if (isIntrinsicSizingFunction(
              rowTracks[i].trackSize.minSizingFunction, containerInnerHeight)) {
        item.crossesIntrinsicRow = true;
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
