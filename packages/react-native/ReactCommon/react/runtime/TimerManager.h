/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/RuntimeExecutor.h>
#include <optional>
#include <unordered_map>
#include <vector>

#include "PlatformTimerRegistry.h"
#include "TimerScheduler.h"

namespace facebook::react {

using TimerHandle = int;

enum class TimerSource { Unknown, SetTimeout, SetInterval, RequestAnimationFrame };

/*
 * Wraps a jsi::Function to make it copyable so we can pass it into a lambda.
 */
struct TimerCallback {
  TimerCallback(
      jsi::Function callback,
      std::vector<jsi::Value> args,
      bool repeat,
      TimerSource source = TimerSource::Unknown)
      : callback_(std::move(callback)), args_(std::move(args)), repeat(repeat), source(source)
  {
  }

  void invoke(jsi::Runtime &runtime)
  {
    callback_.call(runtime, args_.data(), args_.size());
  }

  jsi::Function callback_;
  const std::vector<jsi::Value> args_;
  bool repeat;
  TimerSource source;
};

class TimerManager {
 public:
  explicit TimerManager(std::unique_ptr<PlatformTimerRegistry> platformTimerRegistry) noexcept;
  TimerManager(const TimerManager &) = delete;
  TimerManager(TimerManager &&) = delete;
  TimerManager &operator=(const TimerManager &) = delete;
  TimerManager &operator=(TimerManager &&) = delete;
  ~TimerManager() noexcept;

  void setRuntimeExecutor(RuntimeExecutor runtimeExecutor) noexcept;

  void callTimer(TimerHandle handle);

  /**
   * With scheduleTimersInTimerManager and a registry that supports timer
   * scheduling: the platform's wake-up (scheduleTimerWakeUp) and animation
   * frame (requestAnimationFrame). Any thread.
   */
  void onTimerWakeUp();
  void onAnimationFrame();

  void attachGlobals(jsi::Runtime &runtime);

  void quit();

 private:
  TimerHandle createTimer(
      jsi::Function &&callback,
      std::vector<jsi::Value> &&args,
      double delay,
      TimerSource source = TimerSource::Unknown);

  void deleteTimer(jsi::Runtime &runtime, TimerHandle handle);

  TimerHandle createRecurringTimer(
      jsi::Function &&callback,
      std::vector<jsi::Value> &&args,
      double delay,
      TimerSource source = TimerSource::Unknown);

  void deleteRecurringTimer(jsi::Runtime &runtime, TimerHandle handle);

  // Whether this TimerManager owns the timer queue (scheduleTimersInTimerManager
  // and a registry that supports it). Decided on first use. JS thread.
  bool usesScheduler();
  // Posts the call of one timer, run at [nestingLevel].
  void callTimer(TimerHandle handle, int nestingLevel);
  // Aims the platform wake-up at the earliest timer, and requests a frame
  // while animation frames are pending. JS thread.
  void updatePlatformScheduling();
  static double nowMs();

  RuntimeExecutor runtimeExecutor_;
  std::unique_ptr<PlatformTimerRegistry> platformTimerRegistry_;

  // A map (id => callback func) of the currently active JS timers
  std::unordered_map<TimerHandle, TimerCallback> timers_;

  // Each timeout that is registered on this queue gets a sequential id.  This
  // is the global count from which those are assigned.
  // As per WHATWG HTML 8.6.1 (Timers) ids must be greater than zero, i.e. start
  // at 1
  TimerHandle timerIndex_{1};

  // With usesScheduler(); all JS thread only.
  std::optional<bool> usesScheduler_;
  TimerScheduler scheduler_;
  // The due time the platform wake-up is aimed at, if one is pending.
  std::optional<double> platformWakeUp_;
  bool animationFrameRequested_{false};
  // The nesting level of the timer callback running, or 0.
  int runningNestingLevel_{0};
};

} // namespace facebook::react
