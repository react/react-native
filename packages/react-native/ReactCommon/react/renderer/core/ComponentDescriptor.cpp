/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ComponentDescriptor.h"

#include <react/renderer/core/ConditionalProps.h>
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
  if (!props || !props->resolvedConditionalValues) {
    return nullptr;
  }

  ResolvedConditionalValues nextResolved{};
  auto patch = prepareConditionalValuesRefresh(
      *props->resolvedConditionalValues, mediaFeatures, nextResolved);
  if (!patch.has_value()) {
    return nullptr;
  }

  PropsParserContext refreshContext{
      context.surfaceId, context.contextContainer};
  refreshContext.conditionalValuesRefresh = &nextResolved;
  return cloneProps(refreshContext, props, RawProps(std::move(*patch)));
}

} // namespace facebook::react
