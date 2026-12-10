/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTTiming.h"

#include <math.h>
#include <chrono>
#include <mutex>

#import <React/RCTAssert.h>
#import <React/RCTConvert.h>
#import <React/RCTLog.h>
#import <React/RCTUtils.h>
#import <react/featureflags/ReactNativeFeatureFlags.h>

static const NSTimeInterval kMinimumSleepInterval = 1;
static const NSTimeInterval kNoTimerTarget = INFINITY;

// These timing contants should be kept in sync with the ones in `JSTimers.js`.
// The duration of a frame. This assumes that we want to run at 60 fps.
static const NSTimeInterval kFrameDuration = 1.0 / 60.0;
// The minimum time left in a frame to trigger the idle callback.
static const NSTimeInterval kIdleCallbackFrameDeadline = 0.001;

static NSTimeInterval RCTMonotonicTime()
{
  // Apple libc++ uses CLOCK_MONOTONIC_RAW, which includes time spent asleep.
  return std::chrono::duration<NSTimeInterval>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

@interface _RCTTimer : NSObject

@property (nonatomic, assign, readonly) NSTimeInterval target;
@property (nonatomic, assign, readonly) BOOL repeats;
@property (nonatomic, copy, readonly) NSNumber *callbackID;
@property (nonatomic, assign, readonly) NSTimeInterval interval;

@end

@implementation _RCTTimer

- (instancetype)initWithCallbackID:(NSNumber *)callbackID
                          interval:(NSTimeInterval)interval
                        targetTime:(NSTimeInterval)targetTime
                           repeats:(BOOL)repeats
{
  if ((self = [super init])) {
    _interval = interval;
    _repeats = repeats;
    _callbackID = callbackID;
    _target = RCTMonotonicTime() + targetTime;
  }
  return self;
}

/**
 * Returns `YES` if we should invoke the JS callback.
 */
- (BOOL)shouldFire:(NSTimeInterval)now
{
  return _target <= now;
}

- (void)reschedule
{
  // The JS Timers will do fine grained calculating of expired timeouts.
  _target = RCTMonotonicTime() + _interval;
}

@end

@interface _RCTTimingProxy : NSObject

@end

// NSTimer retains its target, insert this class to break potential retain cycles
@implementation _RCTTimingProxy {
  __weak id _target;
}

+ (instancetype)proxyWithTarget:(id)target
{
  _RCTTimingProxy *proxy = [self new];
  if (proxy != nil) {
    proxy->_target = target;
  }
  return proxy;
}

- (void)timerDidFire
{
  [_target timerDidFire];
}

@end

@implementation RCTTiming {
  // Guards the timers and every field below it. Timers are created and deleted
  // on the JS thread, while frames and app state changes arrive on the thread
  // of the display link's run loop and on the main thread.
  std::mutex _mutex;
  NSMutableDictionary<NSNumber *, _RCTTimer *> *_timers;
  BOOL _paused;
  NSTimer *_sleepTimer;
  NSTimeInterval _sleepTimerTarget;
  BOOL _sendIdleEvents;
  BOOL _inBackground;
  id<RCTTimingDelegate> _timingDelegate;
  dispatch_block_t _pauseCallback;
}

- (BOOL)isPaused
{
  std::lock_guard<std::mutex> lock(_mutex);
  return _paused;
}

- (dispatch_block_t)pauseCallback
{
  std::lock_guard<std::mutex> lock(_mutex);
  return _pauseCallback;
}

- (void)setPauseCallback:(dispatch_block_t)pauseCallback
{
  std::lock_guard<std::mutex> lock(_mutex);
  _pauseCallback = [pauseCallback copy];
}

- (instancetype)initWithDelegate:(id<RCTTimingDelegate>)delegate
{
  if (self = [super init]) {
    {
      std::lock_guard<std::mutex> lock(_mutex);
      _timingDelegate = delegate;
    }
    [self setup];
  }
  return self;
}

- (void)initialize
{
  [self setup];
}

- (void)setup
{
  {
    std::lock_guard<std::mutex> lock(_mutex);
    _paused = YES;
    _timers = [NSMutableDictionary new];
    _inBackground = NO;
  }
  RCTExecuteOnMainQueue(^{
    BOOL inBackground = NO;
    {
      std::lock_guard<std::mutex> lock(self->_mutex);
      inBackground = self->_inBackground;
    }
    if (!inBackground &&
        ([RCTSharedApplication() applicationState] == UIApplicationStateBackground ||
         [UIDevice currentDevice].proximityState)) {
      [self appDidMoveToBackground];
    }
  });

  for (NSString *name in @[
         UIApplicationWillResignActiveNotification,
         UIApplicationDidEnterBackgroundNotification,
         UIApplicationWillTerminateNotification
       ]) {
    [[NSNotificationCenter defaultCenter] addObserver:self
                                             selector:@selector(appDidMoveToBackground)
                                                 name:name
                                               object:nil];
  }

  for (NSString *name in @[ UIApplicationDidBecomeActiveNotification, UIApplicationWillEnterForegroundNotification ]) {
    [[NSNotificationCenter defaultCenter] addObserver:self
                                             selector:@selector(appDidMoveToForeground)
                                                 name:name
                                               object:nil];
  }

  [[NSNotificationCenter defaultCenter] addObserver:self
                                           selector:@selector(proximityChanged)
                                               name:UIDeviceProximityStateDidChangeNotification
                                             object:nil];
}

- (void)dealloc
{
  // The sleep timer can be on another thread's run loop; CF allows that.
  if (_sleepTimer != nil) {
    CFRunLoopTimerInvalidate((__bridge CFRunLoopTimerRef)_sleepTimer);
  }
}

- (void)invalidate
{
  [self stopTimers];
  std::lock_guard<std::mutex> lock(_mutex);
  _timingDelegate = nil;
}

- (void)appDidMoveToBackground
{
  // Deactivate the CADisplayLink while in the background. Pausing and entering
  // the background happen together, so that a timer created in between can't
  // restart the display link, which doesn't tick in the background.
  BOOL pausedChanged = NO;
  {
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_inBackground && !_paused) {
      _paused = YES;
      pausedChanged = YES;
    }
    _inBackground = YES;
  }
  if (pausedChanged) {
    [self _notifyPausedChanged];
  }

  // Issue one final timer callback, which will schedule a
  // background NSTimer, if needed.
  [self didUpdateFrame:nil];
}

- (void)appDidMoveToForeground
{
  {
    std::lock_guard<std::mutex> lock(_mutex);
    _inBackground = NO;
  }
  [self startTimers];
}

- (void)proximityChanged
{
  BOOL isClose = [UIDevice currentDevice].proximityState;
  if (isClose) {
    [self appDidMoveToBackground];
  } else {
    [self appDidMoveToForeground];
  }
}

- (void)stopTimers
{
  {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_inBackground || _paused) {
      return;
    }
    _paused = YES;
  }
  [self _notifyPausedChanged];
}

- (void)startTimers
{
  {
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_timingDelegate || _inBackground || !_paused || ![self _hasPendingTimersLocked]) {
      return;
    }
    _paused = NO;
  }
  [self _notifyPausedChanged];
}

- (void)_notifyPausedChanged
{
  dispatch_block_t pauseCallback = self.pauseCallback;
  if (pauseCallback) {
    pauseCallback();
  }
}

- (BOOL)_hasPendingTimersLocked
{
  return _sendIdleEvents || _timers.count > 0;
}

- (BOOL)hasPendingTimers
{
  std::lock_guard<std::mutex> lock(_mutex);
  return [self _hasPendingTimersLocked];
}

- (void)didUpdateFrame:(RCTFrameUpdate *)update
{
  NSTimeInterval nextScheduledTarget = kNoTimerTarget;
  NSMutableArray<_RCTTimer *> *timersToCall = [NSMutableArray new];
  BOOL sendIdleEvents = NO;
  id<RCTTimingDelegate> timingDelegate = nil;
  NSTimeInterval now = RCTMonotonicTime();
  {
    std::lock_guard<std::mutex> lock(_mutex);
    for (_RCTTimer *timer in _timers.allValues) {
      if ([timer shouldFire:now]) {
        [timersToCall addObject:timer];
      } else if (timer.target < nextScheduledTarget) {
        nextScheduledTarget = timer.target;
      }
    }

    for (_RCTTimer *timer in timersToCall) {
      if (timer.repeats) {
        [timer reschedule];
        if (timer.target < nextScheduledTarget) {
          nextScheduledTarget = timer.target;
        }
      } else {
        [_timers removeObjectForKey:timer.callbackID];
      }
    }

    // Deciding to pause happens under the same lock as creating a timer, so a
    // timer created on another thread either is seen here or sees `_paused`
    // and starts the timers again.
    if (_inBackground) {
      if (nextScheduledTarget != kNoTimerTarget) {
        [self _scheduleSleepTimerLocked:nextScheduledTarget];
      }
    } else if (!_sendIdleEvents && timersToCall.count == 0) {
      // Switch to a paused state only if we didn't call any timer this frame, so if
      // in response to this timer another timer is scheduled, we don't pause and unpause
      // the displaylink frivolously. No need to call the pauseCallback: when the display
      // link delivered this frame, it asks us about our paused status right after this
      // call, and otherwise its next frame does.
      if (_timers.count == 0) {
        _paused = YES;
      }
      // If the next timer is more than 1 second out, pause and schedule an NSTimer;
      else if (
          nextScheduledTarget != kNoTimerTarget && nextScheduledTarget - RCTMonotonicTime() > kMinimumSleepInterval) {
        [self _scheduleSleepTimerLocked:nextScheduledTarget];
        _paused = YES;
      }
    }
    sendIdleEvents = _sendIdleEvents;
    timingDelegate = _timingDelegate;
  }

  // Call timers that need to be called
  if (timersToCall.count > 0) {
    NSArray<NSNumber *> *sortedTimers = [[timersToCall sortedArrayUsingComparator:^(_RCTTimer *a, _RCTTimer *b) {
      if (a.target < b.target) {
        return NSOrderedAscending;
      }
      if (a.target > b.target) {
        return NSOrderedDescending;
      }
      return NSOrderedSame;
    }] valueForKey:@"callbackID"];
    [timingDelegate callTimers:sortedTimers];
  }

  if (sendIdleEvents) {
    NSTimeInterval frameElapsed = (CACurrentMediaTime() - update.timestamp);
    if (kFrameDuration - frameElapsed >= kIdleCallbackFrameDeadline) {
      NSTimeInterval currentTimestamp = [[NSDate date] timeIntervalSince1970];
      NSNumber *absoluteFrameStartMS = @((currentTimestamp - frameElapsed) * 1000);
      [timingDelegate callIdleCallbacks:absoluteFrameStartMS];
    }
  }
}

- (void)_scheduleSleepTimerLocked:(NSTimeInterval)sleepTarget
{
  NSTimeInterval delay = MAX(sleepTarget - RCTMonotonicTime(), 0);
  if ((_sleepTimer == nil) || !_sleepTimer.valid) {
    _sleepTimer = [NSTimer timerWithTimeInterval:delay
                                          target:[_RCTTimingProxy proxyWithTarget:self]
                                        selector:@selector(timerDidFire)
                                        userInfo:nil
                                         repeats:NO];
    _sleepTimerTarget = sleepTarget;
    // With `enableTimersOnMainThreadIOS`, the display link runs on the main run
    // loop and so does the sleep timer, whichever thread schedules it, in common
    // modes so that it also fires while a scroll view tracks a touch.
    // CFRunLoopAddTimer is safe to call from any thread.
    if (facebook::react::ReactNativeFeatureFlags::enableTimersOnMainThreadIOS()) {
      CFRunLoopAddTimer(CFRunLoopGetMain(), (__bridge CFRunLoopTimerRef)_sleepTimer, kCFRunLoopCommonModes);
    } else {
      CFRunLoopAddTimer(CFRunLoopGetCurrent(), (__bridge CFRunLoopTimerRef)_sleepTimer, kCFRunLoopDefaultMode);
    }
  } else if (sleepTarget <= _sleepTimerTarget) {
    // Convert to an absolute time only when setting the run loop's wakeup.
    CFRunLoopTimerSetNextFireDate((__bridge CFRunLoopTimerRef)_sleepTimer, CFAbsoluteTimeGetCurrent() + delay);
    _sleepTimerTarget = sleepTarget;
  }
}

- (void)timerDidFire
{
  BOOL shouldUpdate = NO;
  {
    std::lock_guard<std::mutex> lock(_mutex);
    _sleepTimer = nil;
    // In the background the display link doesn't tick, so the sleep timer
    // dispatches the frame whether or not the timers are paused.
    shouldUpdate = _paused || _inBackground;
  }
  if (shouldUpdate) {
    [self startTimers];

    // Immediately dispatch frame, so we don't have to wait on the displaylink.
    [self didUpdateFrame:nil];
  }
}

/**
 * A method used for synchronously creating a timer. The timer will not be invoked until the
 * next frame, regardless of whether it has already expired (i.e. jsSchedulingTime is 0).
 */
- (void)createTimerForNextFrame:(nonnull NSNumber *)callbackID
                       duration:(NSTimeInterval)jsDuration
               jsSchedulingTime:(NSDate *)jsSchedulingTime
                        repeats:(BOOL)repeats
{
  NSTimeInterval jsSchedulingOverhead = MAX(-jsSchedulingTime.timeIntervalSinceNow, 0);

  NSTimeInterval targetTime = jsDuration - jsSchedulingOverhead;
  if (jsDuration < 0.018) { // Make sure short intervals run each frame
    jsDuration = 0;
  }

  _RCTTimer *timer = [[_RCTTimer alloc] initWithCallbackID:callbackID
                                                  interval:jsDuration
                                                targetTime:targetTime
                                                   repeats:repeats];
  BOOL shouldStart = NO;
  {
    std::lock_guard<std::mutex> lock(_mutex);
    _timers[callbackID] = timer;

    if (_inBackground) {
      [self _scheduleSleepTimerLocked:timer.target];
    } else if (_paused) {
      if (timer.target - RCTMonotonicTime() > kMinimumSleepInterval) {
        [self _scheduleSleepTimerLocked:timer.target];
      } else {
        shouldStart = YES;
      }
    }
  }
  if (shouldStart) {
    [self startTimers];
  }
}

- (void)deleteTimer:(double)timerID
{
  {
    std::lock_guard<std::mutex> lock(_mutex);
    [_timers removeObjectForKey:@(timerID)];
    // Pausing under the same lock, so that a timer created meanwhile on
    // another thread is never left paused.
    if (_inBackground || _paused || [self _hasPendingTimersLocked]) {
      return;
    }
    _paused = YES;
  }
  [self _notifyPausedChanged];
}

@end
