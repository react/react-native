/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/Yoga.h>

#include <yoga/algorithm/Align.h>
#include <yoga/algorithm/Baseline.h>
#include <yoga/algorithm/BoundAxis.h>
#include <yoga/algorithm/CalculateLayout.h>
#include <yoga/algorithm/FlexBasis.h>
#include <yoga/algorithm/FlexDirection.h>
#include <yoga/algorithm/FlexLine.h>
#include <yoga/numeric/Comparison.h>

namespace facebook::yoga {

FlexLine calculateFlexLine(
    yoga::Node* const node,
    const Direction ownerDirection,
    const float itemOwnerWidth,
    const float itemOwnerMainSize,
    const float availableInnerWidth,
    const float availableInnerMainDim,
    OrderedChildren::Iterator& iterator,
    const OrderedChildren::Iterator childrenEnd,
    const size_t lineCount) {
  std::vector<yoga::Node*> itemsInFlow;
  itemsInFlow.reserve(node->getChildCount());

  float sizeConsumed = 0.0f;
  float totalFlexGrowFactors = 0.0f;
  float totalFlexShrinkScaledFactors = 0.0f;
  size_t numberOfAutoMargins = 0;
  yoga::Node* firstElementInLine = nullptr;

  float sizeConsumedIncludingMinConstraint = 0;
  const Direction direction = node->resolveDirection(ownerDirection);
  const FlexDirection mainAxis =
      resolveDirection(node->style().flexDirection(), direction);
  const bool isNodeFlexWrap = node->style().flexWrap() != Wrap::NoWrap;
  const float gap =
      node->style().computeGapForAxis(mainAxis, availableInnerMainDim);

  // Add items to the current line until it's full or we run out of items.
  for (; iterator != childrenEnd; iterator++) {
    auto child = *iterator;
    if (child->style().display() == Display::None ||
        child->style().positionType() == PositionType::Absolute) {
      continue;
    }

    if (firstElementInLine == nullptr) {
      firstElementInLine = child;
    }

    if (child->style().flexStartMarginIsAuto(mainAxis, ownerDirection)) {
      numberOfAutoMargins++;
    }
    if (child->style().flexEndMarginIsAuto(mainAxis, ownerDirection)) {
      numberOfAutoMargins++;
    }

    child->setLineIndex(lineCount);
    const float childMarginMainAxis =
        child->style().computeMarginForAxis(mainAxis, availableInnerWidth);
    const float childLeadingGapMainAxis =
        child == firstElementInLine ? 0.0f : gap;
    const float flexBasisWithMinAndMaxConstraints =
        boundAxisWithinMinAndMax(
            child,
            direction,
            mainAxis,
            child->getLayout().computedFlexBasis,
            itemOwnerMainSize,
            itemOwnerWidth)
            .unwrap();

    const float requiredMainDim = sizeConsumedIncludingMinConstraint +
        flexBasisWithMinAndMaxConstraints + childMarginMainAxis +
        childLeadingGapMainAxis;

    // If this is a multi-line flow and this item pushes us over the available
    // size, we've hit the end of the current line. Break out of the loop and
    // lay out the current line.
    //
    // The overflow test is tolerant of the same epsilon the measurement cache
    // uses when it decides a cached measurement "still fits" (see
    // oldSizeIsMaxContentAndStillFits in Cache.cpp). A content-sized wrap
    // container adds padding and border to the max-content sum to size itself
    // and then subtracts them again to recover availableInnerMainDim, and in
    // float32 that round-trip can land a few ulps low. The cache accepts a
    // basis up to the epsilon wider than the space now available and hands
    // back the max-content measurement unchanged; without the same tolerance
    // here, that basis reads as overflow and the line breaks, leaving the
    // container sized for one line with its items laid out on two.
    if (requiredMainDim > availableInnerMainDim &&
        !yoga::inexactEquals(requiredMainDim, availableInnerMainDim) &&
        isNodeFlexWrap && !itemsInFlow.empty()) {
      break;
    }

    sizeConsumedIncludingMinConstraint += flexBasisWithMinAndMaxConstraints +
        childMarginMainAxis + childLeadingGapMainAxis;
    sizeConsumed += flexBasisWithMinAndMaxConstraints + childMarginMainAxis +
        childLeadingGapMainAxis;

    if (child->isNodeFlexible()) {
      totalFlexGrowFactors += child->resolveFlexGrow();

      // Unlike the grow factor, the shrink factor is scaled relative to the
      // child dimension.
      totalFlexShrinkScaledFactors += -child->resolveFlexShrink() *
          child->getLayout().computedFlexBasis.unwrap();
    }

    itemsInFlow.push_back(child);
  }

  // The total flex factor needs to be floored to 1.
  if (totalFlexGrowFactors > 0 && totalFlexGrowFactors < 1) {
    totalFlexGrowFactors = 1;
  }

  // The total flex shrink factor needs to be floored to 1.
  if (totalFlexShrinkScaledFactors > 0 && totalFlexShrinkScaledFactors < 1) {
    totalFlexShrinkScaledFactors = 1;
  }

  return FlexLine{
      .itemsInFlow = std::move(itemsInFlow),
      .sizeConsumed = sizeConsumed,
      .numberOfAutoMargins = numberOfAutoMargins,
      .layout = FlexLineRunningLayout{
          totalFlexGrowFactors,
          totalFlexShrinkScaledFactors,
      }};
}

void alignFlexLines(
    yoga::Node* node,
    const OrderedChildren& orderedChildren,
    size_t lineCount,
    FlexDirection mainAxis,
    FlexDirection crossAxis,
    Direction direction,
    SizingMode sizingModeCrossDim,
    float ownerWidth,
    float ownerHeightForChildren,
    float crossAxisOwnerSize,
    float availableInnerWidth,
    float availableInnerCrossDim,
    float leadingPaddingAndBorderCross,
    float paddingAndBorderAxisCross,
    float totalLineCrossDim,
    float crossAxisGap,
    LayoutData& layoutMarkerData,
    uint32_t depth,
    uint32_t generationCount) {
  const bool isMainAxisRow = isRow(mainAxis);
  float leadPerLine = 0;
  float currentLead = leadingPaddingAndBorderCross;
  float extraSpacePerLine = 0;

  const float unclampedCrossDim = sizingModeCrossDim == SizingMode::StretchFit
      ? availableInnerCrossDim + paddingAndBorderAxisCross
      : node->hasDefiniteLength(dimension(crossAxis), crossAxisOwnerSize)
      ? node->getResolvedDimension(
                direction, dimension(crossAxis), crossAxisOwnerSize, ownerWidth)
            .unwrap()
      : totalLineCrossDim + paddingAndBorderAxisCross;

  const float innerCrossDim = boundAxis(
                                  node,
                                  crossAxis,
                                  direction,
                                  unclampedCrossDim,
                                  crossAxisOwnerSize,
                                  ownerWidth) -
      paddingAndBorderAxisCross;

  const float remainingAlignContentDim = innerCrossDim - totalLineCrossDim;

  const auto alignContent = remainingAlignContentDim >= 0
      ? node->style().alignContent()
      : fallbackAlignment(node->style().alignContent());

  switch (alignContent) {
    case Align::FlexEnd:
      currentLead += remainingAlignContentDim;
      break;
    case Align::Center:
      currentLead += remainingAlignContentDim / 2;
      break;
    case Align::Stretch:
      extraSpacePerLine =
          remainingAlignContentDim / static_cast<float>(lineCount);
      break;
    case Align::SpaceAround:
      currentLead +=
          remainingAlignContentDim / (2 * static_cast<float>(lineCount));
      leadPerLine = remainingAlignContentDim / static_cast<float>(lineCount);
      break;
    case Align::SpaceEvenly:
      currentLead +=
          remainingAlignContentDim / static_cast<float>(lineCount + 1);
      leadPerLine =
          remainingAlignContentDim / static_cast<float>(lineCount + 1);
      break;
    case Align::SpaceBetween:
      if (lineCount > 1) {
        leadPerLine =
            remainingAlignContentDim / static_cast<float>(lineCount - 1);
      }
      break;
    default:
      break;
  }
  OrderedChildren::Iterator endIterator = orderedChildren.begin();
  for (size_t i = 0; i < lineCount; i++) {
    const OrderedChildren::Iterator startIterator = endIterator;
    auto iterator = startIterator;

    // compute the line's height and find the endIndex
    float lineHeight = 0;
    float maxAscentForCurrentLine = 0;
    float maxDescentForCurrentLine = 0;
    for (; iterator != orderedChildren.end(); iterator++) {
      const auto child = *iterator;
      if (child->style().display() == Display::None) {
        continue;
      }
      if (child->style().positionType() != PositionType::Absolute) {
        if (child->getLineIndex() != i) {
          break;
        }
        if (child->isLayoutDimensionDefined(crossAxis)) {
          lineHeight = yoga::maxOrDefined(
              lineHeight,
              child->getLayout().measuredDimension(dimension(crossAxis)) +
                  child->style().computeMarginForAxis(
                      crossAxis, availableInnerWidth));
        }
        if (resolveChildAlignment(node, child) == Align::Baseline) {
          const float ascent = calculateBaseline(child) +
              child->style().computeFlexStartMargin(
                  FlexDirection::Column, direction, availableInnerWidth);
          const float descent =
              child->getLayout().measuredDimension(Dimension::Height) +
              child->style().computeMarginForAxis(
                  FlexDirection::Column, availableInnerWidth) -
              ascent;
          maxAscentForCurrentLine =
              yoga::maxOrDefined(maxAscentForCurrentLine, ascent);
          maxDescentForCurrentLine =
              yoga::maxOrDefined(maxDescentForCurrentLine, descent);
          lineHeight = yoga::maxOrDefined(
              lineHeight, maxAscentForCurrentLine + maxDescentForCurrentLine);
        }
      }
    }
    endIterator = iterator;
    currentLead += i != 0 ? crossAxisGap : 0;
    lineHeight += extraSpacePerLine;

    for (iterator = startIterator; iterator != endIterator; iterator++) {
      const auto child = *iterator;
      if (child->style().display() == Display::None) {
        continue;
      }
      if (child->style().positionType() != PositionType::Absolute) {
        const float marginStart = child->style().computeFlexStartMargin(
            crossAxis, direction, availableInnerWidth);
        const float marginEnd = child->style().computeFlexEndMargin(
            crossAxis, direction, availableInnerWidth);
        // The start of the line, shifted by the item's relative offset
        const float lineStart = currentLead +
            child->relativePosition(
                crossAxis, direction, availableInnerCrossDim);
        const bool respectCrossSize = aspectRatioRespectsCrossSize(child);
        if (respectCrossSize) {
          const bool autoStart =
              child->style().flexStartMarginIsAuto(crossAxis, direction);
          const bool autoEnd =
              child->style().flexEndMarginIsAuto(crossAxis, direction);
          if (autoStart || autoEnd) {
            const float freeSpace = yoga::maxOrDefined(
                0.0f,
                lineHeight -
                    child->dimensionWithMargin(crossAxis, availableInnerWidth));
            const float offset =
                autoStart ? (autoEnd ? freeSpace / 2 : freeSpace) : 0.0f;
            child->setLayoutPosition(
                lineStart + marginStart + offset, flexStartEdge(crossAxis));
            continue;
          }
        }
        switch (resolveChildAlignment(node, child)) {
          case Align::Start:
          case Align::End:
            // Not yet implemented
            break;
          case Align::FlexStart: {
            child->setLayoutPosition(
                lineStart + marginStart, flexStartEdge(crossAxis));
            break;
          }
          case Align::FlexEnd: {
            child->setLayoutPosition(
                lineStart + lineHeight - marginEnd -
                    child->getLayout().measuredDimension(dimension(crossAxis)),
                flexStartEdge(crossAxis));
            break;
          }
          case Align::Center: {
            const float outerSize = marginStart + marginEnd +
                child->getLayout().measuredDimension(dimension(crossAxis));

            child->setLayoutPosition(
                lineStart + marginStart + (lineHeight - outerSize) / 2,
                flexStartEdge(crossAxis));
            break;
          }
          case Align::Stretch: {
            child->setLayoutPosition(
                lineStart + marginStart, flexStartEdge(crossAxis));

            // Remeasure child with the line height as it as been only
            // measured with the owners height yet.
            if (hasStretchableCrossSize(
                    node, child, crossAxis, availableInnerCrossDim) &&
                (!respectCrossSize || isAutomaticCrossSize(child, crossAxis))) {
              const float stretchedCrossSize =
                  respectCrossSize ? lineHeight : leadPerLine + lineHeight;
              const float childWidth = isMainAxisRow
                  ? (child->getLayout().measuredDimension(Dimension::Width) +
                     child->style().computeMarginForAxis(
                         mainAxis, availableInnerWidth))
                  : stretchedCrossSize;

              const float childHeight = !isMainAxisRow
                  ? (child->getLayout().measuredDimension(Dimension::Height) +
                     child->style().computeMarginForAxis(
                         respectCrossSize ? mainAxis : crossAxis,
                         availableInnerWidth))
                  : stretchedCrossSize;

              if (!(yoga::inexactEquals(
                        childWidth,
                        child->getLayout().measuredDimension(
                            Dimension::Width)) &&
                    yoga::inexactEquals(
                        childHeight,
                        child->getLayout().measuredDimension(
                            Dimension::Height)))) {
                calculateLayoutInternal(
                    child,
                    childWidth,
                    childHeight,
                    direction,
                    SizingMode::StretchFit,
                    SizingMode::StretchFit,
                    availableInnerWidth,
                    ownerHeightForChildren,
                    true,
                    LayoutPassReason::kMultilineStretch,
                    layoutMarkerData,
                    depth,
                    generationCount);
              }
            }
            break;
          }
          case Align::Baseline: {
            child->setLayoutPosition(
                lineStart + maxAscentForCurrentLine - calculateBaseline(child),
                PhysicalEdge::Top);

            break;
          }
          case Align::Auto:
          case Align::SpaceBetween:
          case Align::SpaceAround:
          case Align::SpaceEvenly:
            break;
        }
      }
    }

    currentLead = currentLead + leadPerLine + lineHeight;
  }
}

} // namespace facebook::yoga
