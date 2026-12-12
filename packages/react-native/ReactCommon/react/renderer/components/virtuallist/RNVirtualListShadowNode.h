/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <react/renderer/components/FBReactNativeSpec/EventEmitters.h>
#include <react/renderer/components/FBReactNativeSpec/Props.h>
#include <react/renderer/components/view/ConcreteViewShadowNode.h>
#include <react/renderer/components/virtuallist/RNVirtualListState.h>
#include <react/renderer/graphics/Transform.h>

namespace facebook::react {

constexpr const char RNVirtualListComponentName[] = "RNVirtualList";

class RNVirtualListShadowNode final : public ConcreteViewShadowNode<
                                          RNVirtualListComponentName,
                                          RNVirtualListProps,
                                          RNVirtualListEventEmitter,
                                          RNVirtualListState> {
 public:
  using ConcreteViewShadowNode::ConcreteViewShadowNode;

  static constexpr ShadowNodeTraits BaseTraits()
  {
    auto traits = ConcreteViewShadowNode::BaseTraits();
    traits.set(ShadowNodeTraits::Trait::Unstable_uncullableView);
    return traits;
  }

  Point getContentOriginOffset(bool includeTransform) const override
  {
    const auto &stateData = getStateData();
    const auto contentOffset = stateData.contentOffset;
    const auto transform = includeTransform ? getTransform() : Transform::Identity();
    const auto result = transform * Vector{.x = -contentOffset.x, .y = -contentOffset.y, .z = 0.0f, .w = 1.0f};
    return {.x = result.x, .y = result.y};
  }
};

} // namespace facebook::react
