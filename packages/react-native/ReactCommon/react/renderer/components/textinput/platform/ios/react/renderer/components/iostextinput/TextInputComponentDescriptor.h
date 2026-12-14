/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <React/RendererCore.h>
#include <react/renderer/components/iostextinput/TextInputShadowNode.h>

namespace facebook::react {

/*
 * Descriptor for <TextInput> component.
 */
class TextInputComponentDescriptor final : public ConcreteComponentDescriptor<TextInputShadowNode> {
 public:
  TextInputComponentDescriptor(const ComponentDescriptorParameters &parameters)
      : ConcreteComponentDescriptor<TextInputShadowNode>(parameters),
        textLayoutManager_(std::make_shared<TextLayoutManager>(contextContainer_)),
        bridgeModuleDecorator_(
            contextContainer_->find<std::shared_ptr<void>>("RCTBridgeModuleDecorator").value_or(nullptr))
  {
  }

  State::Shared createInitialState(const Props::Shared &props, const ShadowNodeFamily::Shared &family) const override
  {
    auto stateData = TextInputShadowNode::initialStateData(props, family, *this);
    stateData.bridgeModuleDecorator = bridgeModuleDecorator_;
    return std::make_shared<TextInputShadowNode::ConcreteState>(
        std::make_shared<const TextInputState>(std::move(stateData)), family);
  }

 protected:
  void adopt(ShadowNode &shadowNode) const override
  {
    ConcreteComponentDescriptor::adopt(shadowNode);

    auto &concreteShadowNode = static_cast<TextInputShadowNode &>(shadowNode);
    concreteShadowNode.setTextLayoutManager(textLayoutManager_);
  }

 private:
  const std::shared_ptr<TextLayoutManager> textLayoutManager_;
  const std::shared_ptr<void> bridgeModuleDecorator_;
};

} // namespace facebook::react
