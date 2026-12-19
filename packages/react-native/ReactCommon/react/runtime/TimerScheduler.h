/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace facebook::react {

/**
 * The timer queue and its scheduling rules, independent of the platform and
 * of JS. Times are milliseconds on one monotonic clock, passed in by the
 * caller.
 *
 * - A timer fires at its due time: creation time plus its delay.
 * - A repeating timer keeps its period: its next due time is the previous one
 *   plus the interval. Periods missed (the JS thread was busy) are skipped,
 *   not fired as a burst.
 * - Timers due together are returned in due-time order, then creation order.
 * - Like browsers, once timers are nested more than 5 levels deep (a timer
 *   created by a timer callback, or a repeat of an interval), a delay under
 *   4 ms is raised to 4 ms, so a zero-delay loop cannot spin the JS thread.
 * - Animation frames are returned, in request order, on the next frame.
 *
 * Not thread-safe: TimerManager uses it on the JS thread only.
 */
class TimerScheduler {
 public:
  using TimerId = uint32_t;

  static constexpr int kMaxNestingLevelWithoutClamp = 5;
  static constexpr double kMinNestedDelayMs = 4;

  /**
   * Adds a timer. [parentNestingLevel] is the nesting level of the timer
   * callback that creates it, or 0 outside timer callbacks (HTML timer
   * initialization steps).
   */
  void createTimer(TimerId id, double delayMs, bool repeat, double nowMs, int parentNestingLevel = 0);

  void createAnimationFrame(TimerId id);

  /** Removes a timer or an animation frame; unknown ids are ignored. */
  void deleteTimer(TimerId id);

  struct DueTimer {
    TimerId id;
    // The nesting level its callback runs at.
    int nestingLevel;
  };

  /** Removes and returns the timers due at [nowMs], re-adding repeating ones. */
  std::vector<DueTimer> takeDueTimers(double nowMs);

  /** Removes and returns the pending animation frames. */
  std::vector<TimerId> takeAnimationFrames();

  /** The earliest due time, if any timer is queued. */
  std::optional<double> nextDueTime() const;

  bool hasAnimationFrames() const;

 private:
  struct Timer {
    double dueTime;
    double interval;
    bool repeat;
    int nestingLevel;
    uint64_t sequence;
  };

  using Key = std::tuple<double, uint64_t>;

  static double clampedDelay(double delayMs, int parentNestingLevel);
  static int nextNestingLevel(int nestingLevel);

  void insert(TimerId id, Timer timer);

  // (due time, creation sequence) -> id, so the earliest is first.
  std::map<Key, TimerId> queue_;
  std::unordered_map<TimerId, Timer> timers_;
  // Animation frames in request order.
  std::map<uint64_t, TimerId> animationFrames_;
  std::unordered_map<TimerId, uint64_t> animationFrameSequences_;
  uint64_t nextSequence_{0};
};

} // namespace facebook::react
