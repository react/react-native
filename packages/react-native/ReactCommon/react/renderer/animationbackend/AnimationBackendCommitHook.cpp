/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <cxxreact/TraceSection.h>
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

static RootShadowNode::Unshared replayAnimatedProps(
    const RootShadowNode::Unshared& newRootShadowNode,
    const std::unordered_set<std::shared_ptr<const ShadowNodeFamily>>&
        surfaceFamilies,
    const SnapshotMap& updates
#ifdef RN_SERIALIZABLE_STATE
    ,
    const AnimatedRecordStore* records
#endif
) {
  if (surfaceFamilies.empty()) {
    return newRootShadowNode;
  }
  auto clonedRootShadowNode =
      std::static_pointer_cast<RootShadowNode>(newRootShadowNode->cloneMultiple(
          surfaceFamilies,
          [&surfaceFamilies,
           &updates
#ifdef RN_SERIALIZABLE_STATE
           ,
           records
#endif
  ](const ShadowNode& shadowNode, const ShadowNodeFragment& fragment) {
            auto newProps = ShadowNodeFragment::propsPlaceholder();
            auto children = fragment.children;
            std::shared_ptr<BaseViewProps> viewProps = nullptr;
            auto updatesIter = updates.find(shadowNode.getTag());
            static const PropsSnapshot emptySnapshot;
            const auto* snapshot = updatesIter == updates.end()
                ? &emptySnapshot
                : updatesIter->second.get();
#ifdef RN_SERIALIZABLE_STATE
            auto slot = records ? records->find(shadowNode.getTag()) : nullptr;
            auto values = slot && slot->family == shadowNode.getFamilyShared()
                ? records->records(*slot)
                : std::span<const int32_t>{};
#endif
            if (surfaceFamilies.contains(shadowNode.getFamilyShared()) &&
                (updatesIter != updates.end()
#ifdef RN_SERIALIZABLE_STATE
                 || !values.empty()
#endif
                     )) {
              if (!snapshot->propNames.empty() || snapshot->rawProps
#ifdef RN_SERIALIZABLE_STATE
                  || !values.empty()
#endif
              ) {
                PropsParserContext propsParserContext{
                    shadowNode.getSurfaceId(),
                    *shadowNode.getContextContainer()};
#ifdef RN_SERIALIZABLE_STATE
                if (!values.empty() &&
                    !supportsBinaryAnimatedProps(*shadowNode.getProps())) {
                  auto raw = snapshot->rawProps ? *snapshot->rawProps
                                                : folly::dynamic::object();
                  mergeAnimatedRawProps(raw, decodeBinaryAnimatedProps(values));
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
                    || !values.empty()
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
                  !values.empty()) {
                applyBinaryAnimatedProps(*viewProps, values);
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

RootShadowNode::Unshared AnimationBackendCommitHook::shadowTreeWillCommit(
    const ShadowTree& shadowTree,
    const RootShadowNode::Shared& oldRootShadowNode,
    const RootShadowNode::Unshared& newRootShadowNode,
    const ShadowTreeCommitOptions& commitOptions) noexcept {
  if (commitOptions.source != ShadowTreeCommitSource::React &&
      commitOptions.source != ShadowTreeCommitSource::AnimationEndSync &&
      commitOptions.source != ShadowTreeCommitSource::ReactRevisionMerge)
    return newRootShadowNode;
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    auto replay =
        animatedPropsRegistry_->snapshotForReplay(shadowTree.getSurfaceId());
    if (!replay)
      return newRootShadowNode;
    TraceSection trace(
        "AnimationBackendCommitHook::replay",
        "viewCount",
        replay->families.size());
    return replayAnimatedProps(
        newRootShadowNode, replay->families, replay->map, &replay->records);
  }
#endif
  auto snapshot = animatedPropsRegistry_->getMap(shadowTree.getSurfaceId());
  if (!snapshot.first || !snapshot.second)
    return newRootShadowNode;
  return replayAnimatedProps(
      newRootShadowNode,
      *snapshot.first,
      *snapshot.second
#ifdef RN_SERIALIZABLE_STATE
      ,
      nullptr
#endif
  );
}

} // namespace facebook::react
