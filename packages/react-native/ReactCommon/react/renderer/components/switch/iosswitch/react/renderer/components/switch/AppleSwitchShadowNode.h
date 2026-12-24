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
#include <react/renderer/graphics/Size.h>

namespace facebook::react {

extern const char AppleSwitchComponentName[];

/*
 * State for <Switch> component.
 */
struct SwitchState final {
  // Frame size of the native switch.
  Size switchSize{};
};

/*
 * `ShadowNode` for <IOSSwitch> component.
 */
class SwitchShadowNode final
    : public ConcreteViewShadowNode<AppleSwitchComponentName, SwitchProps, SwitchEventEmitter, SwitchState> {
 public:
  using ConcreteViewShadowNode::ConcreteViewShadowNode;

  static constexpr ShadowNodeTraits BaseTraits()
  {
    auto traits = ConcreteViewShadowNode::BaseTraits();
    traits.set(ShadowNodeTraits::Trait::LeafYogaNode);
    traits.set(ShadowNodeTraits::Trait::MeasurableYogaNode);
    return traits;
  }

  static SwitchState initialStateData(
      const Props::Shared &props,
      const ShadowNodeFamily::Shared &family,
      const ComponentDescriptor &componentDescriptor);

  /*
   * Sets the size that new nodes start with. Thread-safe.
   */
  static void setInitialSwitchSize(Size size);

#pragma mark - LayoutableShadowNode

  Size measureContent(const LayoutContext &layoutContext, const LayoutConstraints &layoutConstraints) const override;
};

} // namespace facebook::react
