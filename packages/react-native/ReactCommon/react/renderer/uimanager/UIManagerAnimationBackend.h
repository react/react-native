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

#include <folly/dynamic.h>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>

namespace facebook::react {

struct AnimationMutations;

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
  virtual void onAnimatedNodeDisconnected(const std::shared_ptr<const ShadowNodeFamily> & /*family*/) {}
  virtual void releaseAnimatedProps(
      const std::shared_ptr<const ShadowNodeFamily> & /*family*/,
      const folly::dynamic & /*props*/)
  {
  }
  virtual void trigger() = 0;
  virtual void pushAnimationMutations(const Callback &callback) = 0;
  virtual void registerJSInvoker(std::shared_ptr<CallInvoker> jsInvoker) = 0;

  /*
   * Supplies the animated `transform` values that the backend applied to the
   * mounted views without a commit, so that layout queries can take them into
   * account. `nullptr` when the backend does not provide them.
   */
  virtual const LayoutableShadowNode::TransformOverrideProvider *getTransformOverrideProvider() const
  {
    return nullptr;
  }
};

} // namespace facebook::react
