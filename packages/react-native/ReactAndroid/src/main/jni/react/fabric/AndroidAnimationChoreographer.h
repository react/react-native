/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/renderer/animationbackend/AnimationChoreographer.h>
#include <atomic>
#include <functional>

namespace facebook::react {

class AndroidAnimationChoreographer : public AnimationChoreographer {
 public:
  explicit AndroidAnimationChoreographer(std::function<void(bool)> onActiveChanged = nullptr)
      : onActiveChanged_(std::move(onActiveChanged))
  {
  }

  void resume() override
  {
    active_.store(true);
    if (onActiveChanged_) {
      onActiveChanged_(true);
    }
  }

  void pause() override
  {
    active_.store(false);
    if (onActiveChanged_) {
      onActiveChanged_(false);
    }
  }

  void onAnimationFrameIfActive(AnimationTimestamp timestamp) const
  {
    if (active_.load()) {
      onAnimationFrame(timestamp);
    }
  }

 private:
  std::atomic_bool active_{false};
  std::function<void(bool)> onActiveChanged_;
};

} // namespace facebook::react
