/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <react/renderer/components/virtuallist/RNVirtualListSlotShadowNode.h>
#include <react/renderer/core/ConcreteComponentDescriptor.h>

namespace facebook::react {

class RNVirtualListSlotComponentDescriptor final : public ConcreteComponentDescriptor<RNVirtualListSlotShadowNode> {
 public:
  using ConcreteComponentDescriptor::ConcreteComponentDescriptor;

  void adopt(ShadowNode &shadowNode) const override
  {
    static_cast<RNVirtualListSlotShadowNode &>(shadowNode).configureSlotLayout();
    ConcreteComponentDescriptor::adopt(shadowNode);
  }
};

} // namespace facebook::react
