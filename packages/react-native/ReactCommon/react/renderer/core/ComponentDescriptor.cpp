/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ComponentDescriptor.h"

#include <react/renderer/core/ConditionalValues.h>
#include <react/utils/ContextContainer.h>

namespace facebook::react {

ComponentDescriptor::ComponentDescriptor(
    const ComponentDescriptorParameters& parameters,
    RawPropsParser&& rawPropsParser)
    : eventDispatcher_(parameters.eventDispatcher),
      contextContainer_(parameters.contextContainer),
      flavor_(parameters.flavor),
      rawPropsParser_(std::move(rawPropsParser)) {}

const std::shared_ptr<const ContextContainer>&
ComponentDescriptor::getContextContainer() const {
  return contextContainer_;
}

Props::Shared ComponentDescriptor::clonePropsWithMediaFeatures(
    const PropsParserContext& context,
    const Props::Shared& props,
    const MediaFeatures& mediaFeatures) const {
  if (!props || !props->conditionalPropsState) {
    return nullptr;
  }

  ConditionalPropsState nextState{};
  auto patch = prepareConditionalValuesRefresh(
      *props->conditionalPropsState, mediaFeatures, nextState);
  if (!patch.has_value()) {
    return nullptr;
  }

  PropsParserContext refreshContext{
      context.surfaceId, context.contextContainer};
  refreshContext.conditionalRefreshState = &nextState;
  return cloneProps(refreshContext, props, RawProps(std::move(*patch)));
}

const ContextContainer* ComponentDescriptor::resolveMediaContextContainer(
    const PropsParserContext& context) const {
  if (contextContainer_ != nullptr &&
      contextContainer_
          ->find<std::shared_ptr<MediaFeaturesStore>>(kMediaFeaturesStoreKey)
          .has_value()) {
    return contextContainer_.get();
  }
  return &context.contextContainer;
}

} // namespace facebook::react
