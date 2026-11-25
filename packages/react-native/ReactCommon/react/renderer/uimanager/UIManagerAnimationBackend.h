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

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>

namespace facebook::react {

struct AnimationMutations;
class RootShadowNode;

using AnimationTimestamp = std::chrono::duration<double, std::milli>;
using CallbackId = uint64_t;

class UIManagerAnimationBackend {
 public:
  using Callback = std::function<AnimationMutations(AnimationTimestamp)>;

  virtual ~UIManagerAnimationBackend() = default;

  virtual void onAnimationFrame(AnimationTimestamp timestamp) = 0;
  virtual CallbackId start(const Callback &callback) = 0;
  virtual void stop(CallbackId callbackId) = 0;
  virtual void clearRegistry(SurfaceId surfaceId) = 0;
  virtual void clearRegistryOnSurfaceStop(SurfaceId surfaceId) = 0;
  virtual void trigger() = 0;
  virtual void pushAnimationMutations(const Callback &callback) = 0;
  virtual void registerJSInvoker(std::shared_ptr<CallInvoker> jsInvoker) = 0;

  /*
   * Returns the tree that layout reads from JS should use: `rootShadowNode`
   * with the animated props that were applied to views but not committed yet.
   */
  virtual std::shared_ptr<const RootShadowNode> getRootShadowNodeWithAnimatedProps(
      const std::shared_ptr<const RootShadowNode> &rootShadowNode)
  {
    return rootShadowNode;
  }
};

} // namespace facebook::react
