/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/cxxstableapi/FrameworksGuard.h>

#import <UIKit/UIKit.h>

#import <React/RCTTiming.h>
#import <react/runtime/PlatformTimerRegistry.h>
#import <react/runtime/TimerManager.h>

@interface RCTJSTimerExecutor : NSObject <RCTTimingDelegate>

- (void)setTimerManager:(std::weak_ptr<facebook::react::TimerManager>)timerManager;

@end

/**
 * With scheduleTimersInTimerManager: the wake-up and the animation frames TimerManager asks for.
 * The wake-up is a GCD timer, so like RCTTiming's sleep timer it also fires while the app runs in
 * the background. Animation frames come from a CADisplayLink that runs only while one is requested,
 * so, as in browsers, they wait while the app is in the background.
 */
@interface RCTTimerScheduling : NSObject

- (void)setTimerManager:(std::weak_ptr<facebook::react::TimerManager>)timerManager;
- (void)scheduleWakeUp:(double)delayMS;
- (void)cancelWakeUp;
- (void)requestAnimationFrame;
- (void)invalidate;

@end

class ObjCTimerRegistry : public facebook::react::PlatformTimerRegistry {
 public:
  ObjCTimerRegistry();
  void createTimer(uint32_t timerID, double delayMS) override;
  void deleteTimer(uint32_t timerID) override;
  void createRecurringTimer(uint32_t timerID, double delayMS) override;
  void setTimerManager(std::weak_ptr<facebook::react::TimerManager> timerManager) override;
  bool supportsTimerScheduling() const override;
  void scheduleTimerWakeUp(double delayMS) override;
  void cancelTimerWakeUp() override;
  void requestAnimationFrame() override;
  void quit() override;
  RCTTiming *_Null_unspecified timing;

 private:
  RCTJSTimerExecutor *_Null_unspecified jsTimerExecutor_;
  RCTTimerScheduling *_Null_unspecified timerScheduling_;
  double toSeconds(double ms);
};
