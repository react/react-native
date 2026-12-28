/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <algorithm>
#include <optional>
#include <type_traits>

#include <yoga/algorithm/BoundAxis.h>
#include <yoga/algorithm/Cache.h>
#include <yoga/algorithm/FlexBasis.h>

namespace facebook::yoga {

// A min-content size memoized in this layout holds for the rest of it, and one
// memoized in an earlier layout holds for as long as the node's cached
// measurements do.
inline bool hasMemoizedMinContent(
    const yoga::Node* const node,
    const Dimension axisDimension,
    const Direction ownerDirection,
    const uint32_t generationCount) {
  const uint32_t memoizedGeneration =
      node->getLayout()
          .minContentGeneration[yoga::to_underlying(axisDimension)];
  return memoizedGeneration == generationCount ||
      (memoizedGeneration != 0 &&
       !isCacheStale(node, ownerDirection, generationCount));
}

// A min-content size, and whether the walk behind it resolved a percentage
// against the owner's width: the node's padding, or a padding or margin below
// it, on either axis.
struct MinContentSize {
  float size;
  bool resolvesAgainstOwnerWidth;
};

// The min-content of a leaf with a measure function: its memoized measurement,
// which leaves out its padding and border, with them added. A height measured
// at the leaf's width depends on the owner's width as well.
inline MinContentSize leafMinContentSize(
    const yoga::Node* const node,
    const FlexDirection requestedAxis,
    const Direction ownerDirection,
    const float ownerWidth) {
  const Direction leafDirection = node->resolveDirection(ownerDirection);
  const float paddingAndBorder = node->style().computeFlexStartPaddingAndBorder(
                                     requestedAxis, leafDirection, ownerWidth) +
      node->style().computeFlexEndPaddingAndBorder(
          requestedAxis, leafDirection, ownerWidth);
  const LayoutResults& layout = node->getLayout();
  const Dimension axisDimension = dimension(requestedAxis);
  return {
      layout.minContent[yoga::to_underlying(axisDimension)] + paddingAndBorder,
      node->style().hasPercentPadding() ||
          layout.minContentResolvesAgainstOwnerWidth(axisDimension)};
}

// The min-content of `node` that reading it gives, without writing to it: a
// static value, an empty node's, or a memo that holds; none when the node has
// to be measured or walked.
inline std::optional<MinContentSize> readMinContentMainSize(
    const yoga::Node* const node,
    const FlexDirection requestedAxis,
    const Direction ownerDirection,
    const float ownerWidth,
    const uint32_t generationCount) {
  // 1. Static value wins for any node (leaf or container). Short-circuits
  // both the measure callback path AND any container recursion. The most
  // common use is `YGNodeSetMinContentWidth(node, 0)` declaring no
  // contribution per CSS-Images (Image) or CSS-Overflow (scroll
  // containers along their scroll axis).
  const FloatOptional staticMin = isRow(requestedAxis)
      ? node->getMinContentWidth()
      : node->getMinContentHeight();
  if (staticMin.isDefined()) {
    return MinContentSize{staticMin.unwrap(), false};
  }

  if (!node->hasMeasureFunc() && node->getChildCount() == 0) {
    return MinContentSize{0.0f, false};
  }

  const Dimension axisDimension = dimension(requestedAxis);
  const LayoutResults& layout = node->getLayout();
  const auto axisIndex = yoga::to_underlying(axisDimension);
  if (!hasMemoizedMinContent(
          node, axisDimension, ownerDirection, generationCount) ||
      (layout.minContentResolvesAgainstOwnerWidth(axisDimension) &&
       !yoga::inexactEquals(
           layout.minContentOwnerWidth[axisIndex], ownerWidth))) {
    return std::nullopt;
  }
  if (node->hasMeasureFunc()) {
    return leafMinContentSize(node, requestedAxis, ownerDirection, ownerWidth);
  }
  return MinContentSize{
      layout.minContent[axisIndex],
      layout.minContentResolvesAgainstOwnerWidth(axisDimension)};
}

template <bool trackOwnerWidth>
inline std::conditional_t<trackOwnerWidth, MinContentSize, float>
computeChildMinContentContribution(
    yoga::Node* node,
    size_t index,
    FlexDirection axis,
    Direction direction,
    float ownerWidth,
    float ownerHeight,
    uint32_t generationCount);

// The content-box width of `node` under an owner whose content box is
// `ownerWidth` wide: the width it states, else the owner's less its margins,
// within the minimum and maximum it states. This is its width as a stretched
// item of a column; one that is not stretched may be narrower, which the walk
// does not model.
inline float contentWidthUnderOwner(
    const yoga::Node* const node,
    const Direction direction,
    const float ownerWidth) {
  const Style& style = node->style();
  const float paddingAndBorder = style.computePaddingAndBorderForDimension(
      direction, Dimension::Width, ownerWidth);
  FloatOptional borderBoxWidth =
      style.resolvedDimension(Dimension::Width, ownerWidth);
  if (borderBoxWidth.isDefined()) {
    if (style.boxSizing() == BoxSizing::ContentBox) {
      borderBoxWidth = borderBoxWidth + FloatOptional{paddingAndBorder};
    }
  } else if (yoga::isDefined(ownerWidth)) {
    borderBoxWidth = FloatOptional{
        ownerWidth -
        style.computeMarginForAxis(FlexDirection::Row, ownerWidth)};
  }
  // With no width to fill, the box is still no wider than its maximum
  if (borderBoxWidth.isUndefined()) {
    borderBoxWidth = style.resolvedMaxDimension(
        direction, Dimension::Width, ownerWidth, ownerWidth);
  }
  borderBoxWidth = boundAxisWithinMinAndMax(
      node,
      direction,
      FlexDirection::Row,
      borderBoxWidth,
      ownerWidth,
      ownerWidth);
  if (borderBoxWidth.isUndefined()) {
    return YGUndefined;
  }
  return yoga::maxOrDefined(borderBoxWidth.unwrap() - paddingAndBorder, 0.0f);
}

// Measures or walks `node`, which the tree being laid out owns, and memoizes
// the result.
inline MinContentSize measureOrWalkMinContentMainSize(
    yoga::Node* const node,
    const FlexDirection requestedAxis,
    const Direction ownerDirection,
    const float ownerWidth,
    const float ownerHeight,
    const uint32_t generationCount) {
  const bool wantRow = isRow(requestedAxis);
  LayoutResults& layout = node->getLayout();
  const auto axisIndex = yoga::to_underlying(dimension(requestedAxis));

  if (node->hasMeasureFunc()) {
    // 2. Dynamic min-content callback if set (for Primitives whose
    // min-content depends on state). Otherwise fall back to the regular
    // measure function. A width is probed with `AtMost 0`, which text
    // measurers naturally answer with longest-word width. A min-content
    // height is the height the content takes at the box's width (css-sizing-3
    // §2.1), so the leaf is measured at its width with no limit on its height.
    const float width = wantRow
        ? 0.0f
        : contentWidthUnderOwner(
              node, node->resolveDirection(ownerDirection), ownerWidth);
    const MeasureMode widthMode =
        yoga::isDefined(width) ? MeasureMode::AtMost : MeasureMode::Undefined;
    const YGSize size = node->hasMinContentMeasureFunc()
        ? node->measureMinContent(
              width, widthMode, YGUndefined, MeasureMode::Undefined)
        : node->measure(width, widthMode, YGUndefined, MeasureMode::Undefined);
    layout.minContent[axisIndex] = wantRow ? size.width : size.height;
    layout.minContentOwnerWidth[axisIndex] = ownerWidth;
    layout.setMinContentResolvesAgainstOwnerWidth(
        dimension(requestedAxis), !wantRow);
    layout.minContentGeneration[axisIndex] = generationCount;
    return leafMinContentSize(node, requestedAxis, ownerDirection, ownerWidth);
  }

  const Direction direction = node->resolveDirection(ownerDirection);
  // Children add up along the container's main axis; across it the largest
  // counts. A wrapping row can put each child on a line of its own, so its
  // largest child counts along it too (css-flexbox-1 §9.9.1). A wrapping
  // column still adds up: Chrome finds a min-content height by layout at an
  // indefinite height, where nothing wraps.
  const bool childrenAddUp = isRow(node->style().flexDirection()) == wantRow &&
      (node->style().flexWrap() == Wrap::NoWrap || !wantRow);

  // A height measured at a leaf's width needs the width of each box above the
  // leaf. A column's children are walked against its content width, which a
  // stretched child fills. A row's children share its width by their content,
  // which the walk does not know, so they are walked against no width and
  // their text is as tall as it is unwrapped, the least it can be.
  float childOwnerWidth = ownerWidth;
  if (!wantRow) {
    childOwnerWidth = childrenAddUp
        ? contentWidthUnderOwner(node, direction, ownerWidth)
        : YGUndefined;
  }

  float minContent = 0.0f;
  size_t itemCount = 0;
  bool resolvesAgainstOwnerWidth = node->style().hasPercentPadding();

  for (size_t i = 0; i < node->getChildCount(); i++) {
    const Style& childStyle = node->getChild(i)->style();
    if (childStyle.display() == Display::None ||
        childStyle.positionType() == PositionType::Absolute) {
      continue;
    }
    itemCount++;

    const MinContentSize child = computeChildMinContentContribution<true>(
        node,
        i,
        requestedAxis,
        direction,
        childOwnerWidth,
        ownerHeight,
        generationCount);
    const float childSize = child.size +
        childStyle.computeMarginForAxis(requestedAxis, childOwnerWidth);
    minContent = childrenAddUp ? minContent + childSize
                               : std::max(minContent, childSize);
    resolvesAgainstOwnerWidth = resolvesAgainstOwnerWidth ||
        child.resolvesAgainstOwnerWidth || childStyle.hasPercentMargin();
  }

  // A percentage gap resolves against the size being found, so it counts as
  // zero (css-sizing-3 §5.2.1).
  if (childrenAddUp && itemCount > 1) {
    minContent += node->style().computeGapForAxis(requestedAxis, 0.0f) *
        static_cast<float>(itemCount - 1);
  }

  minContent += node->style().computeFlexStartPaddingAndBorder(
                    requestedAxis, direction, ownerWidth) +
      node->style().computeFlexEndPaddingAndBorder(
          requestedAxis, direction, ownerWidth);

  layout.minContent[axisIndex] = minContent;
  layout.minContentOwnerWidth[axisIndex] = ownerWidth;
  layout.setMinContentResolvesAgainstOwnerWidth(
      dimension(requestedAxis), resolvesAgainstOwnerWidth);
  layout.minContentGeneration[axisIndex] = generationCount;
  return {minContent, resolvesAgainstOwnerWidth};
}

inline MinContentSize computeChildMinContentMainSize(
    yoga::Node* const node,
    const size_t index,
    const FlexDirection requestedAxis,
    const Direction ownerDirection,
    const float ownerWidth,
    const float ownerHeight,
    const uint32_t generationCount) {
  const std::optional<MinContentSize> read = readMinContentMainSize(
      node->getChild(index),
      requestedAxis,
      ownerDirection,
      ownerWidth,
      generationCount);
  if (read.has_value()) {
    return *read;
  }
  node->cloneChildIfNeeded(index);
  return measureOrWalkMinContentMainSize(
      node->getChild(index),
      requestedAxis,
      ownerDirection,
      ownerWidth,
      ownerHeight,
      generationCount);
}

// The size `style` states on `dimension`, as a border-box size. A percentage
// resolves against the size the min-content walk is finding, so it behaves as
// auto there (css-sizing-3 §5.2.1).
inline FloatOptional statedSize(
    const Style& style,
    const Direction direction,
    const Dimension dimension,
    const float ownerWidth) {
  const FloatOptional size = style.resolvedDimension(dimension, YGUndefined);
  if (size.isUndefined() || style.boxSizing() == BoxSizing::BorderBox) {
    return size;
  }
  return size +
      FloatOptional{style.computePaddingAndBorderForDimension(
          direction, dimension, ownerWidth)};
}

// The min-content contribution along `axis` of the child of `node` at `index`,
// without its margins (css-sizing-3 §5.2): the size the child states on that
// axis, else its content's min-content size or, where that is larger, the size
// its aspect ratio transfers from the size it states on the other axis
// (css-sizing-4), within the minimum and maximum it states. A child that states
// its size on `axis` is not measured, walked or cloned for it.
template <bool trackOwnerWidth>
inline std::conditional_t<trackOwnerWidth, MinContentSize, float>
computeChildMinContentContribution(
    yoga::Node* const node,
    const size_t index,
    const FlexDirection axis,
    const Direction direction,
    const float ownerWidth,
    const float ownerHeight,
    const uint32_t generationCount) {
  // A clone made below has the same style.
  const Style& style = node->getChild(index)->style();
  MinContentSize contribution{0.0f, false};
  const FloatOptional stated =
      statedSize(style, direction, dimension(axis), ownerWidth);
  if (stated.isDefined()) {
    contribution = {
        stated.unwrap(), trackOwnerWidth && style.hasPercentPadding()};
  } else {
    contribution = computeChildMinContentMainSize(
        node, index, axis, direction, ownerWidth, ownerHeight, generationCount);
    const FloatOptional aspectRatio = style.aspectRatio();
    const FloatOptional statedAcross = aspectRatio.isDefined()
        ? statedSize(
              style,
              direction,
              isRow(axis) ? Dimension::Height : Dimension::Width,
              ownerWidth)
        : FloatOptional{};
    if (statedAcross.isDefined()) {
      // Leave percentage bounds unresolved while walking intrinsic sizes
      contribution.size = std::max(
          contribution.size,
          usesContentBoxAspectRatio(node->getChild(index))
              ? transferBoundedContentBoxCrossSize(
                    node->getChild(index),
                    statedAcross.unwrap(),
                    isRow(axis) ? FlexDirection::Column : FlexDirection::Row,
                    direction,
                    YGUndefined,
                    ownerWidth)
              : (isRow(axis) ? statedAcross.unwrap() * aspectRatio.unwrap()
                             : statedAcross.unwrap() / aspectRatio.unwrap()));
    }
  }

  const float size = boundAxis(
      node->getChild(index),
      axis,
      direction,
      contribution.size,
      YGUndefined,
      ownerWidth);
  if constexpr (trackOwnerWidth) {
    return MinContentSize{
        size,
        contribution.resolvesAgainstOwnerWidth || style.hasPercentPadding()};
  } else {
    return size;
  }
}

} // namespace facebook::yoga
