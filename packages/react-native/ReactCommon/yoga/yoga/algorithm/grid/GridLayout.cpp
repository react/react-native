/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/algorithm/AbsoluteLayout.h>
#include <yoga/algorithm/Align.h>
#include <yoga/algorithm/BoundAxis.h>
#include <yoga/algorithm/CalculateLayout.h>
#include <yoga/algorithm/TrailingPosition.h>
#include <yoga/algorithm/grid/AutoRepeat.h>
#include <yoga/algorithm/grid/GridLayout.h>
#include <yoga/algorithm/grid/TrackSizing.h>
#include <algorithm>
#include <span>

namespace facebook::yoga {

float boundContentBoxAxis(
    const yoga::Node* const node,
    const FlexDirection axis,
    const Direction direction,
    const float contentBoxSize,
    const float paddingAndBorder,
    const float axisSize,
    const float widthSize) {
  const float borderBoxSize = contentBoxSize + paddingAndBorder;
  const float boundSize =
      boundAxis(node, axis, direction, borderBoxSize, axisSize, widthSize);
  // A size within bounds is returned as it was: the round trip through the
  // border-box size can change its last bit.
  return boundSize == borderBoxSize ? contentBoxSize
                                    : boundSize - paddingAndBorder;
}

GridTrackList explicitGridTracks(
    const yoga::Node* const node,
    const Direction direction,
    const Dimension dimension,
    const bool sizeIsDefinite,
    const float availableInnerSize,
    const float paddingAndBorder,
    const float ownerSize,
    const float ownerWidth) {
  const auto& style = node->style();
  const bool isColumns = dimension == Dimension::Width;
  const auto& tracks =
      isColumns ? style.gridTemplateColumns() : style.gridTemplateRows();
  const auto& repeat = isColumns ? style.gridTemplateColumnsRepeat()
                                 : style.gridTemplateRowsRepeat();
  if (repeat.type == GridAutoRepeat::None) {
    return tracks;
  }

  float sizeToFill = YGUndefined;
  bool coverSize = false;
  if (sizeIsDefinite) {
    sizeToFill = availableInnerSize;
  } else {
    const FloatOptional maxSize =
        style.resolvedMaxDimension(direction, dimension, ownerSize, ownerWidth);
    const FloatOptional minSize =
        style.resolvedMinDimension(direction, dimension, ownerSize, ownerWidth);
    // A content box is never negative, even when the padding and border
    // exceed the max or min size
    if (maxSize.isDefined()) {
      // A min size above the max size is the size
      sizeToFill = std::max(
          0.0f,
          yoga::maxOrDefined(maxSize.unwrap(), minSize.unwrap()) -
              paddingAndBorder);
    } else if (minSize.isDefined()) {
      sizeToFill = std::max(0.0f, minSize.unwrap() - paddingAndBorder);
      coverSize = true;
    }
  }

  return expandAutoRepeat(
      tracks,
      repeat,
      style.computeGapForDimension(dimension, sizeToFill),
      sizeToFill,
      coverSize);
}

void calculateGridLayoutInternal(
    Node* node,
    float availableWidth,
    float availableHeight,
    Direction ownerDirection,
    SizingMode widthSizingMode,
    SizingMode heightSizingMode,
    float ownerWidth,
    float ownerHeight,
    bool performLayout,
    LayoutPassReason /*reason*/,
    LayoutData& layoutMarkerData,
    uint32_t depth,
    uint32_t generationCount) {
  const auto& nodeStyle = node->style();
  const Direction direction = node->resolveDirection(ownerDirection);
  const float marginInline =
      nodeStyle.computeMarginForAxis(FlexDirection::Row, ownerWidth);
  const float marginBlock =
      nodeStyle.computeMarginForAxis(FlexDirection::Column, ownerWidth);
  const float paddingAndBorderInline =
      paddingAndBorderForAxis(node, FlexDirection::Row, direction, ownerWidth);
  const float paddingAndBorderBlock = paddingAndBorderForAxis(
      node, FlexDirection::Column, direction, ownerWidth);
  const float availableInnerWidth = calculateAvailableInnerDimension(
      node,
      direction,
      Dimension::Width,
      availableWidth - marginInline,
      paddingAndBorderInline,
      ownerWidth,
      ownerWidth);
  const float availableInnerHeight = calculateAvailableInnerDimension(
      node,
      direction,
      Dimension::Height,
      availableHeight - marginBlock,
      paddingAndBorderBlock,
      ownerHeight,
      ownerWidth);
  auto widthIsDefinite =
      (widthSizingMode == SizingMode::StretchFit &&
       yoga::isDefined(availableWidth));
  auto heightIsDefinite =
      (heightSizingMode == SizingMode::StretchFit &&
       yoga::isDefined(availableHeight));

  // 11. Grid Layout Algorithm
  // Step 1: Run the Grid Item Placement Algorithm to resolve the placement of
  // all grid items in the grid.
  GridTrackList explicitColumns = explicitGridTracks(
      node,
      direction,
      Dimension::Width,
      widthIsDefinite,
      availableInnerWidth,
      paddingAndBorderInline,
      ownerWidth,
      ownerWidth);
  GridTrackList explicitRows = explicitGridTracks(
      node,
      direction,
      Dimension::Height,
      heightIsDefinite,
      availableInnerHeight,
      paddingAndBorderBlock,
      ownerHeight,
      ownerWidth);
  // grid-template-areas can make the explicit grid larger than the track
  // lists. The rows and columns it adds are sized by grid-auto-rows and
  // grid-auto-columns, as implicit tracks are.
  // https://www.w3.org/TR/css-grid-1/#explicit-grids
  const auto& templateAreas = nodeStyle.gridTemplateAreas();
  auto placement = AutoPlacement::performAutoPlacement(
      node,
      std::max(explicitColumns.size(), templateAreas.columnCount),
      std::max(explicitRows.size(), templateAreas.rowCount));
  collapseEmptyAutoFitTracks(
      explicitColumns,
      nodeStyle.gridTemplateColumns(),
      nodeStyle.gridTemplateColumnsRepeat(),
      placement,
      Dimension::Width);
  collapseEmptyAutoFitTracks(
      explicitRows,
      nodeStyle.gridTemplateRows(),
      nodeStyle.gridTemplateRowsRepeat(),
      placement,
      Dimension::Height);
  auto autoPlacement =
      ResolvedAutoPlacement::resolveGridItemPlacements(placement);
  for (auto& item : autoPlacement.gridItems) {
    item.node->processDimensions();
  }
  // Create a track for every row and column of the implicit grid
  auto gridTracks =
      createGridTracks(node, autoPlacement, explicitColumns, explicitRows);

  // Step 2: Find the size of the grid container, per § 5.2 Sizing Grid
  // Containers. If grid container size is not definite, we have to run the
  // track sizing algorithm to find the size of the grid container. Note: During
  // this phase, cyclic <percentage>s in track sizes are treated as auto.
  float containerInnerWidth =
      widthIsDefinite ? availableInnerWidth : YGUndefined;
  float containerInnerHeight =
      heightIsDefinite ? availableInnerHeight : YGUndefined;
  auto& rowTracks = gridTracks.rowTracks;
  auto& columnTracks = gridTracks.columnTracks;
  auto& gridItems = autoPlacement.gridItems;
  bool needsSecondTrackSizingPass = true;

  if (!widthIsDefinite || !heightIsDefinite) {
    auto trackSizing = TrackSizing(
        node,
        columnTracks,
        rowTracks,
        containerInnerWidth,
        containerInnerHeight,
        gridItems,
        widthSizingMode,
        heightSizingMode,
        direction,
        layoutMarkerData,
        depth,
        generationCount);

    trackSizing.runGridSizingAlgorithm();

    bool containerSizeChanged = false;

    if (!widthIsDefinite) {
      auto totalTrackWidth = trackSizing.getTotalBaseSize(Dimension::Width);
      // The columns were sized without a width, so their total is the
      // max-content width. A fit-content width is min(max-content,
      // max(min-content, available)) (css-sizing-3 §2.1).
      const bool clampFitContentWidth =
          widthSizingMode == SizingMode::FitContent &&
          totalTrackWidth > availableInnerWidth;
      const float fitContentWidth = clampFitContentWidth
          ? std::max(availableInnerWidth, trackSizing.getMinContentWidth())
          : totalTrackWidth;
      containerInnerWidth = boundContentBoxAxis(
          node,
          FlexDirection::Row,
          direction,
          fitContentWidth,
          paddingAndBorderInline,
          ownerWidth,
          ownerWidth);
      if (clampFitContentWidth) {
        // Size rows using the bounded width because their height can depend on
        // columns that resolve against the container's width.
        trackSizing.setContainerInnerWidth(containerInnerWidth);
        trackSizing.runGridSizingAlgorithm();
      }
      if (containerInnerWidth != fitContentWidth) {
        containerSizeChanged = true;
      }
    }

    if (!heightIsDefinite) {
      auto totalTrackHeight = trackSizing.getTotalBaseSize(Dimension::Height);
      containerInnerHeight = boundContentBoxAxis(
          node,
          FlexDirection::Column,
          direction,
          totalTrackHeight,
          paddingAndBorderBlock,
          ownerHeight,
          ownerWidth);
      if (containerInnerHeight != totalTrackHeight) {
        containerSizeChanged = true;
      }
    }

    // We need to run track sizing again if:
    // 1. The container size changed due to min/max bounds or
    // 2. There are percentage tracks in indefinite dimensions that need
    // resolution
    bool hasPercentageTracksNeedingResolution =
        (!widthIsDefinite &&
         trackSizing.hasPercentageTracks(Dimension::Width)) ||
        (!heightIsDefinite &&
         trackSizing.hasPercentageTracks(Dimension::Height));
    needsSecondTrackSizingPass =
        containerSizeChanged || hasPercentageTracksNeedingResolution;
  }

  node->setLayoutMeasuredDimension(
      boundAxis(
          node,
          FlexDirection::Row,
          direction,
          containerInnerWidth + paddingAndBorderInline,
          ownerWidth,
          ownerWidth),
      Dimension::Width);

  node->setLayoutMeasuredDimension(
      boundAxis(
          node,
          FlexDirection::Column,
          direction,
          containerInnerHeight + paddingAndBorderBlock,
          ownerHeight,
          ownerWidth),
      Dimension::Height);

  // If we are not performing layout, we can return early after sizing the grid
  // container.
  if (!performLayout) {
    return;
  }

  // Initialize track sizing with the final container size
  auto trackSizing = TrackSizing(
      node,
      columnTracks,
      rowTracks,
      containerInnerWidth,
      containerInnerHeight,
      gridItems,
      widthSizingMode,
      heightSizingMode,
      direction,
      layoutMarkerData,
      depth,
      generationCount);

  // Step 3: Given the resulting grid container size, run the Grid Sizing
  // Algorithm to size the grid. Run track sizing with the new container
  // dimensions Note: During this phase, <percentage>s in track sizes are
  // resolved against the grid container size.

  // Run track sizing with the final size unless the first run already used it:
  // when both dimensions were definite no run has happened yet, and after a
  // first run another is needed only if the size was clamped or a percentage
  // track has to resolve.
  if (needsSecondTrackSizingPass) {
    trackSizing.runGridSizingAlgorithm();
  }

  // Step 4: Lay out the grid items into their respective containing blocks.
  // Each grid area’s width and height are considered definite for this purpose.
  auto gridWidth = trackSizing.getTotalBaseSize(Dimension::Width);
  auto gridHeight = trackSizing.getTotalBaseSize(Dimension::Height);

  float leadingPaddingAndBorderInline =
      nodeStyle.computeInlineStartPadding(
          FlexDirection::Row, direction, ownerWidth) +
      nodeStyle.computeInlineStartBorder(FlexDirection::Row, direction);
  float leadingPaddingAndBorderBlock =
      nodeStyle.computeInlineStartPadding(
          FlexDirection::Column, direction, ownerWidth) +
      nodeStyle.computeInlineStartBorder(FlexDirection::Column, direction);

  // Align content/Justify content
  float freeSpaceInlineAxis = containerInnerWidth - gridWidth;
  auto inlineDistribution = trackSizing.calculateContentDistribution(
      Dimension::Width, freeSpaceInlineAxis);
  float freeSpaceBlockAxis = containerInnerHeight - gridHeight;
  auto blockDistribution = trackSizing.calculateContentDistribution(
      Dimension::Height, freeSpaceBlockAxis);

  // The tracks overflow the content box. Distributing free space can leave the
  // tracks a rounding error larger than the container they fill. The error
  // grows with the sizes that are added, so the tolerance does too: 0.01px in a
  // 1000px container.
  const auto isOverflow = [](float freeSpace, float containerSize) {
    return freeSpace < -1e-5f * std::max(1.0f, containerSize);
  };
  if (isOverflow(freeSpaceInlineAxis, containerInnerWidth) ||
      isOverflow(freeSpaceBlockAxis, containerInnerHeight)) {
    node->setLayoutHadOverflow(true);
  }

  auto gridInlineStartOffset = inlineDistribution.startOffset;
  auto gridBlockStartOffset = blockDistribution.startOffset;
  auto finalEffectiveColumnGap = inlineDistribution.effectiveGap;
  auto finalEffectiveRowGap = blockDistribution.effectiveGap;

  std::vector<float> columnGridLineOffsets;
  columnGridLineOffsets.reserve(columnTracks.size() + 1);
  columnGridLineOffsets.push_back(0.0f);
  for (size_t i = 0; i < columnTracks.size(); i++) {
    float offset = columnGridLineOffsets[i] + columnTracks[i].baseSize;
    if (i < columnTracks.size() - 1) {
      offset += finalEffectiveColumnGap;
    }
    columnGridLineOffsets.push_back(offset);
  }

  std::vector<float> rowGridLineOffsets;
  rowGridLineOffsets.reserve(rowTracks.size() + 1);
  rowGridLineOffsets.push_back(0.0f);
  for (size_t i = 0; i < rowTracks.size(); i++) {
    float offset = rowGridLineOffsets[i] + rowTracks[i].baseSize;
    if (i < rowTracks.size() - 1) {
      offset += finalEffectiveRowGap;
    }
    rowGridLineOffsets.push_back(offset);
  }

  for (auto& item : gridItems) {
    // grid line offsets include the gap after each track (except the last).
    // so we subtract the trailing gap for items that do not end at the last
    // track.
    float containingBlockWidth = columnGridLineOffsets[item.columnEnd] -
        columnGridLineOffsets[item.columnStart];
    if (item.columnEnd < columnTracks.size()) {
      containingBlockWidth -= finalEffectiveColumnGap;
    }
    float containingBlockHeight =
        rowGridLineOffsets[item.rowEnd] - rowGridLineOffsets[item.rowStart];
    if (item.rowEnd < rowTracks.size()) {
      containingBlockHeight -= finalEffectiveRowGap;
    }
    layoutGridItemInArea(
        node,
        item,
        trackSizing,
        direction,
        leadingPaddingAndBorderInline + gridInlineStartOffset +
            columnGridLineOffsets[item.columnStart],
        leadingPaddingAndBorderBlock + gridBlockStartOffset +
            rowGridLineOffsets[item.rowStart],
        containingBlockWidth,
        containingBlockHeight,
        layoutMarkerData,
        depth,
        generationCount);

    // An item that overflows makes its container overflow, as in flex layout
    if (item.node->getLayout().hadOverflow()) {
      node->setLayoutHadOverflow(true);
    }
  }

  layoutGridAbsoluteDescendants(
      node,
      direction,
      widthSizingMode,
      availableInnerWidth,
      availableInnerHeight,
      layoutMarkerData,
      depth,
      generationCount);
}

void layoutGridItemInArea(
    yoga::Node* node,
    const GridItem& item,
    TrackSizing& trackSizing,
    Direction direction,
    float areaInlineStart,
    float areaBlockStart,
    float containingBlockWidth,
    float containingBlockHeight,
    LayoutData& layoutMarkerData,
    uint32_t depth,
    uint32_t generationCount) {
  const auto& itemStyle = item.node->style();

  const auto marginInlineStart = itemStyle.computeInlineStartMargin(
      FlexDirection::Row, direction, containingBlockWidth);
  const auto marginInlineEnd = itemStyle.computeInlineEndMargin(
      FlexDirection::Row, direction, containingBlockWidth);
  const auto marginBlockStart = itemStyle.computeInlineStartMargin(
      FlexDirection::Column, direction, containingBlockWidth);
  const auto marginBlockEnd = itemStyle.computeInlineEndMargin(
      FlexDirection::Column, direction, containingBlockWidth);

  auto itemConstraints = trackSizing.calculateItemConstraints(
      item, containingBlockWidth, containingBlockHeight);

  calculateLayoutInternal(
      item.node,
      itemConstraints.width,
      itemConstraints.height,
      direction,
      itemConstraints.widthSizingMode,
      itemConstraints.heightSizingMode,
      containingBlockWidth,
      containingBlockHeight,
      true,
      LayoutPassReason::kGridLayout,
      layoutMarkerData,
      depth,
      generationCount);

  auto justifySelf = resolveChildJustification(node, item.node);
  auto alignSelf = resolveChildAlignment(node, item.node);

  // since we know the item width and grid width, we can do the alignment
  // here. alignment of grid items happen in the grid area measured dimension
  // includes padding and border
  float actualItemWidth =
      item.node->getLayout().measuredDimension(Dimension::Width);
  // An area without a definite size, as a grid lanes area has in the stacking
  // axis, has no free space to align the item in
  auto freeSpaceInlineAxisItem = yoga::isUndefined(containingBlockWidth)
      ? 0.0f
      : containingBlockWidth - actualItemWidth - marginInlineStart -
          marginInlineEnd;
  float startAutoMarginOffset = 0.0f;
  // https://www.w3.org/TR/css-grid-1/#auto-margins
  // auto margins in either axis absorb positive free space prior to alignment
  // via the box alignment properties, thereby disabling the effects of any
  // self-alignment properties in that axis.
  if (freeSpaceInlineAxisItem > 0.0f) {
    if (itemStyle.inlineStartMarginIsAuto(FlexDirection::Row, direction) &&
        itemStyle.inlineEndMarginIsAuto(FlexDirection::Row, direction)) {
      startAutoMarginOffset = freeSpaceInlineAxisItem / 2;
      freeSpaceInlineAxisItem = 0.0f;
    } else if (itemStyle.inlineStartMarginIsAuto(
                   FlexDirection::Row, direction)) {
      startAutoMarginOffset = freeSpaceInlineAxisItem;
      freeSpaceInlineAxisItem = 0.0f;
    } else if (itemStyle.inlineEndMarginIsAuto(FlexDirection::Row, direction)) {
      startAutoMarginOffset = 0.0f;
      freeSpaceInlineAxisItem = 0.0f;
    }
  }

  float justifySelfOffset = 0.0f;
  if (justifySelf == Justify::End || justifySelf == Justify::FlexEnd) {
    justifySelfOffset = freeSpaceInlineAxisItem;
  } else if (justifySelf == Justify::Center) {
    justifySelfOffset = freeSpaceInlineAxisItem / 2;
  }

  float finalLeft = areaInlineStart + marginInlineStart +
      startAutoMarginOffset + justifySelfOffset;

  if (direction == Direction::RTL) {
    finalLeft = getPositionOfOppositeEdge(
        finalLeft, FlexDirection::Row, node, item.node);
  }

  // Add relative position offset for relatively positioned items.
  // For RTL, the relative position is in logical coordinates so we subtract
  // it from the physical left.
  float relativePositionInline = item.node->relativePosition(
      FlexDirection::Row, direction, containingBlockWidth);
  if (direction == Direction::RTL) {
    item.node->setLayoutPosition(
        finalLeft - relativePositionInline, PhysicalEdge::Left);
  } else {
    item.node->setLayoutPosition(
        finalLeft + relativePositionInline, PhysicalEdge::Left);
  }

  float actualItemHeight =
      item.node->getLayout().measuredDimension(Dimension::Height);
  auto freeSpaceBlockAxisItem = yoga::isUndefined(containingBlockHeight)
      ? 0.0f
      : containingBlockHeight - actualItemHeight - marginBlockStart -
          marginBlockEnd;
  float topAutoMarginOffset = 0.0f;
  if (freeSpaceBlockAxisItem > 0.0f) {
    if (itemStyle.inlineStartMarginIsAuto(FlexDirection::Column, direction) &&
        itemStyle.inlineEndMarginIsAuto(FlexDirection::Column, direction)) {
      topAutoMarginOffset = freeSpaceBlockAxisItem / 2;
      freeSpaceBlockAxisItem = 0.0f;
    } else if (itemStyle.inlineStartMarginIsAuto(
                   FlexDirection::Column, direction)) {
      topAutoMarginOffset = freeSpaceBlockAxisItem;
      freeSpaceBlockAxisItem = 0.0f;
    } else if (itemStyle.inlineEndMarginIsAuto(
                   FlexDirection::Column, direction)) {
      freeSpaceBlockAxisItem = 0.0f;
    }
  }

  float alignSelfOffset = 0.0f;
  if (alignSelf == Align::End || alignSelf == Align::FlexEnd) {
    alignSelfOffset = freeSpaceBlockAxisItem;
  } else if (alignSelf == Align::Center) {
    alignSelfOffset = freeSpaceBlockAxisItem / 2;
  } else if (alignSelf == Align::Baseline) {
    alignSelfOffset = item.baselineShim;
  }

  float finalTop =
      areaBlockStart + marginBlockStart + topAutoMarginOffset + alignSelfOffset;

  // Add relative position offset for relatively positioned items
  float relativePositionBlock = item.node->relativePosition(
      FlexDirection::Column, direction, containingBlockHeight);
  item.node->setLayoutPosition(
      finalTop + relativePositionBlock, PhysicalEdge::Top);
}

void layoutGridAbsoluteDescendants(
    yoga::Node* node,
    Direction direction,
    SizingMode widthSizingMode,
    float availableInnerWidth,
    float availableInnerHeight,
    LayoutData& layoutMarkerData,
    uint32_t depth,
    uint32_t generationCount) {
  for (auto child : node->getLayoutChildren()) {
    if (child->style().display() == Display::None) {
      zeroOutLayoutRecursively(child);
      child->setHasNewLayout(true);
      child->setDirty(false);
    } else if (child->style().positionType() == PositionType::Absolute) {
      // Resolve the dimensions here because the containing block, which lays
      // the child out, may be an ancestor
      child->processDimensions();
    }
  }

  // Lay out the absolutely positioned descendants that this node is the
  // containing block of, against its padding box. A child's grid lines do not
  // yet select a grid area as its containing block (css-grid-1 §9.1).
  if (node->style().positionType() != PositionType::Static ||
      node->alwaysFormsContainingBlock() || depth == 1) {
    layoutAbsoluteDescendants(
        node,
        node,
        widthSizingMode,
        direction,
        layoutMarkerData,
        depth,
        generationCount,
        0.0f,
        0.0f,
        availableInnerWidth,
        availableInnerHeight);
  }
}

GridTracks createGridTracks(
    yoga::Node* node,
    const ResolvedAutoPlacement& autoPlacement,
    const GridTrackList& explicitColumns,
    const GridTrackList& explicitRows) {
  const auto& style = node->style();
  GridTracks tracks;
  tracks.columnTracks.reserve(
      static_cast<size_t>(
          autoPlacement.maxColumnEnd - autoPlacement.minColumnStart));
  tracks.rowTracks.reserve(
      static_cast<size_t>(autoPlacement.maxRowEnd - autoPlacement.minRowStart));

  const auto addTracks = [](std::vector<GridTrack>& axisTracks,
                            const GridTrackList& explicitTracks,
                            const GridTrackList& autoTracks,
                            int32_t minStart,
                            int32_t maxEnd) {
    // An empty grid-auto-rows or grid-auto-columns is one auto track
    // https://www.w3.org/TR/css-grid-1/#auto-tracks
    static constexpr GridTrackSize autoTrack = GridTrackSize::auto_();
    const std::span<const GridTrackSize> pattern = autoTracks.empty()
        ? std::span<const GridTrackSize>{&autoTrack, 1}
        : std::span<const GridTrackSize>{autoTracks};
    const auto implicitBefore = static_cast<size_t>(-minStart);
    const auto implicitAfter =
        static_cast<size_t>(maxEnd) - explicitTracks.size();
    // The last implicit track before the explicit grid takes the last size,
    // and the pattern continues backward
    for (size_t i = implicitBefore; i > 0; i--) {
      axisTracks.emplace_back(
          pattern[pattern.size() - 1 - (i - 1) % pattern.size()]);
    }
    for (const auto& track : explicitTracks) {
      axisTracks.emplace_back(track);
    }
    // The first implicit track after the explicit grid takes the first size,
    // and the pattern continues forward
    for (size_t i = 0; i < implicitAfter; i++) {
      axisTracks.emplace_back(pattern[i % pattern.size()]);
    }
  };
  addTracks(
      tracks.columnTracks,
      explicitColumns,
      style.gridAutoColumns(),
      autoPlacement.minColumnStart,
      autoPlacement.maxColumnEnd);
  addTracks(
      tracks.rowTracks,
      explicitRows,
      style.gridAutoRows(),
      autoPlacement.minRowStart,
      autoPlacement.maxRowEnd);

  return tracks;
}

} // namespace facebook::yoga
