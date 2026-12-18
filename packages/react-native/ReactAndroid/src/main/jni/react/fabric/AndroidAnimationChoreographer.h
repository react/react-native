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
  // `onResume` wakes the platform frame callback, which stops while paused.
  explicit AndroidAnimationChoreographer(std::function<void()> onResume) : onResume_(std::move(onResume)) {}

  void resume() override
  {
    active_.store(true);
    onResume_();
  }

  void pause() override
  {
    active_.store(false);
  }

  // Returns whether the backend still needs frames after this one.
  bool onAnimationFrameIfActive(AnimationTimestamp timestamp) const
  {
    if (active_.load()) {
      onAnimationFrame(timestamp);
    }
    return active_.load();
  }

 private:
  std::atomic_bool active_{false};
  std::function<void()> onResume_;
};

} // namespace facebook::react
