/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TimerScheduler.h"

#include <algorithm>
#include <cmath>

namespace facebook::react {

double TimerScheduler::clampedDelay(double delayMs, int parentNestingLevel) {
  double delay = std::isfinite(delayMs) ? std::max(delayMs, 0.0) : 0.0;
  if (parentNestingLevel > kMaxNestingLevelWithoutClamp &&
      delay < kMinNestedDelayMs) {
    delay = kMinNestedDelayMs;
  }
  return delay;
}

int TimerScheduler::nextNestingLevel(int nestingLevel) {
  // Only whether it is over kMaxNestingLevelWithoutClamp matters, so it
  // stops there instead of growing with every repeat of an interval.
  return std::min(nestingLevel + 1, kMaxNestingLevelWithoutClamp + 1);
}

void TimerScheduler::createTimer(
    TimerId id,
    double delayMs,
    bool repeat,
    double nowMs,
    int parentNestingLevel) {
  deleteTimer(id);
  insert(
      id,
      Timer{
          .dueTime = nowMs + clampedDelay(delayMs, parentNestingLevel),
          .interval = delayMs,
          .repeat = repeat,
          .nestingLevel = nextNestingLevel(parentNestingLevel),
          .sequence = nextSequence_++});
}

void TimerScheduler::createAnimationFrame(TimerId id) {
  deleteTimer(id);
  auto sequence = nextSequence_++;
  animationFrames_.emplace(sequence, id);
  animationFrameSequences_.emplace(id, sequence);
}

void TimerScheduler::deleteTimer(TimerId id) {
  if (auto it = timers_.find(id); it != timers_.end()) {
    queue_.erase(Key{it->second.dueTime, it->second.sequence});
    timers_.erase(it);
  }
  if (auto it = animationFrameSequences_.find(id);
      it != animationFrameSequences_.end()) {
    animationFrames_.erase(it->second);
    animationFrameSequences_.erase(it);
  }
}

void TimerScheduler::insert(TimerId id, Timer timer) {
  queue_.emplace(Key{timer.dueTime, timer.sequence}, id);
  timers_.emplace(id, timer);
}

std::vector<TimerScheduler::DueTimer> TimerScheduler::takeDueTimers(
    double nowMs) {
  std::vector<DueTimer> due;
  std::vector<std::pair<TimerId, Timer>> repeating;
  while (!queue_.empty() && std::get<0>(queue_.begin()->first) <= nowMs) {
    auto id = queue_.begin()->second;
    queue_.erase(queue_.begin());
    auto timer = timers_.at(id);
    timers_.erase(id);
    due.push_back(DueTimer{.id = id, .nestingLevel = timer.nestingLevel});
    if (timer.repeat) {
      repeating.emplace_back(id, timer);
    }
  }
  // Re-added after collecting, so each timer fires at most once per call.
  for (auto& [id, timer] : repeating) {
    // Each repeat runs the timer steps again from within the timer's own
    // callback, one nesting level deeper.
    double interval = clampedDelay(timer.interval, timer.nestingLevel);
    timer.nestingLevel = nextNestingLevel(timer.nestingLevel);
    if (interval <= 0) {
      timer.dueTime = nowMs;
    } else {
      double next = timer.dueTime + interval;
      if (next <= nowMs) {
        next += std::floor((nowMs - next) / interval + 1) * interval;
      }
      timer.dueTime = next;
    }
    insert(id, timer);
  }
  return due;
}

std::vector<TimerScheduler::TimerId> TimerScheduler::takeAnimationFrames() {
  std::vector<TimerId> ids;
  ids.reserve(animationFrames_.size());
  for (const auto& [sequence, id] : animationFrames_) {
    ids.push_back(id);
  }
  animationFrames_.clear();
  animationFrameSequences_.clear();
  return ids;
}

std::optional<double> TimerScheduler::nextDueTime() const {
  if (queue_.empty()) {
    return std::nullopt;
  }
  return std::get<0>(queue_.begin()->first);
}

bool TimerScheduler::hasAnimationFrames() const {
  return !animationFrames_.empty();
}

} // namespace facebook::react
