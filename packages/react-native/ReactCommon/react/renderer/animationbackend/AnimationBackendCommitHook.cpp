/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/renderer/animationbackend/AnimationBackendCommitHook.h>

#include <utility>
#ifdef RN_SERIALIZABLE_STATE
#include "BinaryAnimatedProps.h"
#endif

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

  auto committed = animatedPropsRegistry_->getMap(shadowTree.getSurfaceId());
  if (!committed.first || committed.first->empty() || !committed.second) {
    return newRootShadowNode;
  }
  const auto& surfaceFamilies = *committed.first;
  const auto& updates = *committed.second;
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
#ifdef RN_SERIALIZABLE_STATE
              const auto& viewRecords = snapshot->records;
#endif
              if (!snapshot->propNames.empty() || snapshot->rawProps
#ifdef RN_SERIALIZABLE_STATE
                  || !viewRecords.empty()
#endif
              ) {
                PropsParserContext propsParserContext{
                    shadowNode.getSurfaceId(),
                    *shadowNode.getContextContainer()};
#ifdef RN_SERIALIZABLE_STATE
                if (!viewRecords.empty() &&
                    !supportsBinaryAnimatedProps(*shadowNode.getProps())) {
                  auto raw = snapshot->rawProps ? *snapshot->rawProps
                                                : folly::dynamic::object();
                  mergeAnimatedRawProps(
                      raw, decodeBinaryAnimatedProps(viewRecords));
                  newProps = shadowNode.getComponentDescriptor().cloneProps(
                      propsParserContext,
                      shadowNode.getProps(),
                      RawProps(std::move(raw)));
                } else
#endif
                    if (snapshot->rawProps) {
                  newProps = shadowNode.getComponentDescriptor().cloneProps(
                      propsParserContext,
                      shadowNode.getProps(),
                      RawProps(*snapshot->rawProps));
                } else {
                  newProps = shadowNode.getComponentDescriptor().cloneProps(
                      propsParserContext, shadowNode.getProps(), {});
                }
                if (!snapshot->propNames.empty()
#ifdef RN_SERIALIZABLE_STATE
                    || !viewRecords.empty()
#endif
                ) {
                  viewProps = std::const_pointer_cast<BaseViewProps>(
                      std::dynamic_pointer_cast<const BaseViewProps>(newProps));
                }
              }

              if (viewProps) {
                for (const auto& propName : snapshot->propNames) {
                  updateProp(propName, *viewProps, *snapshot);
                }
              }

#ifdef RN_SERIALIZABLE_STATE
              if (viewProps && supportsBinaryAnimatedProps(*newProps) &&
                  !viewRecords.empty()) {
                applyBinaryAnimatedProps(*viewProps, viewRecords);
              }
#endif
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
