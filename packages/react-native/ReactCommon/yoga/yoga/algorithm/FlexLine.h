/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <vector>

#include <yoga/Yoga.h>
#include <yoga/algorithm/OrderedChildren.h>
#include <yoga/event/event.h>
#include <yoga/node/Node.h>

namespace facebook::yoga {

// Whether the items of a line grow or shrink to fill it, which the sizes they
// would have without flexing decide (css-flexbox-1 §9.7, step 1).
enum class FlexFactorInUse : uint8_t { None, Grow, Shrink };

struct FlexLineRunningLayout {
  // Total flex grow factors of flex items which are to be laid in the current
  // line. This is decremented as free space is distributed.
  float totalFlexGrowFactors{0.0f};

  // Total flex shrink factors of flex items which are to be laid in the current
  // line. This is decremented as free space is distributed.
  float totalFlexShrinkScaledFactors{0.0f};

  // The amount of available space within inner dimensions of the line which may
  // still be distributed.
  float remainingFreeSpace{0.0f};

  // Set with remainingFreeSpace, before the free space is distributed.
  FlexFactorInUse flexFactorInUse{FlexFactorInUse::None};

  // The size of the mainDim for the row after considering size, padding, margin
  // and border of flex items. This is used to calculate maxLineDim after going
  // through all the rows to decide on the main axis size of owner.
  float mainDim{0.0f};

  // The size of the crossDim for the row after considering size, padding,
  // margin and border of flex items. Used for calculating containers crossSize.
  float crossDim{0.0f};
};

struct FlexLine {
  // List of children which are part of the line flow. This means they are not
  // positioned absolutely, or with `display: "none"`, and do not overflow the
  // available dimensions.
  const std::vector<yoga::Node*> itemsInFlow{};

  // Accumulation of the dimensions and margin of all the children on the
  // current line. This will be used in order to either set the dimensions of
  // the node if none already exist or to compute the remaining space left for
  // the flexible children.
  const float sizeConsumed{0.0f};

  // Number of edges along the line flow with an auto margin.
  const size_t numberOfAutoMargins{0};

  // Layout information about the line computed in steps after line-breaking
  FlexLineRunningLayout layout{};
};

// Calculates where a line starting at a given child should break, returning
// information about the collective children on the line and leaving the
// iterator at the first child of the next line.
//
// This function assumes that all the children of node have their
// computedFlexBasis properly computed (to do this, use the
// computeFlexBasisForChildren function).
FlexLine calculateFlexLine(
    yoga::Node* node,
    Direction ownerDirection,
    float itemOwnerWidth,
    float itemOwnerMainSize,
    float availableInnerWidth,
    float availableInnerMainDim,
    OrderedChildren::Iterator& iterator,
    OrderedChildren::Iterator childrenEnd,
    size_t lineCount);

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
    uint32_t generationCount);

} // namespace facebook::yoga
