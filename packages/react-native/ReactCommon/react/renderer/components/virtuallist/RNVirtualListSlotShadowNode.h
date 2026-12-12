/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <cmath>

#include <react/renderer/components/FBReactNativeSpec/EventEmitters.h>
#include <react/renderer/components/FBReactNativeSpec/Props.h>
#include <react/renderer/components/view/ConcreteViewShadowNode.h>
#include <react/renderer/components/virtuallist/RNVirtualListSlotState.h>

namespace facebook::react {

constexpr const char RNVirtualListSlotComponentName[] = "RNVirtualListSlot";

/**
 * ShadowNode for each recycled slot inside <RNVirtualList>.
 *
 * Configures Yoga as an independent full-width overlay (position: absolute;
 * left: 0; right: 0; top: <state.offsetY>) so each slot measures its natural
 * content height independently while exposing its real content-space Y
 * position to the Fabric ShadowTree (`measure`, `getBoundingClientRect`,
 * `IntersectionObserver`, and C++ hit testing).
 */
class RNVirtualListSlotShadowNode final : public ConcreteViewShadowNode<
                                              RNVirtualListSlotComponentName,
                                              RNVirtualListSlotProps,
                                              RNVirtualListSlotEventEmitter,
                                              RNVirtualListSlotState> {
 public:
  using ConcreteViewShadowNode::ConcreteViewShadowNode;

  static constexpr ShadowNodeTraits BaseTraits()
  {
    auto traits = ConcreteViewShadowNode::BaseTraits();
    traits.set(ShadowNodeTraits::Trait::Unstable_uncullableView);
    return traits;
  }

  void configureSlotLayout() const
  {
    ensureUnsealed();
    const auto &currentStyle = yogaNode_.style();
    const auto zero = yoga::StyleLength::points(0);
    const auto undef = yoga::StyleLength::undefined();
    const bool horizontal = getConcreteProps().horizontal;
    const auto &state = getStateData();

    if (horizontal) {
      const Float rawX = state.offsetX;
      const auto left = yoga::StyleLength::points(std::isfinite(rawX) ? rawX : 0.0f);
      if (currentStyle.positionType() == yoga::PositionType::Absolute &&
          currentStyle.position(yoga::Edge::Top) == zero && currentStyle.position(yoga::Edge::Bottom) == zero &&
          currentStyle.position(yoga::Edge::Left) == left && currentStyle.position(yoga::Edge::Right) == undef) {
        return;
      }
      auto style = currentStyle;
      style.setPositionType(yoga::PositionType::Absolute);
      style.setPosition(yoga::Edge::Top, zero);
      style.setPosition(yoga::Edge::Bottom, zero);
      style.setPosition(yoga::Edge::Left, left);
      style.setPosition(yoga::Edge::Right, undef);
      yogaNode_.setStyle(style);
      yogaNode_.setDirty(true);
    } else {
      const Float rawY = state.offsetY;
      const auto top = yoga::StyleLength::points(std::isfinite(rawY) ? rawY : 0.0f);
      if (currentStyle.positionType() == yoga::PositionType::Absolute &&
          currentStyle.position(yoga::Edge::Left) == zero && currentStyle.position(yoga::Edge::Right) == zero &&
          currentStyle.position(yoga::Edge::Top) == top && currentStyle.position(yoga::Edge::Bottom) == undef) {
        return;
      }
      auto style = currentStyle;
      style.setPositionType(yoga::PositionType::Absolute);
      style.setPosition(yoga::Edge::Left, zero);
      style.setPosition(yoga::Edge::Right, zero);
      style.setPosition(yoga::Edge::Top, top);
      style.setPosition(yoga::Edge::Bottom, undef);
      yogaNode_.setStyle(style);
      yogaNode_.setDirty(true);
    }
  }
};

} // namespace facebook::react
