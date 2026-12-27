/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/renderer/animationbackend/AnimatedPropsSerializer.h>
#include <react/renderer/animationbackend/AnimationBackendCommitHook.h>

#include <utility>

namespace facebook::react {

namespace {

void markNativePropsApplied(const ShadowNode& shadowNode) {
  auto& family = shadowNode.getFamily();
  std::lock_guard<std::mutex> lock(family.nativePropsMutex);
  if (family.nativeProps_DEPRECATED != nullptr) {
    family.nativeProps_DEPRECATED->appliedProps = shadowNode.getProps();
  }
}

} // namespace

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
            if (auto updatesIter = updates.find(shadowNode.getTag());
                updatesIter != updates.end() &&
                surfaceFamilies.contains(shadowNode.getFamilyShared())) {
              const auto& snapshot = updatesIter->second;
              if (!snapshot->propNames.empty() || snapshot->rawProps) {
                PropsParserContext propsParserContext{
                    shadowNode.getSurfaceId(),
                    *shadowNode.getContextContainer()};
                if (!snapshot->propNames.empty()) {
                  newProps = shadowNode.getComponentDescriptor().cloneProps(
                      propsParserContext,
                      shadowNode.getProps(),
                      RawProps(
                          animationbackend::packPropsSnapshotForClone(
                              *snapshot)));
                } else if (snapshot->rawProps) {
                  newProps = shadowNode.getComponentDescriptor().cloneProps(
                      propsParserContext,
                      shadowNode.getProps(),
                      RawProps(*snapshot->rawProps));
                }
              }

              if (snapshot->text) {
                children =
                    childrenWithText(shadowNode, fragment, *snapshot->text);
              }
            }
            auto clonedShadowNode = shadowNode.clone(
                {.props = newProps,
                 .children = children,
                 .state = shadowNode.getState(),
                 .runtimeShadowNodeReference = true});
            if (newProps != ShadowNodeFragment::propsPlaceholder()) {
              markNativePropsApplied(*clonedShadowNode);
            }
            return clonedShadowNode;
          }));

  if (clonedRootShadowNode == nullptr) {
    return newRootShadowNode;
  }

  return clonedRootShadowNode;
}

} // namespace facebook::react
