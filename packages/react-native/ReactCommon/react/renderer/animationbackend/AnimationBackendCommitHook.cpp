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
  if (!committed) {
    return newRootShadowNode;
  }
  const auto& surfaceFamilies = committed->families;
  const auto& updates = committed->map;
#ifdef RN_SERIALIZABLE_STATE
  const auto& records = committed->records;
#endif
  auto clonedRootShadowNode =
      std::static_pointer_cast<RootShadowNode>(newRootShadowNode->cloneMultiple(
          surfaceFamilies,
          [&surfaceFamilies,
           &updates
#ifdef RN_SERIALIZABLE_STATE
           ,
           &records
#endif
  ](const ShadowNode& shadowNode, const ShadowNodeFragment& fragment) {
            static const PropsSnapshot emptySnapshot;
            auto newProps = ShadowNodeFragment::propsPlaceholder();
            auto children = fragment.children;
            std::shared_ptr<BaseViewProps> viewProps = nullptr;
            auto updatesIter = updates.find(shadowNode.getTag());
            const auto* snapshot = updatesIter == updates.end()
                ? &emptySnapshot
                : updatesIter->second.get();
#ifdef RN_SERIALIZABLE_STATE
            static const std::vector<int32_t> noRecords;
            auto recordsIter = records.find(shadowNode.getTag());
            const auto& viewRecords =
                recordsIter == records.end() ? noRecords : recordsIter->second;
#endif
            if ((updatesIter != updates.end()
#ifdef RN_SERIALIZABLE_STATE
                 || !viewRecords.empty()
#endif
                     ) &&
                surfaceFamilies.contains(shadowNode.getFamilyShared())) {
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
                viewProps = std::const_pointer_cast<BaseViewProps>(
                    std::dynamic_pointer_cast<const BaseViewProps>(newProps));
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
