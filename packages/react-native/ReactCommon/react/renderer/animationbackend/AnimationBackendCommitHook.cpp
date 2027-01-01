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

void removeAnimatedNativeProps(
    const ShadowNodeFamily& family,
    const folly::dynamic& animatedProps) {
  std::lock_guard<std::mutex> lock(family.nativePropsMutex);
  auto& nativeProps = family.nativeProps_DEPRECATED;
  if (nativeProps == nullptr || !nativeProps->props.isObject() ||
      !animatedProps.isObject()) {
    return;
  }

  // Animated keys take precedence over older setNativeProps values.
  auto changed = false;
  for (const auto& name : animatedProps.keys()) {
    if (nativeProps->props.erase(name.getString()) > 0) {
      changed = true;
    }
  }
  if (changed) {
    nativeProps->appliedProps = nullptr;
    if (nativeProps->props.empty()) {
      nativeProps.reset();
    }
  }
}

} // namespace

namespace animationbackend {

std::shared_ptr<ShadowNode> cloneWithNativeOverrides(
    const ShadowNode& shadowNode,
    const ShadowNodeFragment& fragment) {
  const auto& family = shadowNode.getFamily();
  const auto& componentDescriptor = shadowNode.getComponentDescriptor();

  std::shared_ptr<const Props> props;
  {
    std::lock_guard<std::mutex> lock(family.nativePropsMutex);
    const auto& nativeProps = family.nativeProps_DEPRECATED;
    if (nativeProps != nullptr && fragment.props != nullptr &&
        fragment.props != ShadowNodeFragment::propsPlaceholder() &&
        nativeProps->appliedProps != fragment.props) {
      auto propsParserContext = PropsParserContext{family.getSurfaceId(), {}};
      props = componentDescriptor.cloneProps(
          propsParserContext, fragment.props, RawProps(nativeProps->props));
      nativeProps->appliedProps = props;
    }
  }

  if (props) {
    return componentDescriptor.cloneShadowNode(
        shadowNode,
        {.props = std::move(props),
         .children = fragment.children,
         .state = fragment.state,
         .runtimeShadowNodeReference = fragment.runtimeShadowNodeReference});
  }

  return shadowNode.clone(fragment);
}

} // namespace animationbackend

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
                  auto animatedProps =
                      animationbackend::packPropsSnapshotForClone(*snapshot);
                  removeAnimatedNativeProps(
                      shadowNode.getFamily(), animatedProps);
                  newProps = shadowNode.getComponentDescriptor().cloneProps(
                      propsParserContext,
                      shadowNode.getProps(),
                      RawProps(std::move(animatedProps)));
                } else if (snapshot->rawProps) {
                  removeAnimatedNativeProps(
                      shadowNode.getFamily(), *snapshot->rawProps);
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
            return animationbackend::cloneWithNativeOverrides(
                shadowNode,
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
