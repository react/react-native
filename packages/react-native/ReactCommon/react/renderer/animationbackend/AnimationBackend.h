/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/CallInvoker.h>
#include <React/RendererCore.h>
#include <react/renderer/uimanager/UIManager.h>
#include <react/renderer/uimanager/UIManagerAnimationBackend.h>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <unordered_map>
#include <vector>
#include "AnimatedProps.h"
#include "AnimationChoreographer.h"
#include "AnimationMutation.h"
#ifdef RN_SERIALIZABLE_STATE
#include <variant>
#include "AnimationFrame.h"
#endif

namespace facebook::react {

class AnimationBackend;
class AnimationBackendCommitHook;
class AnimatedPropsRegistry;

using Callback = std::function<AnimationMutations(AnimationTimestamp)>;

struct CallbackWithId {
  CallbackId callbackId;
#ifdef RN_SERIALIZABLE_STATE
  std::variant<Callback, UIManagerAnimationBackend::FrameCallback> callback;
#else
  Callback callback;
#endif
};

class AnimationBackend : public UIManagerAnimationBackend {
 public:
  using ResumeCallback = std::function<void()>;
  using PauseCallback = std::function<void()>;

  AnimationBackend(
      std::shared_ptr<AnimationChoreographer> animationChoreographer,
      std::shared_ptr<UIManager> uiManager);
  ~AnimationBackend() override;
  void synchronouslyUpdateProps(const std::unordered_map<Tag, AnimatedProps> &updates);
  void requestAsyncFlushForSurfaces(const std::set<SurfaceId> &surfaces);
  void clearRegistry(SurfaceId surfaceId) override;
  void clearRegistryOnSurfaceStop(SurfaceId surfaceId) override;
  void registerJSInvoker(std::shared_ptr<CallInvoker> jsInvoker) override;

  void onAnimationFrame(AnimationTimestamp timestamp) override;
  void trigger() override;
  void pushAnimationMutations(const Callback &callback) override;
  CallbackId start(const Callback &callback) override;
  void stop(CallbackId callbackId) override;
#ifdef RN_SERIALIZABLE_STATE
  CallbackId startAnimationFrame(const FrameCallback &callback) override;
  void pushAnimationFrame(const FrameCallback &callback) override;
  void onAnimationPause() override;
#endif

 private:
  using SurfaceUpdates = std::unordered_map<Tag, AnimationMutation>;

  void commitUpdates(
      SurfaceId surfaceId,
      SurfaceUpdates &surfaceUpdates
#ifdef RN_SERIALIZABLE_STATE
      ,
      const AnimatedRecordStore *records = nullptr
#endif
  );
  void unpackMutations(
      AnimationMutations &mutations,
      std::unordered_map<SurfaceId, SurfaceUpdates> &surfaceUpdates,
      std::set<SurfaceId> &asyncFlushSurfaces);
  void applySurfaceUpdates(
      std::unordered_map<SurfaceId, SurfaceUpdates> &surfaceUpdates,
      const std::set<SurfaceId> &asyncFlushSurfaces);
#ifdef RN_SERIALIZABLE_STATE
  AnimationFrame frame_;
  uint32_t frameDepth_{0};
  bool releaseBuffersAfterFrame_{false};
  void applyFrame(AnimationFrame &frame);
  void finishFrame();

#endif
  void applyMutations(std::vector<AnimationMutations> batches);
  std::vector<CallbackWithId> callbacks;
  std::shared_ptr<AnimatedPropsRegistry> animatedPropsRegistry_;
  std::shared_ptr<AnimationChoreographer> animationChoreographer_;
  std::unique_ptr<AnimationBackendCommitHook> commitHook_;
  std::weak_ptr<UIManager> uiManager_;
  std::shared_ptr<CallInvoker> jsInvoker_;
  bool isRenderCallbackStarted_{false};
  CallbackId nextCallbackId_{0};
  std::mutex mutex_;
};
} // namespace facebook::react
