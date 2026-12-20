/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <array>
#include <optional>

#include <yoga/algorithm/Align.h>
#include <yoga/algorithm/BoundAxis.h>
#include <yoga/algorithm/CalculateLayout.h>
#include <yoga/algorithm/FlexDirection.h>
#include <yoga/algorithm/SizingMode.h>
#include <yoga/node/Node.h>
#include <yoga/numeric/Comparison.h>
#include <yoga/numeric/FloatOptional.h>

namespace facebook::yoga {

struct FlexBasisResult {
  float totalOuterFlexBasis = 0.0f;
  bool hasRowContribution = false;
};

FlexBasisResult computeContentSizedRowFlexBases(
    yoga::Node* const node,
    const float availableInnerWidth,
    const float availableInnerHeight,
    const float ownerWidth,
    const float ownerHeight,
    SizingMode widthSizingMode,
    SizingMode heightSizingMode,
    Direction direction,
    FlexDirection mainAxis,
    bool performLayout,
    LayoutData& layoutMarkerData,
    const uint32_t depth,
    const uint32_t generationCount);

inline bool hasAutoHorizontalMargin(const Style& style) {
  for (const auto direction : {Direction::LTR, Direction::RTL}) {
    if (style.flexStartMarginIsAuto(FlexDirection::Row, direction) ||
        style.flexEndMarginIsAuto(FlexDirection::Row, direction)) {
      return true;
    }
  }
  return false;
}

inline bool isColumnStretchEdge(
    const yoga::Node* const owner,
    const yoga::Node* const child) {
  if (owner == nullptr || child == nullptr) {
    return false;
  }
  const auto& ownerStyle = owner->style();
  const auto& childStyle = child->style();
  const auto childWidth = child->getProcessedDimension(Dimension::Width);
  return ownerStyle.display() == Display::Flex &&
      isColumn(ownerStyle.flexDirection()) &&
      ownerStyle.flexWrap() == Wrap::NoWrap &&
      childStyle.positionType() != PositionType::Absolute &&
      !childStyle.aspectRatio().isDefined() &&
      (childWidth.isAuto() || childWidth.isUndefined()) &&
      !hasAutoHorizontalMargin(childStyle) &&
      resolveChildAlignment(owner, child) == Align::Stretch;
}

inline bool isInColumnStretchScrollSubtree(const yoga::Node* const node) {
  auto current = node;
  while (current != nullptr) {
    auto owner = current->getOwner();
    while (owner != nullptr && owner->style().display() == Display::Contents) {
      owner = owner->getOwner();
    }
    if (owner == nullptr || !isColumnStretchEdge(owner, current)) {
      return false;
    }
    if (owner->style().overflow() == Overflow::Scroll) {
      return true;
    }
    current = owner;
  }
  return false;
}

inline bool aspectRatioRespectsCrossSize(const yoga::Node* child) {
  return child->style().aspectRatio().isDefined() &&
      !child->hasErrata(Errata::FlexAspectRatioOverridesCrossSize);
}

// Whether `align-self: stretch` may size `child` in the cross axis, which it
// does only for a cross size of `auto`. A percentage height that cannot
// resolve behaves as `auto`, but the item is not stretched (css-flexbox-1
// §9.4, step 11).
inline bool canStretchIndefiniteCrossSize(
    const yoga::Node* node,
    const yoga::Node* child,
    const FlexDirection crossAxis) {
  return isRow(crossAxis) ||
      node->hasErrata(Errata::PercentHeightAgainstIndefiniteOwner) ||
      !child->style().dimension(Dimension::Height).isPercent();
}

inline bool hasStretchableCrossSize(
    const yoga::Node* node,
    yoga::Node* child,
    const FlexDirection crossAxis,
    const float availableInnerCrossDim) {
  return !child->hasDefiniteLength(
             dimension(crossAxis), availableInnerCrossDim) &&
      canStretchIndefiniteCrossSize(node, child, crossAxis);
}

inline bool isAutomaticCrossSize(
    const yoga::Node* child,
    FlexDirection crossAxis) {
  const auto size = child->style().dimension(dimension(crossAxis));
  return size.isAuto() || size.isUndefined();
}

inline bool hasStretchableAspectRatioCrossSize(
    yoga::Node* child,
    FlexDirection crossAxis,
    float availableInnerCrossDim) {
  return !child->hasDefiniteLength(
             dimension(crossAxis), availableInnerCrossDim) &&
      isAutomaticCrossSize(child, crossAxis);
}

inline bool isNonZeroLength(const Style::Length& length) {
  return length.isAuto() ||
      (length.value().isDefined() && length.value().unwrap() != 0.0f);
}

inline bool hasNonZeroVerticalSpacing(const Style& style) {
  constexpr std::array<Edge, 4> verticalEdges = {
      Edge::Top, Edge::Bottom, Edge::Vertical, Edge::All};
  for (const auto edge : verticalEdges) {
    if (isNonZeroLength(style.margin(edge)) ||
        isNonZeroLength(style.padding(edge)) ||
        isNonZeroLength(style.border(edge))) {
      return true;
    }
  }
  return false;
}

inline bool hasPercentageLength(const Style& style) {
  constexpr std::array<Edge, 9> edges = {
      Edge::Left,
      Edge::Top,
      Edge::Right,
      Edge::Bottom,
      Edge::Start,
      Edge::End,
      Edge::Horizontal,
      Edge::Vertical,
      Edge::All};
  for (const auto edge : edges) {
    if (style.margin(edge).isPercent() || style.position(edge).isPercent() ||
        style.padding(edge).isPercent() || style.border(edge).isPercent()) {
      return true;
    }
  }

  constexpr std::array<Dimension, 2> dimensions = {
      Dimension::Width, Dimension::Height};
  for (const auto dimension : dimensions) {
    if (style.dimension(dimension).isPercent() ||
        style.minDimension(dimension).isPercent() ||
        style.maxDimension(dimension).isPercent()) {
      return true;
    }
  }

  return style.flexBasis().isPercent() ||
      style.gap(Gutter::Column).isPercent() ||
      style.gap(Gutter::Row).isPercent() || style.gap(Gutter::All).isPercent();
}

inline bool hasNonZeroFlex(const yoga::Node& node) {
  const auto& style = node.style();
  const auto flex = style.flex();
  const auto flexGrow = style.flexGrow();
  const auto flexShrink = style.flexShrink();
  const auto config = node.getConfig();
  const bool canGrow = flexGrow.isDefined()
      ? flexGrow.unwrap() != 0.0f
      : flex.isDefined() && flex.unwrap() > 0.0f;
  const bool canShrink = flexShrink.isDefined()
      ? flexShrink.unwrap() != 0.0f
      : (config != nullptr && config->useWebDefaults()) ||
          (flex.isDefined() && flex.unwrap() < 0.0f);
  return canGrow || canShrink;
}

inline bool isHeightFitContentIndependent(const yoga::Node& node) {
  // Auto and FlexStart share one comparison because both start-align in flex
  static_assert(static_cast<uint8_t>(Justify::Auto) == 0);
  static_assert(static_cast<uint8_t>(Justify::FlexStart) == 1);

  const auto& style = node.style();
  const auto height = style.dimension(Dimension::Height);
  const auto flexBasis = style.flexBasis();
  const bool hasRelativePercentPosition =
      style.position(Edge::Top).isPercent() ||
      style.position(Edge::Bottom).isPercent() ||
      style.position(Edge::Vertical).isPercent() ||
      style.position(Edge::All).isPercent();
  return !node.hasMeasureFunc() && !node.hasMinContentMeasureFunc() &&
      !node.hasBaselineFunc() && !node.isReferenceBaseline() &&
      (height.isAuto() || height.isUndefined()) &&
      style.minDimension(Dimension::Height).isUndefined() &&
      style.maxDimension(Dimension::Height).isUndefined() &&
      (flexBasis.isAuto() || flexBasis.isUndefined()) &&
      !hasNonZeroFlex(node) && style.boxSizing() == BoxSizing::BorderBox &&
      !style.aspectRatio().isDefined() &&
      style.positionType() != PositionType::Absolute &&
      style.overflow() != Overflow::Scroll &&
      style.display() == Display::Flex && isColumn(style.flexDirection()) &&
      style.alignItems() == Align::Stretch &&
      (style.alignSelf() == Align::Auto ||
       style.alignSelf() == Align::Stretch) &&
      style.justifyContent() <= Justify::FlexStart &&
      style.flexWrap() == Wrap::NoWrap && !style.gap(Gutter::All).isDefined() &&
      !style.gap(Gutter::Row).isDefined() && !hasRelativePercentPosition &&
      !hasNonZeroVerticalSpacing(style) && !hasPercentageLength(style);
}

inline bool canSkipHeightFitContent(const yoga::Node* const root) {
  if (root == nullptr) {
    return false;
  }

  constexpr std::size_t maxPendingNodes = 64;
  std::array<const yoga::Node*, maxPendingNodes> stack{root};
  std::size_t stackSize = 1;
  while (stackSize > 0) {
    const auto node = stack[--stackSize];
    if (node == nullptr || !isHeightFitContentIndependent(*node)) {
      return false;
    }
    for (const auto child : node->getLayoutChildren()) {
      if (stackSize == stack.size()) {
        return false;
      }
      stack[stackSize++] = child;
    }
  }
  return true;
}

// Whether `node`'s minimum width is above its maximum width
inline bool hasConflictingWidthBounds(
    const yoga::Node* const node,
    const Direction direction,
    const float ownerWidth) {
  const FloatOptional minWidth = node->style().resolvedMinDimension(
      direction, Dimension::Width, ownerWidth, ownerWidth);
  const FloatOptional maxWidth = node->style().resolvedMaxDimension(
      direction, Dimension::Width, ownerWidth, ownerWidth);
  return minWidth >= FloatOptional{0} && maxWidth >= FloatOptional{0} &&
      minWidth > maxWidth;
}

// Whether an in-flow item of `node` has a minimum width above its maximum width
inline bool hasItemWithConflictingWidthBounds(
    const yoga::Node* const node,
    const Direction direction,
    const float availableInnerWidth) {
  for (const yoga::Node* const child : node->getLayoutChildren()) {
    if (child->style().display() != Display::None &&
        child->style().positionType() != PositionType::Absolute &&
        hasConflictingWidthBounds(child, direction, availableInnerWidth)) {
      return true;
    }
  }
  return false;
}

inline bool usesContentBoxAspectRatio(const yoga::Node* node) {
  return !node->hasErrata(Errata::FlexAspectRatioUsesBorderBox) &&
      node->style().boxSizing() == BoxSizing::ContentBox;
}

// CSS Sizing §4.1 applies the ratio to the box selected by box-sizing
#if __has_cpp_attribute(gnu::noinline)
[[gnu::noinline]]
#endif
#if __has_cpp_attribute(gnu::cold)
[[gnu::cold]]
#endif
inline float transferContentBoxAspectRatio(
    const Style& style,
    const float borderBoxSize,
    const Dimension from,
    const Direction direction,
    const float ownerWidth) {
  const float contentBoxSize = yoga::maxOrDefined(
      0.0f,
      borderBoxSize -
          style.computePaddingAndBorderForDimension(
              direction, from, ownerWidth));
  const float ratio = style.aspectRatio().unwrap();
  const float transferred = from == Dimension::Width ? contentBoxSize / ratio
                                                     : contentBoxSize * ratio;
  const Dimension to =
      from == Dimension::Width ? Dimension::Height : Dimension::Width;
  return transferred +
      style.computePaddingAndBorderForDimension(direction, to, ownerWidth);
}

#if __has_cpp_attribute(gnu::noinline)
[[gnu::noinline]]
#endif
#if __has_cpp_attribute(gnu::cold)
[[gnu::cold]]
#endif
inline float transferBoundedContentBoxCrossSize(
    const yoga::Node* node,
    const float crossSize,
    const FlexDirection crossAxis,
    const Direction direction,
    const float ownerCrossSize,
    const float ownerWidth) {
  const auto& style = node->style();
  const auto crossDimension = dimension(crossAxis);
  const float maximum =
      style
          .resolvedMaxDimension(
              direction, crossDimension, ownerCrossSize, ownerWidth)
          .unwrap();
  const float usedCrossSize = boundAxis(
      node,
      crossAxis,
      direction,
      yoga::minOrDefined(crossSize, maximum),
      ownerCrossSize,
      ownerWidth);
  return transferContentBoxAspectRatio(
      style, usedCrossSize, crossDimension, direction, ownerWidth);
}

#if __has_cpp_attribute(gnu::noinline)
[[gnu::noinline]]
#endif
#if __has_cpp_attribute(gnu::cold)
[[gnu::cold]]
#endif
inline bool canStretchAspectRatioItemForBasis(
    const yoga::Node* node,
    yoga::Node* child,
    const FlexDirection crossAxis,
    const Direction direction,
    const float ownerCrossSize) {
  return node->style().flexWrap() == Wrap::NoWrap &&
      hasStretchableAspectRatioCrossSize(child, crossAxis, ownerCrossSize) &&
      !child->style().flexStartMarginIsAuto(crossAxis, direction) &&
      !child->style().flexEndMarginIsAuto(crossAxis, direction);
}

// Returns whether the flex base size it sets is the item's contribution to the
// width of a row sized by its content and differs from the item's flex basis,
// which the item flexes from once the row has that width.
template <bool useRowContributions>
#if defined(__clang__)
[[gnu::always_inline]]
#endif
inline bool computeFlexBasisForChild(
    const yoga::Node* const node,
    yoga::Node* const child,
    const float width,
    const SizingMode widthMode,
    const float height,
    const float ownerWidth,
    const float ownerHeight,
    const SizingMode heightMode,
    const Direction direction,
    LayoutData& layoutMarkerData,
    const uint32_t depth,
    const uint32_t generationCount,
    const Style::SizeLength styleFlexBasis,
    const bool takesRowContributions) {
  const auto mainAxis =
      resolveDirection(node->style().flexDirection(), direction);
  const bool isMainAxisRow = isRow(mainAxis);
  const float mainAxisSize = isMainAxisRow ? width : height;
  const float mainAxisOwnerSize = isMainAxisRow ? ownerWidth : ownerHeight;

  float childWidth = YGUndefined;
  float childHeight = YGUndefined;
  SizingMode childWidthSizingMode;
  SizingMode childHeightSizingMode;

  const bool hasLengthBasis =
      (styleFlexBasis.isPoints() || styleFlexBasis.isPercent());
  const FloatOptional resolvedFlexBasis = hasLengthBasis
      ? child->resolveProcessedFlexBasis(
            styleFlexBasis, direction, mainAxis, mainAxisOwnerSize, ownerWidth)
      : FloatOptional{};

  const bool webFlexBasis =
      hasLengthBasis && child->getConfig()->useWebFlexBasis();
  const bool hasExactMainSize =
      (isMainAxisRow ? widthMode : heightMode) == SizingMode::StretchFit;

  bool useResolvedFlexBasis =
      resolvedFlexBasis.isDefined() && yoga::isDefined(mainAxisSize);
  bool isFlexibleLengthInContentSizedRow = false;
  bool usesMaxContentContribution = false;
  bool flexBasisCapsContent = false;
  bool flexBasisFloorsContent = false;
  if (webFlexBasis) {
    // A percentage flex basis resolves against the container's main size, which
    // is indefinite while the container is sized by its content; the available
    // size is only an upper bound. The item is then sized as if its flex basis
    // were `auto`. The spec says `content` (css-flexbox-1 §7.2.3); `auto` keeps
    // an item's `width` in a row's size, as its max-content contribution does
    // in a browser.
    const bool isPercentageOfIndefiniteMainSize =
        !hasExactMainSize && styleFlexBasis.isPercent();

    // A row sized by its content counts the max-content contribution of an item
    // that can grow or shrink, which comes from the item's content, not its
    // flex basis (css-flexbox-1 §9.9.3). An item that can do neither
    // contributes its flex basis. A column is not sized this way: browsers lay
    // its items out from their flex bases to find its height. Nor is a row with
    // the `StretchFlexBasis` erratum, which flexes its items within the width
    // it is given.
    isFlexibleLengthInContentSizedRow = useRowContributions &&
        takesRowContributions && !node->hasErrata(Errata::StretchFlexBasis);

    useResolvedFlexBasis = useResolvedFlexBasis &&
        !isPercentageOfIndefiniteMainSize && !isFlexibleLengthInContentSizedRow;

    // A container sized by its content counts each item's max-content
    // contribution (css-flexbox-1 §9.9.3). As browsers do, take the item's
    // content size, capped by a flex basis that is a length if the item cannot
    // grow and floored by it if the item cannot shrink. A column is not laid
    // out again at the size this gives it, so there the contribution is also
    // the item's flex base size.
    usesMaxContentContribution = styleFlexBasis.isPoints() &&
        (yoga::isUndefined(mainAxisSize) || isFlexibleLengthInContentSizedRow);
    flexBasisCapsContent =
        usesMaxContentContribution && child->resolveFlexGrow() == 0;
    flexBasisFloorsContent =
        usesMaxContentContribution && child->resolveFlexShrink() == 0;
  }

  if (useResolvedFlexBasis) {
    // A basis computed earlier in this layout may come from the item's
    // content, if the container was first measured with no main size. Replace
    // it once the container has an exact main size, where the items flex from
    // their flex bases. A container sized by its content within an available
    // size keeps it, as the item's contribution to that size.
    if (child->getLayout().computedFlexBasis.isUndefined() ||
        (webFlexBasis &&
         (hasExactMainSize ||
          child->getLayout().computedFlexBasisGeneration != generationCount))) {
      const FloatOptional paddingAndBorder = FloatOptional(
          paddingAndBorderForAxis(child, mainAxis, direction, ownerWidth));
      child->setLayoutComputedFlexBasis(
          yoga::maxOrDefined(resolvedFlexBasis, paddingAndBorder));
    }
  } else if (flexBasisCapsContent && flexBasisFloorsContent) {
    // Skip measuring the item because a flex basis that both caps and floors
    // its content size is its contribution whatever that size is
    child->setLayoutComputedFlexBasis(
        yoga::maxOrDefined(
            resolvedFlexBasis,
            FloatOptional(paddingAndBorderForAxis(
                child, mainAxis, direction, ownerWidth))));
  } else {
    // A percentage width would resolve against the width the contribution is
    // for, so the contribution comes from the item's content instead
    // (css-sizing-3 §5.2.1)
    const bool isRowStyleDimDefined =
        child->hasDefiniteLength(Dimension::Width, ownerWidth) &&
        !(isFlexibleLengthInContentSizedRow &&
          child->getProcessedDimension(Dimension::Width).isPercent());
    const bool isColumnStyleDimDefined =
        child->hasDefiniteLength(Dimension::Height, ownerHeight);
    if (isMainAxisRow && isRowStyleDimDefined) {
      // The width is definite, so use that as the flex basis.
      const FloatOptional paddingAndBorder =
          FloatOptional(paddingAndBorderForAxis(
              child, FlexDirection::Row, direction, ownerWidth));

      child->setLayoutComputedFlexBasis(
          yoga::maxOrDefined(
              child->getResolvedDimension(
                  direction, Dimension::Width, ownerWidth, ownerWidth),
              paddingAndBorder));
    } else if (!isMainAxisRow && isColumnStyleDimDefined) {
      // The height is definite, so use that as the flex basis.
      const FloatOptional paddingAndBorder =
          FloatOptional(paddingAndBorderForAxis(
              child, FlexDirection::Column, direction, ownerWidth));
      child->setLayoutComputedFlexBasis(
          yoga::maxOrDefined(
              child->getResolvedDimension(
                  direction, Dimension::Height, ownerHeight, ownerWidth),
              paddingAndBorder));
    } else {
      // Compute the flex basis and hypothetical main size (i.e. the clamped
      // flex basis).
      childWidthSizingMode = SizingMode::MaxContent;
      childHeightSizingMode = SizingMode::MaxContent;

      // Compute the margins only where a size includes them: a definite one
      // here, and one the aspect ratio transfers below
      const auto aspectRatio = child->style().aspectRatio();
      const float marginRow = aspectRatio.isDefined()
          ? child->style().computeMarginForAxis(FlexDirection::Row, ownerWidth)
          : 0.0f;
      const float marginColumn = aspectRatio.isDefined()
          ? child->style().computeMarginForAxis(
                FlexDirection::Column, ownerWidth)
          : 0.0f;

      if (isRowStyleDimDefined) {
        childWidth =
            child
                ->getResolvedDimension(
                    direction, Dimension::Width, ownerWidth, ownerWidth)
                .unwrap() +
            child->style().computeMarginForAxis(FlexDirection::Row, ownerWidth);
        childWidthSizingMode = SizingMode::StretchFit;
      }
      if (isColumnStyleDimDefined) {
        childHeight =
            child
                ->getResolvedDimension(
                    direction, Dimension::Height, ownerHeight, ownerWidth)
                .unwrap() +
            child->style().computeMarginForAxis(
                FlexDirection::Column, ownerWidth);
        childHeightSizingMode = SizingMode::StretchFit;
      }

      // The W3C spec doesn't say anything about the 'overflow' property, but
      // all major browsers appear to implement the following logic. A row that
      // shrinks its items to fit the space available would do so in this
      // measure too, and its flex base size in a row is its max-content width
      // (css-flexbox-1 §9.2, step 3E), so measure it without that space. Other
      // items keep the space, so that text in them wraps to it.
      const bool isRowThatShrinksToFit = isMainAxisRow &&
          isRow(child->style().flexDirection()) && !child->hasMeasureFunc() &&
          !child->hasErrata(Errata::StretchFlexBasis) &&
          !child->hasErrata(Errata::FitContentRowKeepsMaxContentWidth);
      if (!isRowThatShrinksToFit &&
          ((!isMainAxisRow && node->style().overflow() == Overflow::Scroll) ||
           node->style().overflow() != Overflow::Scroll)) {
        if (yoga::isUndefined(childWidth) && yoga::isDefined(width)) {
          childWidth = width;
          childWidthSizingMode = SizingMode::FitContent;
        }
      }

      // A zero-intrinsic-height column subtree has the same layout with an
      // unbounded height, allowing its measurement cache to survive unrelated
      // size changes elsewhere in a vertical scroll subtree.
      const bool parentDoesNotScroll =
          node != nullptr && node->style().overflow() != Overflow::Scroll;
      bool applyHeightFitContent = isMainAxisRow || parentDoesNotScroll;
      if (node->getConfig()->isExperimentalFeatureEnabled(
              ExperimentalFeature::FixFlexBasisFitContent)) {
        const bool childHadOverflow = child != nullptr && child->isDirty() &&
            child->getLayout().hadOverflow();
        const bool hasHeightIndependentSubtree = node != nullptr &&
            child != nullptr && !isMainAxisRow && parentDoesNotScroll &&
            yoga::isUndefined(childHeight) && yoga::isDefined(height) &&
            isColumnStretchEdge(node, child) &&
            isInColumnStretchScrollSubtree(node) &&
            canSkipHeightFitContent(child);
        if (hasHeightIndependentSubtree && childHadOverflow) {
          child->setLayoutHadOverflow(false);
        }
        if (hasHeightIndependentSubtree) {
          applyHeightFitContent = false;
        }
      }
      if (applyHeightFitContent && yoga::isUndefined(childHeight) &&
          yoga::isDefined(height)) {
        childHeight = height;
        childHeightSizingMode = SizingMode::FitContent;
      }

      if (aspectRatio.isDefined()) {
        if (!isMainAxisRow && childWidthSizingMode == SizingMode::StretchFit) {
          childHeight = usesContentBoxAspectRatio(child) ? marginColumn +
                  transferBoundedContentBoxCrossSize(child,
                                                     childWidth - marginRow,
                                                     FlexDirection::Row,
                                                     direction,
                                                     ownerWidth,
                                                     ownerWidth)
                                                         : marginColumn +
                  (childWidth - marginRow) / aspectRatio.unwrap();
          childHeightSizingMode = SizingMode::StretchFit;
        } else if (
            isMainAxisRow && childHeightSizingMode == SizingMode::StretchFit) {
          childWidth = usesContentBoxAspectRatio(child) ? marginRow +
                  transferBoundedContentBoxCrossSize(child,
                                                     childHeight - marginColumn,
                                                     FlexDirection::Column,
                                                     direction,
                                                     ownerHeight,
                                                     ownerWidth)
                                                        : marginRow +
                  (childHeight - marginColumn) * aspectRatio.unwrap();
          childWidthSizingMode = SizingMode::StretchFit;
        }
      }

      // If child has no defined size in the cross axis and is set to stretch,
      // set the cross axis to be measured exactly with the available inner
      // width

      const bool hasExactWidth =
          yoga::isDefined(width) && widthMode == SizingMode::StretchFit;
      const bool childWidthStretch =
          resolveChildAlignment(node, child) == Align::Stretch &&
          childWidthSizingMode != SizingMode::StretchFit;
      if (!isMainAxisRow && !isRowStyleDimDefined && hasExactWidth &&
          childWidthStretch &&
          (!aspectRatio.isDefined() ||
           child->hasErrata(Errata::FlexAspectRatioOverridesCrossSize) ||
           canStretchAspectRatioItemForBasis(
               node, child, FlexDirection::Row, direction, ownerWidth))) {
        childWidth = width;
        childWidthSizingMode = SizingMode::StretchFit;
        if (aspectRatio.isDefined()) {
          childHeight = usesContentBoxAspectRatio(child)
              ? marginColumn +
                  transferBoundedContentBoxCrossSize(
                      child,
                      childWidth - marginRow,
                      FlexDirection::Row,
                      direction,
                      ownerWidth,
                      ownerWidth)
              : (childWidth - marginRow) / aspectRatio.unwrap();
          childHeightSizingMode = SizingMode::StretchFit;
        }
      }

      const bool hasExactHeight =
          yoga::isDefined(height) && heightMode == SizingMode::StretchFit;
      const bool childHeightStretch =
          resolveChildAlignment(node, child) == Align::Stretch &&
          childHeightSizingMode != SizingMode::StretchFit;
      if (isMainAxisRow && hasExactHeight && childHeightStretch &&
          hasStretchableCrossSize(
              node, child, FlexDirection::Column, ownerHeight) &&
          (!aspectRatio.isDefined() ||
           child->hasErrata(Errata::FlexAspectRatioOverridesCrossSize) ||
           canStretchAspectRatioItemForBasis(
               node, child, FlexDirection::Column, direction, ownerHeight))) {
        childHeight = height;
        childHeightSizingMode = SizingMode::StretchFit;

        if (aspectRatio.isDefined()) {
          childWidth = usesContentBoxAspectRatio(child)
              ? marginRow +
                  transferBoundedContentBoxCrossSize(
                      child,
                      childHeight - marginColumn,
                      FlexDirection::Column,
                      direction,
                      ownerHeight,
                      ownerWidth)
              : (childHeight - marginColumn) * aspectRatio.unwrap();
          childWidthSizingMode = SizingMode::StretchFit;
        }
      }

      constrainMaxSizeForMode(
          child,
          direction,
          FlexDirection::Row,
          ownerWidth,
          ownerWidth,
          &childWidthSizingMode,
          &childWidth);
      constrainMaxSizeForMode(
          child,
          direction,
          FlexDirection::Column,
          ownerHeight,
          ownerWidth,
          &childHeightSizingMode,
          &childHeight);

      // Measure the child
      calculateLayoutInternal(
          child,
          childWidth,
          childHeight,
          direction,
          childWidthSizingMode,
          childHeightSizingMode,
          ownerWidth,
          ownerHeight,
          false,
          LayoutPassReason::kMeasureChild,
          layoutMarkerData,
          depth,
          generationCount);

      child->setLayoutComputedFlexBasis(FloatOptional(
          yoga::maxOrDefined(
              child->getLayout().measuredDimension(dimension(mainAxis)),
              paddingAndBorderForAxis(
                  child, mainAxis, direction, ownerWidth))));
    }
  }

  bool isRowContributionInPlaceOfFlexBasis = false;
  if constexpr (!useRowContributions) {
    if (flexBasisCapsContent != flexBasisFloorsContent) {
      const float flexBasis = yoga::maxOrDefined(
          resolvedFlexBasis.unwrap(),
          paddingAndBorderForAxis(child, mainAxis, direction, ownerWidth));
      const float contentSize = child->getLayout().computedFlexBasis.unwrap();
      child->setLayoutComputedFlexBasis(FloatOptional(
          flexBasisCapsContent ? yoga::minOrDefined(contentSize, flexBasis)
                               : yoga::maxOrDefined(contentSize, flexBasis)));
    }
  } else if (
      usesMaxContentContribution &&
      (takesRowContributions ||
       flexBasisCapsContent != flexBasisFloorsContent)) {
    const float flexBasis = yoga::maxOrDefined(
        resolvedFlexBasis.unwrap(),
        paddingAndBorderForAxis(child, mainAxis, direction, ownerWidth));
    float flexBaseSize = child->getLayout().computedFlexBasis.unwrap();
    if (flexBasisCapsContent) {
      flexBaseSize = yoga::minOrDefined(flexBaseSize, flexBasis);
    }
    if (flexBasisFloorsContent) {
      flexBaseSize = yoga::maxOrDefined(flexBaseSize, flexBasis);
    }
    if (isFlexibleLengthInContentSizedRow) {
      // Keep the flex basis where the item's minimum and maximum widths bound
      // it and the contribution to the same size, so that the row is not laid
      // out again for a difference that a flex line would remove
      const auto withinMinAndMax = [&](float size) {
        return boundAxisWithinMinAndMax(
                   child,
                   direction,
                   mainAxis,
                   FloatOptional(size),
                   mainAxisOwnerSize,
                   ownerWidth)
            .unwrap();
      };
      if (withinMinAndMax(flexBaseSize) == withinMinAndMax(flexBasis)) {
        flexBaseSize = flexBasis;
      }
    }
    child->setLayoutComputedFlexBasis(FloatOptional(flexBaseSize));
    isRowContributionInPlaceOfFlexBasis =
        takesRowContributions && flexBaseSize != flexBasis;
  }
  child->setLayoutComputedFlexBasisGeneration(generationCount);

  return isRowContributionInPlaceOfFlexBasis;
}

template <bool useRowContributions>
#if defined(__clang__)
[[gnu::always_inline]] inline
#endif
    FlexBasisResult computeFlexBasisForChildren(
        yoga::Node* const node,
        const float availableInnerWidth,
        const float availableInnerHeight,
        const float ownerWidth,
        const float ownerHeight,
        SizingMode widthSizingMode,
        SizingMode heightSizingMode,
        Direction direction,
        FlexDirection mainAxis,
        bool performLayout,
        LayoutData& layoutMarkerData,
        const uint32_t depth,
        const uint32_t generationCount) {
  FlexBasisResult result;
  YGNodeRef singleFlexChild = nullptr;
  auto children = node->getLayoutChildren();
  SizingMode sizingModeMainDim =
      isRow(mainAxis) ? widthSizingMode : heightSizingMode;
  // If there is only one child with flexGrow + flexShrink it means we can set
  // the computedFlexBasis to 0 instead of measuring and shrinking / flexing the
  // child to exactly match the remaining space
  if (sizingModeMainDim == SizingMode::StretchFit) {
    for (auto child : children) {
      if (child->isNodeFlexible()) {
        if (singleFlexChild != nullptr ||
            yoga::inexactEquals(child->resolveFlexGrow(), 0.0f) ||
            yoga::inexactEquals(child->resolveFlexShrink(), 0.0f)) {
          // There is already a flexible child, or this flexible child doesn't
          // have flexGrow and flexShrink, abort
          singleFlexChild = nullptr;
          break;
        } else {
          singleFlexChild = child;
        }
      }
    }
  }

  // A row sized by its content takes contributions from its items that have a
  // length flex basis and can flex, and is then laid out again at the width
  // they give. A row that has an item whose minimum width is above its maximum
  // keeps its flex bases instead: bounding a size within such a minimum and
  // maximum gives a different answer each time it is applied, so the two
  // passes would not agree. Look for such an item only once an item could
  // contribute.
  std::optional<bool> hasConflictingItem;
  for (auto child : children) {
    child->processDimensions();
    if (child->style().display() == Display::None) {
      // Only mutate display: none children during layout passes. Zeroing them
      // out during measure-only passes contributes nothing to the measurement,
      // but sets `hasNewLayout` on nodes the parent's layout pass may never
      // visit (e.g. when its layout is restored from cache, skipping
      // `cloneChildrenIfNeeded()`). Such a leaked flag survives the commit and
      // is copied into lazily-shared clones, later tripping the ownership
      // assertion in `YogaLayoutableShadowNode::layout`.
      if (performLayout) {
        zeroOutLayoutRecursively(child);
        child->setHasNewLayout(true);
        child->setDirty(false);
      }
      continue;
    }
    if (performLayout) {
      // Set the initial position (relative to the owner).
      const Direction childDirection = child->resolveDirection(direction);
      child->setPosition(
          childDirection, availableInnerWidth, availableInnerHeight);
    }

    if (child->style().positionType() == PositionType::Absolute) {
      continue;
    }
    // Flex a sole item whose grow or shrink factor is below one from its flex
    // basis, as it takes only that fraction of the free space. Recompute the
    // basis in case a preceding layout took the zero shortcut or the owner's
    // width changed the percentage basis or padding.
    if (child == singleFlexChild &&
        !node->hasErrata(Errata::FlexFactorSumBelowOneIgnored) &&
        (child->resolveFlexGrow() < 1 || child->resolveFlexShrink() < 1)) {
      child->setLayoutComputedFlexBasis(FloatOptional{});
      singleFlexChild = nullptr;
    }
    if (child == singleFlexChild) {
      child->setLayoutComputedFlexBasisGeneration(generationCount);
      child->setLayoutComputedFlexBasis(FloatOptional(0));
    } else {
      const auto flexBasis = child->processFlexBasis();
      bool takesRowContributions = false;
      if constexpr (useRowContributions) {
        if (flexBasis.isPoints() && child->isNodeFlexible()) {
          if (!hasConflictingItem.has_value()) {
            hasConflictingItem = hasItemWithConflictingWidthBounds(
                node, direction, availableInnerWidth);
          }
          takesRowContributions = !*hasConflictingItem;
        }
      }
      const bool tookContribution =
          computeFlexBasisForChild<useRowContributions>(
              node,
              child,
              availableInnerWidth,
              widthSizingMode,
              availableInnerHeight,
              ownerWidth,
              ownerHeight,
              heightSizingMode,
              direction,
              layoutMarkerData,
              depth,
              generationCount,
              flexBasis,
              takesRowContributions);
      result.hasRowContribution |= tookContribution;
    }

    result.totalOuterFlexBasis +=
        (child->getLayout().computedFlexBasis.unwrap() +
         child->style().computeMarginForAxis(mainAxis, availableInnerWidth));
  }

  return result;
}
// Emit the ordinary child loop in FlexBasis.cpp. Clang can inline its
// definition into the layout pass when the caller and the loop are compiled
// together.
extern template FlexBasisResult computeFlexBasisForChildren<false>(
    yoga::Node* const node,
    const float availableInnerWidth,
    const float availableInnerHeight,
    const float ownerWidth,
    const float ownerHeight,
    SizingMode widthSizingMode,
    SizingMode heightSizingMode,
    Direction direction,
    FlexDirection mainAxis,
    bool performLayout,
    LayoutData& layoutMarkerData,
    const uint32_t depth,
    const uint32_t generationCount);
} // namespace facebook::yoga
