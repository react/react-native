/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/renderer/animationbackend/AnimationBackendCommitHook.h>

#include <utility>

namespace facebook::react {

AnimationBackendCommitHook::AnimationBackendCommitHook(
    UIManager& uiManager,
    std::shared_ptr<AnimatedPropsRegistry> animatedPropsRegistry)
    : animatedPropsRegistry_(std::move(animatedPropsRegistry)) {
  uiManager.registerCommitHook(*this);
}

RootShadowNode::Unshared AnimationBackendCommitHook::shadowTreeWillCommit(
    const ShadowTree& shadowTree,
    const RootShadowNode::Shared& oldRootShadowNode,
    const RootShadowNode::Unshared& newRootShadowNode,
    const ShadowTreeCommitOptions& commitOptions) noexcept {
  if (commitOptions.source != ShadowTreeCommitSource::React &&
      commitOptions.source != ShadowTreeCommitSource::AnimationEndSync &&
      commitOptions.source != ShadowTreeCommitSource::ReactRevisionMerge) {
    return newRootShadowNode;
  }

  const auto res = animatedPropsRegistry_->getMap(shadowTree.getSurfaceId());
  if (!res.first || res.first->empty() || !res.second) {
    return newRootShadowNode;
  }
  const auto& surfaceFamilies = *res.first;
  const auto& updates = *res.second;
  auto clonedRootShadowNode =
      std::static_pointer_cast<RootShadowNode>(newRootShadowNode->cloneMultiple(
          surfaceFamilies,
          [&surfaceFamilies, &updates](
              const ShadowNode& shadowNode,
              const ShadowNodeFragment& fragment) {
            auto newProps = ShadowNodeFragment::propsPlaceholder();
            auto children = fragment.children;
            std::shared_ptr<BaseViewProps> viewProps = nullptr;
            if (auto updatesIter = updates.find(shadowNode.getTag());
                updatesIter != updates.end() &&
                surfaceFamilies.contains(shadowNode.getFamilyShared())) {
              const auto& snapshot = updatesIter->second;
              if (!snapshot->propNames.empty() || snapshot->rawProps) {
                PropsParserContext propsParserContext{
                    shadowNode.getSurfaceId(),
                    *shadowNode.getContextContainer()};
                if (snapshot->rawProps) {
                  newProps = shadowNode.getComponentDescriptor().cloneProps(
                      propsParserContext,
                      shadowNode.getProps(),
                      RawProps(*snapshot->rawProps));
                } else {
                  newProps = shadowNode.getComponentDescriptor().cloneProps(
                      propsParserContext, shadowNode.getProps(), {});
                }
                if (!snapshot->propNames.empty()) {
                  viewProps = std::const_pointer_cast<BaseViewProps>(
                      std::dynamic_pointer_cast<const BaseViewProps>(newProps));
                }
              }

              if (viewProps) {
                for (const auto& propName : snapshot->propNames) {
                  updateProp(propName, *viewProps, *snapshot);
                }
              }

              if (snapshot->text) {
                children =
                    childrenWithText(shadowNode, fragment, *snapshot->text);
              }
            }
            return shadowNode.clone(
                {.props = newProps,
                 .children = children,
                 .state = shadowNode.getState(),
                 .runtimeShadowNodeReference = true});
          }));

  if (clonedRootShadowNode == nullptr) {
    return newRootShadowNode;
  }

  return clonedRootShadowNode;
}

} // namespace facebook::react
