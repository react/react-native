/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <cstdint>
#include <memory>

namespace facebook::react {

class TimerManager;

/**
 * This interface is implemented by each platform.
 * Responsibility: Call into some platform API to register/schedule, or delete
 * registered/scheduled timers.
 */
class PlatformTimerRegistry {
 public:
  virtual void createTimer(uint32_t timerID, double delayMS) = 0;

  virtual void deleteTimer(uint32_t timerID) = 0;

  virtual void createRecurringTimer(uint32_t timerID, double delayMS) = 0;

  virtual ~PlatformTimerRegistry() noexcept = default;

  virtual void quit() {}

  /**
   * Provides the owning TimerManager so the registry can fire due timers via
   * TimerManager::callTimer. The default is a no-op for platforms that wire the
   * TimerManager through other means.
   */
  virtual void setTimerManager(std::weak_ptr<TimerManager> /*timerManager*/) {}

#pragma mark - Scheduling primitives

  /**
   * Whether this registry implements the primitives below. When it does and
   * the scheduleTimersInTimerManager feature flag is on, TimerManager keeps the
   * timer queue itself and only uses these primitives; createTimer,
   * createRecurringTimer and deleteTimer are then not called. Registries that
   * do not override this keep working as before.
   */
  virtual bool supportsTimerScheduling() const
  {
    return false;
  }

  /**
   * Calls TimerManager::onTimerWakeUp once, after [delayMS]. A new call
   * replaces the pending wake-up. Platforms may hold the wake-up while timers
   * must not run (e.g. while the host is paused on Android) and deliver it
   * when they may run again. Called on the JS thread.
   */
  virtual void scheduleTimerWakeUp(double /*delayMS*/) {}

  /** Cancels the pending wake-up, if any. Called on the JS thread. */
  virtual void cancelTimerWakeUp() {}

  /**
   * Calls TimerManager::onAnimationFrame once, on the next display frame.
   * Requests made before that frame are one request. Called on the JS thread.
   */
  virtual void requestAnimationFrame() {}
};

using TimerManagerDelegate = PlatformTimerRegistry;

} // namespace facebook::react
