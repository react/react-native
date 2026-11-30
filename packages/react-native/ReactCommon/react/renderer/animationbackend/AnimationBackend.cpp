/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "AnimationBackend.h"
#include <cxxreact/TraceSection.h>
#include <folly/ScopeGuard.h>
#include "AnimatedPropsRegistry.h"
#include "AnimationBackendCommitHook.h"
#ifdef RN_SERIALIZABLE_STATE
#include "BinaryAnimatedProps.h"
#endif

#include <react/debug/react_native_assert.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/renderer/animationbackend/AnimatedPropsSerializer.h>
#include <react/renderer/graphics/Color.h>
#include <algorithm>
#include <chrono>
#include <utility>

namespace facebook::react {

static inline Props::Shared cloneProps(
    AnimatedProps& animatedProps,
    const ShadowNode& shadowNode) {
  if (!animatedProps.rawProps && animatedProps.props.empty()) {
    return ShadowNodeFragment::propsPlaceholder();
  }

  PropsParserContext propsParserContext{
      shadowNode.getSurfaceId(), *shadowNode.getContextContainer()};
  Props::Shared newProps;
  if (animatedProps.rawProps) {
    if (ReactNativeFeatureFlags::enableFabricCommitBranching()) {
      newProps = shadowNode.getComponentDescriptor().cloneProps(
          propsParserContext,
          shadowNode.getProps(),
          std::move(*animatedProps.rawProps));
    } else {
      newProps = shadowNode.getComponentDescriptor().cloneProps(
          propsParserContext,
          shadowNode.getProps(),
          RawProps(*animatedProps.rawProps));
    }
  } else {
    newProps = shadowNode.getComponentDescriptor().cloneProps(
        propsParserContext, shadowNode.getProps(), {});
  }

  if (!animatedProps.props.empty()) {
    if (auto viewProps = std::const_pointer_cast<BaseViewProps>(
            std::dynamic_pointer_cast<const BaseViewProps>(newProps))) {
      for (auto& animatedProp : animatedProps.props) {
        cloneProp(*viewProps, *animatedProp);
      }
    }
  }
  return newProps;
}
#ifdef RN_SERIALIZABLE_STATE
static std::span<const int32_t> viewRecords(
    const AnimatedRecordStore* records,
    Tag tag) {
  if (!records) {
    return {};
  }
  auto slot = records->find(tag);
  return slot ? records->records(*slot) : std::span<const int32_t>{};
}

static Props::Shared cloneProps(
    AnimatedProps& animatedProps,
    std::span<const int32_t> records,
    const ShadowNode& shadowNode) {
  if (records.empty()) {
    return cloneProps(animatedProps, shadowNode);
  }
  PropsParserContext propsParserContext{
      shadowNode.getSurfaceId(), *shadowNode.getContextContainer()};
  if (!supportsBinaryAnimatedProps(*shadowNode.getProps())) {
    auto raw = animationbackend::packAnimatedProps(animatedProps);
    mergeAnimatedRawProps(raw, decodeBinaryAnimatedProps(records));
    return shadowNode.getComponentDescriptor().cloneProps(
        propsParserContext, shadowNode.getProps(), RawProps(std::move(raw)));
  }
  auto newProps = animatedProps.rawProps || !animatedProps.props.empty()
      ? cloneProps(animatedProps, shadowNode)
      : shadowNode.getComponentDescriptor().cloneProps(
            propsParserContext, shadowNode.getProps(), {});
  applyBinaryAnimatedProps(
      *std::const_pointer_cast<BaseViewProps>(
          std::static_pointer_cast<const BaseViewProps>(newProps)),
      records);
  return newProps;
}
#endif

// Combines two mutations of the same view from one frame.
static void mergeMutation(
    AnimationMutation& existing,
    AnimationMutation&& incoming) {
  auto& props = existing.props;

  for (auto& animatedProp : incoming.props.props) {
    props.props.push_back(std::move(animatedProp));
  }
  if (incoming.props.rawProps) {
    if (props.rawProps) {
      auto merged = props.rawProps->toDynamic();
      mergeAnimatedRawProps(merged, incoming.props.rawProps->toDynamic());
      props.rawProps = std::make_unique<RawProps>(std::move(merged));
    } else {
      props.rawProps = std::move(incoming.props.rawProps);
    }
  }
  if (incoming.props.text) {
    props.text = std::move(incoming.props.text);
  }
  existing.hasLayoutUpdates |= incoming.hasLayoutUpdates;
}

AnimationBackend::AnimationBackend(
    std::shared_ptr<AnimationChoreographer> animationChoreographer,
    std::shared_ptr<UIManager> uiManager)
    : animatedPropsRegistry_(std::make_shared<AnimatedPropsRegistry>()),
      animationChoreographer_(std::move(animationChoreographer)),
      commitHook_(
          std::make_unique<AnimationBackendCommitHook>(
              *uiManager,
              animatedPropsRegistry_)),
      uiManager_(std::move(uiManager)) {
  react_native_assert(uiManager_.expired() == false);

  auto weakAnimatedPropsRegistry =
      std::weak_ptr<AnimatedPropsRegistry>(animatedPropsRegistry_);
  auto initializeSurfaceContext =
      [weakAnimatedPropsRegistry](const ShadowTree& shadowTree) {
        if (auto animatedPropsRegistry = weakAnimatedPropsRegistry.lock()) {
          animatedPropsRegistry->initializeSurface(shadowTree.getSurfaceId());
        }
      };

  if (auto lockedUIManager = uiManager_.lock()) {
    lockedUIManager->addOnSurfaceStartCallback(initializeSurfaceContext);
    lockedUIManager->getShadowTreeRegistry().enumerate(
        [&](const ShadowTree& shadowTree, bool& /*stop*/) {
          animatedPropsRegistry_->initializeSurface(shadowTree.getSurfaceId());
        });
  }
}

AnimationBackend::~AnimationBackend() {
  if (auto uiManager = uiManager_.lock()) {
    uiManager->unregisterCommitHook(*commitHook_);
  }
}

void AnimationBackend::unpackMutations(
    AnimationMutations& mutations,
    std::unordered_map<SurfaceId, SurfaceUpdates>& surfaceUpdates,
    std::set<SurfaceId>& asyncFlushSurfaces) {
  for (auto& mutation : mutations.batch) {
    auto& updates = surfaceUpdates[mutation.family->getSurfaceId()];
    const auto tag = mutation.tag;
    if (auto it = updates.find(tag); it != updates.end()) {
      mergeMutation(it->second, std::move(mutation));
    } else {
      updates.emplace(tag, std::move(mutation));
    }
  }

  asyncFlushSurfaces.merge(mutations.asyncFlushSurfaces);
}

void AnimationBackend::applySurfaceUpdates(
    std::unordered_map<SurfaceId, SurfaceUpdates>& surfaceUpdates,
    const std::set<SurfaceId>& asyncFlushSurfaces) {
  for (auto& [surfaceId, updates] : surfaceUpdates) {
    SurfaceUpdates layoutUpdates;
    std::unordered_map<Tag, AnimatedProps> directProps;
    for (auto& [tag, mutation] : updates) {
      if (mutation.hasLayoutUpdates || mutation.props.text) {
        layoutUpdates.emplace(tag, std::move(mutation));
      } else {
        directProps.emplace(tag, std::move(mutation.props));
      }
    }
    if (!layoutUpdates.empty()) {
      // A platform may re-apply a view's earlier direct writes when mounting
      // it, so committed views are written directly too. A mutation that only
      // carries text has nothing to write directly.
      if (auto uiManager = uiManager_.lock()) {
        for (const auto& [tag, mutation] : layoutUpdates) {
          auto props = animationbackend::packAnimatedProps(mutation.props);
          if (!props.empty()) {
            uiManager->synchronouslyUpdateViewOnUIThread(tag, props);
          }
        }
      }
      commitUpdates(surfaceId, layoutUpdates);
    }
    if (!directProps.empty()) {
      synchronouslyUpdateProps(directProps);
    }
  }

  requestAsyncFlushForSurfaces(asyncFlushSurfaces);
}

void AnimationBackend::applyMutations(std::vector<AnimationMutations> batches) {
  animatedPropsRegistry_->update(batches);
  std::unordered_map<SurfaceId, SurfaceUpdates> surfaceUpdates;
  std::set<SurfaceId> asyncFlushSurfaces;
  for (auto& mutations : batches) {
    unpackMutations(mutations, surfaceUpdates, asyncFlushSurfaces);
  }
  applySurfaceUpdates(surfaceUpdates, asyncFlushSurfaces);
}

void AnimationBackend::onAnimationFrame(AnimationTimestamp timestamp) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    std::vector<CallbackWithId> callbacksCopy;
    {
      std::lock_guard lock(mutex_);
      callbacksCopy = callbacks;
    }
    {
      AnimationFrame nested;
      auto& frame = [&]() -> AnimationFrame& {
        std::lock_guard lock(mutex_);
        return frameDepth_++ == 0 ? frame_ : nested;
      }();
      auto restore = folly::makeGuard([&] {
        bool finished;
        {
          std::lock_guard lock(mutex_);
          finished = --frameDepth_ == 0;
        }
        if (finished)
          finishFrame();
      });
      frame.reset();
      for (const auto& entry : callbacksCopy) {
        if (auto callback = std::get_if<FrameCallback>(&entry.callback))
          (*callback)(timestamp, frame);
        else
          frame.add(std::get<Callback>(entry.callback)(timestamp));
      }
      frame.records.finishFrame();
      applyFrame(frame);
    }

    return;
  }
#endif

  std::vector<CallbackWithId> callbacksCopy;

  {
    std::lock_guard lock(mutex_);
    callbacksCopy = callbacks;
  }

  // Sized up front rather than grown: MSVC's std::set move isn't noexcept, so
  // growing a vector of AnimationMutations would try to copy move-only props.
  std::vector<AnimationMutations> batches(callbacksCopy.size());
  std::transform(
      callbacksCopy.begin(),
      callbacksCopy.end(),
      batches.begin(),
      [timestamp](const CallbackWithId& callbackWithId) {
#ifdef RN_SERIALIZABLE_STATE
        if (auto callback = std::get_if<Callback>(&callbackWithId.callback))
          return (*callback)(timestamp);
        AnimationFrame frame;
        std::get<FrameCallback>(callbackWithId.callback)(timestamp, frame);
        return frame.takeMutations();
#else
        return callbackWithId.callback(timestamp);
#endif
      });
  applyMutations(std::move(batches));
}

CallbackId AnimationBackend::start(const Callback& callback) {
  std::lock_guard lock(mutex_);

  auto callbackId = nextCallbackId_++;
  callbacks.push_back({.callbackId = callbackId, .callback = callback});
  if (!isRenderCallbackStarted_) {
    animationChoreographer_->resume();
    isRenderCallbackStarted_ = true;
  }

  return callbackId;
}

void AnimationBackend::stop(CallbackId callbackId) {
  std::unique_lock lock(mutex_);

  auto it = std::find_if(callbacks.begin(), callbacks.end(), [&](auto& c) {
    return c.callbackId == callbackId;
  });
  if (it == callbacks.end()) {
    return;
  }

  callbacks.erase(it);
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps() && callbacks.empty()) {
    lock.unlock();
    finishFrame();
    return;
  }
#endif
  if (isRenderCallbackStarted_ && callbacks.empty()) {
    animationChoreographer_->pause();
    isRenderCallbackStarted_ = false;
  }
}

void AnimationBackend::trigger() {
  onAnimationFrame(std::chrono::steady_clock::now().time_since_epoch());
}

void AnimationBackend::pushAnimationMutations(const Callback& callback) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    pushAnimationFrame(
        [&](AnimationTimestamp timestamp, AnimationFrame& frame) {
          frame.add(callback(timestamp));
        });
    return;
  }
#endif
  auto timestamp = animationChoreographer_->now();
  std::vector<AnimationMutations> batches(1);
  batches[0] = callback(timestamp);
  applyMutations(std::move(batches));
}

#ifdef RN_SERIALIZABLE_STATE
CallbackId AnimationBackend::startAnimationFrame(
    const FrameCallback& callback) {
  std::lock_guard lock(mutex_);
  auto callbackId = nextCallbackId_++;
  callbacks.push_back({.callbackId = callbackId, .callback = callback});
  if (!isRenderCallbackStarted_) {
    animationChoreographer_->resume();
    isRenderCallbackStarted_ = true;
  }
  return callbackId;
}
void AnimationBackend::pushAnimationFrame(const FrameCallback& callback) {
  AnimationFrame nested;
  auto& frame = [&]() -> AnimationFrame& {
    std::lock_guard lock(mutex_);
    return frameDepth_++ == 0 ? frame_ : nested;
  }();
  auto restore = folly::makeGuard([&] {
    bool finished;
    {
      std::lock_guard lock(mutex_);
      finished = --frameDepth_ == 0;
    }
    if (finished)
      finishFrame();
  });
  frame.reset();
  callback(animationChoreographer_->now(), frame);
  frame.records.finishFrame();
  applyFrame(frame);
}
void AnimationBackend::applyFrame(AnimationFrame& frame) {
  TraceSection trace("AnimationBackend::applyMutations");
  size_t largest = 0;
  for (const auto& slot : frame.records.slots)
    largest = std::max(largest, size_t(slot.size));
  if (frame.scratch.capacity() > largest) {
    std::vector<int32_t> scratch;
    scratch.reserve(largest);
    frame.scratch.swap(scratch);
  }
  animatedPropsRegistry_->update(frame);
  if (auto uiManager = uiManager_.lock())
    uiManager->synchronouslyUpdateAnimatedRecords(frame);
  std::unordered_map<SurfaceId, SurfaceUpdates> updates;
  for (auto& [tag, mutation] : frame.cold) {
    if (mutation.hasLayoutUpdates || mutation.props.text)
      updates[mutation.family->getSurfaceId()].emplace(
          tag, std::move(mutation));
  }
  for (const auto& slot : frame.records.slots) {
    if (!slot.size)
      continue;
    auto it = updates.find(slot.family->getSurfaceId());
    if (!slot.hasLayoutUpdates &&
        (it == updates.end() || !it->second.contains(slot.tag)))
      continue;
    auto& mutation = updates[slot.family->getSurfaceId()][slot.tag];
    mutation.tag = slot.tag;
    mutation.family = slot.family;
    mutation.hasLayoutUpdates = true;
  }
  for (auto& [surfaceId, surfaceUpdates] : updates)
    commitUpdates(surfaceId, surfaceUpdates, &frame.records);
  requestAsyncFlushForSurfaces(frame.asyncFlushSurfaces);
}
void AnimationBackend::finishFrame() {
  animatedPropsRegistry_->advanceFrame();
  {
    std::lock_guard lock(mutex_);
    if ((!callbacks.empty() && !releaseBuffersAfterFrame_) || frameDepth_ != 0)
      return;
    releaseBuffersAfterFrame_ = false;
    frame_.release();
    if (callbacks.empty() && isRenderCallbackStarted_) {
      animationChoreographer_->pause();
      isRenderCallbackStarted_ = false;
    }
  }
  animatedPropsRegistry_->animationsStopped();
  if (auto uiManager = uiManager_.lock())
    uiManager->releaseAnimatedRecords();
}
void AnimationBackend::onAnimationPause() {
  if (!useBinaryAnimatedProps())
    return;
  {
    std::lock_guard lock(mutex_);
    releaseBuffersAfterFrame_ = true;
    if (frameDepth_ != 0)
      return;
    releaseBuffersAfterFrame_ = false;
    frame_.release();
  }
  animatedPropsRegistry_->animationsStopped();
  if (auto uiManager = uiManager_.lock())
    uiManager->releaseAnimatedRecords();
}
#endif

void AnimationBackend::commitUpdates(
    SurfaceId surfaceId,
    SurfaceUpdates& surfaceUpdates
#ifdef RN_SERIALIZABLE_STATE
    ,
    const AnimatedRecordStore* records
#endif
) {
  auto uiManager = uiManager_.lock();
  if (!uiManager) {
    return;
  }

  std::unordered_set<std::shared_ptr<const ShadowNodeFamily>> surfaceFamilies;
  for (const auto& [tag, mutation] : surfaceUpdates) {
    surfaceFamilies.insert(mutation.family);
  }

  uiManager->getShadowTreeRegistry().visit(
      surfaceId, [&](const ShadowTree& shadowTree) {
        shadowTree.commit(
            [&](const RootShadowNode& oldRootShadowNode) {
              return std::static_pointer_cast<RootShadowNode>(
                  oldRootShadowNode.cloneMultiple(
                      surfaceFamilies,
                      [&](const ShadowNode& shadowNode,
                          const ShadowNodeFragment& fragment) {
                        auto newProps = ShadowNodeFragment::propsPlaceholder();
                        auto children = fragment.children;
                        if (surfaceFamilies.contains(
                                shadowNode.getFamilyShared())) {
                          auto& animatedProps =
                              surfaceUpdates.at(shadowNode.getTag()).props;
#ifdef RN_SERIALIZABLE_STATE
                          newProps = cloneProps(
                              animatedProps,
                              viewRecords(records, shadowNode.getTag()),
                              shadowNode);
#else
                          newProps = cloneProps(animatedProps, shadowNode);
#endif
                          if (animatedProps.text) {
                            children = childrenWithText(
                                shadowNode, fragment, *animatedProps.text);
                          }
                        }
                        return shadowNode.clone(
                            {.props = newProps,
                             .children = children,
                             .state = shadowNode.getState()});
                      }));
            },
            {.mountSynchronously = true});
      });
}

void AnimationBackend::synchronouslyUpdateProps(
    const std::unordered_map<Tag, AnimatedProps>& updates) {
  if (
#ifdef RN_SERIALIZABLE_STATE
      useBinaryAnimatedProps() ||
#endif
      ReactNativeFeatureFlags::optimizedAnimatedPropUpdates()) {
    if (auto uiManager = uiManager_.lock()) {
      uiManager->synchronouslyUpdateAnimatedProps(updates);
    }
    return;
  }
  for (auto& [tag, animatedProps] : updates) {
    // TODO: We shouldn't repack it into dynamic, but for that a rewrite
    // of synchronouslyUpdateViewOnUIThread is needed
    auto dyn = animationbackend::packAnimatedProps(animatedProps);
    if (auto uiManager = uiManager_.lock()) {
      uiManager->synchronouslyUpdateViewOnUIThread(tag, dyn);
    }
  }
}

void AnimationBackend::requestAsyncFlushForSurfaces(
    const std::set<SurfaceId>& surfaces) {
  react_native_assert(
      jsInvoker_ != nullptr ||
      surfaces.empty() && "jsInvoker_ was not provided");
  std::weak_ptr<AnimatedPropsRegistry> weakAnimatedPropsRegistry =
      animatedPropsRegistry_;
  for (const auto& surfaceId : surfaces) {
    // perform an empty commit on the js thread, to force the commit hook to
    // push updated shadow nodes to react through RSNRU
    jsInvoker_->invokeAsync(
        [weakUIManager = uiManager_, surfaceId, weakAnimatedPropsRegistry]() {
          auto uiManager = weakUIManager.lock();
          if (!uiManager) {
            return;
          }
          uiManager->getShadowTreeRegistry().visit(
              surfaceId,
              [weakAnimatedPropsRegistry](const ShadowTree& shadowTree) {
                auto result = shadowTree.commit(
                    [weakAnimatedPropsRegistry](
                        const RootShadowNode& oldRootShadowNode) {
                      return std::static_pointer_cast<RootShadowNode>(
                          oldRootShadowNode.ShadowNode::clone({}));
                    },
                    {.source = ShadowTreeCommitSource::AnimationEndSync});
                // To clear the registry, the updates neeed to be propagated to
                // React with RSNRU. Without
                // updateRuntimeShadowNodeReferencesOnCommitThread this won't
                // happen if we do any commits on the main thread, since the
                // runtimeShadowNodeReference_ is not propagated to nodes cloned
                // outside of the JS thread. So when the flag is disabled we
                // keep the updates in the registry and we will reapply them in
                // a commit hook triggered by a rerender.
                if (result == ShadowTree::CommitStatus::Succeeded &&
                    ReactNativeFeatureFlags::
                        updateRuntimeShadowNodeReferencesOnCommitThread()) {
                  if (auto animatedPropsRegistry =
                          weakAnimatedPropsRegistry.lock()) {
                    animatedPropsRegistry->clear(shadowTree.getSurfaceId());
                  }
                }
              });
        });
  }
}

void AnimationBackend::clearRegistry(SurfaceId surfaceId) {
  animatedPropsRegistry_->clear(surfaceId);
}

void AnimationBackend::clearRegistryOnSurfaceStop(SurfaceId surfaceId) {
  animatedPropsRegistry_->clearOnSurfaceStop(surfaceId);
}

void AnimationBackend::registerJSInvoker(
    std::shared_ptr<CallInvoker> jsInvoker) {
  if (!jsInvoker_) {
    jsInvoker_ = jsInvoker;
  }
}

} // namespace facebook::react
