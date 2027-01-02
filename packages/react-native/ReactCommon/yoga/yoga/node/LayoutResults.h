/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <array>
#include <iterator>
#include <vector>

#include <yoga/YGMacros.h>
#include <yoga/debug/AssertFatal.h>
#include <yoga/enums/Dimension.h>
#include <yoga/enums/Direction.h>
#include <yoga/enums/Edge.h>
#include <yoga/enums/PhysicalEdge.h>
#include <yoga/node/CachedMeasurement.h>
#include <yoga/numeric/FloatOptional.h>

namespace facebook::yoga {

// The bound that a flex distribution froze an item at (css-flexbox-1 §9.7,
// "Freeze over-flexed items")
enum class FlexFreeze : uint8_t { None, AtMinimum, AtMaximum };

struct LayoutResults {
  // This value was chosen based on empirical data:
  // 98% of analyzed layouts require less than 8 entries.
  static constexpr int32_t MaxCachedMeasurements = 8;

  static constexpr int32_t MaxOverflowMeasurements = 120;

  uint32_t computedFlexBasisGeneration = 0;
  FloatOptional computedFlexBasis = {};

  // Per-flex-item floor along the main axis derived from CSS Flexbox §4.5
  // automatic minimum sizing, applied when the parent's config does NOT carry
  // the `MinSizeUndefinedInsteadOfAuto` errata and the item has no explicit
  // main-axis `min-{width,height}`. Computed on first use by the shrink/grow
  // bound machinery and valid while `computedAutoMinMainSizeResolved()` is
  // set; `resolveFlexibleLength` resets both for each flex line. `Undefined`
  // means "no auto-min applies."
  FloatOptional computedAutoMinMainSize = {};

  // Memoized min-content sizes for §4.5, indexed by dimension, with the layout
  // generation each was computed in (0 for none). Like `cachedMeasurements`,
  // they hold until the node, its config or its direction changes. A leaf
  // stores its measured min-content without padding and border, which doesn't
  // depend on the owner. A container stores its full min-content, which
  // depends on `minContentOwnerWidth` when its own percentage padding, or a
  // percentage padding or margin below it, resolves against it
  // (`minContentResolvesAgainstOwnerWidth`).
  std::array<uint32_t, 2> minContentGeneration = {};
  std::array<float, 2> minContentOwnerWidth = {{YGUndefined, YGUndefined}};
  std::array<float, 2> minContent = {{YGUndefined, YGUndefined}};

  // Instead of recomputing the entire layout every single time, we cache some
  // information to break early when nothing changed
  uint32_t generationCount = 0;
  uint32_t configVersion = 0;
  Direction lastOwnerDirection = Direction::Inherit;
  bool holdsEarlierPassMeasurements = false;

  uint32_t nextCachedMeasurementsIndex = 0;
  std::array<CachedMeasurement, MaxCachedMeasurements> cachedMeasurements = {};
  std::vector<CachedMeasurement> overflowMeasurements;

  CachedMeasurement cachedLayout{};

  uint32_t cachedMeasurementsCount() const {
    return nextCachedMeasurementsIndex +
        static_cast<uint32_t>(overflowMeasurements.size());
  }

  void clearCachedMeasurements() {
    nextCachedMeasurementsIndex = 0;
    holdsEarlierPassMeasurements = false;
    overflowMeasurements.clear();
  }

  template <typename PredicateT>
  CachedMeasurement& addCachedMeasurement(PredicateT canOverflow) {
    if (nextCachedMeasurementsIndex == MaxCachedMeasurements) {
      if (!holdsEarlierPassMeasurements &&
          std::ssize(overflowMeasurements) < MaxOverflowMeasurements &&
          canOverflow()) {
        return overflowMeasurements.emplace_back();
      }
      clearCachedMeasurements();
    }
    return cachedMeasurements[nextCachedMeasurementsIndex++];
  }

  template <typename PredicateT>
  CachedMeasurement* findCachedMeasurement(PredicateT matches) {
    for (uint32_t i = 0; i < nextCachedMeasurementsIndex; i++) {
      if (matches(cachedMeasurements[i])) {
        return &cachedMeasurements[i];
      }
    }
    for (auto& measurement : overflowMeasurements) {
      if (matches(measurement)) {
        return &measurement;
      }
    }
    return nullptr;
  }

  Direction direction() const {
    return direction_;
  }

  void setDirection(Direction direction) {
    direction_ = direction;
  }

  bool hadOverflow() const {
    return hadOverflow_;
  }

  void setHadOverflow(bool hadOverflow) {
    hadOverflow_ = hadOverflow;
  }

  bool computedAutoMinMainSizeResolved() const {
    return computedAutoMinMainSizeResolved_;
  }

  void setComputedAutoMinMainSizeResolved(bool resolved) {
    computedAutoMinMainSizeResolved_ = resolved;
  }

  // Set by the first pass of a flex distribution and reset for each line
  FlexFreeze flexFreeze() const {
    return flexFreeze_;
  }

  void setFlexFreeze(FlexFreeze flexFreeze) {
    flexFreeze_ = flexFreeze;
  }

  bool minContentResolvesAgainstOwnerWidth(Dimension axis) const {
    return axis == Dimension::Width
        ? minContentWidthResolvesAgainstOwnerWidth_
        : minContentHeightResolvesAgainstOwnerWidth_;
  }

  void setMinContentResolvesAgainstOwnerWidth(Dimension axis, bool resolves) {
    if (axis == Dimension::Width) {
      minContentWidthResolvesAgainstOwnerWidth_ = resolves;
    } else {
      minContentHeightResolvesAgainstOwnerWidth_ = resolves;
    }
  }

  float dimension(Dimension axis) const {
    return dimensions_[yoga::to_underlying(axis)];
  }

  void setDimension(Dimension axis, float dimension) {
    dimensions_[yoga::to_underlying(axis)] = dimension;
  }

  float measuredDimension(Dimension axis) const {
    return measuredDimensions_[yoga::to_underlying(axis)];
  }

  float rawDimension(Dimension axis) const {
    return rawDimensions_[yoga::to_underlying(axis)];
  }

  void setMeasuredDimension(Dimension axis, float dimension) {
    measuredDimensions_[yoga::to_underlying(axis)] = dimension;
  }

  void setRawDimension(Dimension axis, float dimension) {
    rawDimensions_[yoga::to_underlying(axis)] = dimension;
  }

  float position(PhysicalEdge physicalEdge) const {
    return position_[yoga::to_underlying(physicalEdge)];
  }

  void setPosition(PhysicalEdge physicalEdge, float dimension) {
    position_[yoga::to_underlying(physicalEdge)] = dimension;
  }

  float margin(PhysicalEdge physicalEdge) const {
    return margin_[yoga::to_underlying(physicalEdge)];
  }

  void setMargin(PhysicalEdge physicalEdge, float dimension) {
    margin_[yoga::to_underlying(physicalEdge)] = dimension;
  }

  float border(PhysicalEdge physicalEdge) const {
    return border_[yoga::to_underlying(physicalEdge)];
  }

  void setBorder(PhysicalEdge physicalEdge, float dimension) {
    border_[yoga::to_underlying(physicalEdge)] = dimension;
  }

  float padding(PhysicalEdge physicalEdge) const {
    return padding_[yoga::to_underlying(physicalEdge)];
  }

  void setPadding(PhysicalEdge physicalEdge, float dimension) {
    padding_[yoga::to_underlying(physicalEdge)] = dimension;
  }

  YG_EXPORT bool operator==(LayoutResults layout) const;

 private:
  Direction direction_ : bitCount<Direction>() = Direction::Inherit;
  bool hadOverflow_ : 1 = false;
  bool computedAutoMinMainSizeResolved_ : 1 = false;
  bool minContentWidthResolvesAgainstOwnerWidth_ : 1 = false;
  bool minContentHeightResolvesAgainstOwnerWidth_ : 1 = false;
  FlexFreeze flexFreeze_ : 2 = FlexFreeze::None;

  std::array<float, 2> dimensions_ = {{YGUndefined, YGUndefined}};
  std::array<float, 2> measuredDimensions_ = {{YGUndefined, YGUndefined}};
  std::array<float, 2> rawDimensions_ = {{YGUndefined, YGUndefined}};
  std::array<float, 4> position_ = {};
  std::array<float, 4> margin_ = {};
  std::array<float, 4> border_ = {};
  std::array<float, 4> padding_ = {};
};

} // namespace facebook::yoga
