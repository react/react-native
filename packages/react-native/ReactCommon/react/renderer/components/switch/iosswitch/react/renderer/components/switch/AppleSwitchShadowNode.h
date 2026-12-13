/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <TargetConditionals.h>

#include <react/renderer/components/FBReactNativeSpec/EventEmitters.h>
#include <react/renderer/components/FBReactNativeSpec/Props.h>
#include <react/renderer/components/view/ConcreteViewShadowNode.h>

namespace facebook::react {

extern const char AppleSwitchComponentName[];

/*
 * `ShadowNode` for <IOSSwitch> component.
 */
class SwitchShadowNode final
    : public ConcreteViewShadowNode<AppleSwitchComponentName, SwitchProps, SwitchEventEmitter> {
 public:
#if TARGET_OS_OSX
  using ConcreteViewShadowNode::ConcreteViewShadowNode;
#else
  SwitchShadowNode(const ShadowNodeFragment &fragment, const ShadowNodeFamily::Shared &family, ShadowNodeTraits traits);
  SwitchShadowNode(const ShadowNode &sourceShadowNode, const ShadowNodeFragment &fragment);
#endif

  static constexpr ShadowNodeTraits BaseTraits()
  {
    auto traits = ConcreteViewShadowNode::BaseTraits();
    traits.set(ShadowNodeTraits::Trait::LeafYogaNode);
    traits.set(ShadowNodeTraits::Trait::MeasurableYogaNode);
    return traits;
  }

#pragma mark - LayoutableShadowNode

  Size measureContent(const LayoutContext &layoutContext, const LayoutConstraints &layoutConstraints) const override;

#if !TARGET_OS_OSX
 private:
  const Size intrinsicSize_;
#endif
};

} // namespace facebook::react
