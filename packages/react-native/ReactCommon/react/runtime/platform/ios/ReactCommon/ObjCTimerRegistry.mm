/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "ObjCTimerRegistry.h"

// CADisplayLink retains its target; this breaks the cycle.
@interface RCTTimerSchedulingProxy : NSObject
+ (instancetype)proxyWithTarget:(RCTTimerScheduling *)target;
@end

@interface RCTTimerScheduling ()
- (void)displayLinkDidFire;
@end

@implementation RCTTimerSchedulingProxy {
  __weak RCTTimerScheduling *_target;
}

+ (instancetype)proxyWithTarget:(RCTTimerScheduling *)target
{
  RCTTimerSchedulingProxy *proxy = [self new];
  proxy->_target = target;
  return proxy;
}

- (void)displayLinkDidFire
{
  [_target displayLinkDidFire];
}

@end

@implementation RCTJSTimerExecutor {
  std::weak_ptr<facebook::react::TimerManager> _timerManager;
}

- (void)setTimerManager:(std::weak_ptr<facebook::react::TimerManager>)timerManager
{
  _timerManager = timerManager;
}

- (void)callTimers:(NSArray<NSNumber *> *)timers
{
  if (auto timerManager = _timerManager.lock()) {
    for (NSNumber *timer in timers) {
      timerManager->callTimer([timer unsignedIntValue]);
    }
  }
}

- (void)immediatelyCallTimer:(nonnull NSNumber *)callbackID
{
  if (auto timerManager = _timerManager.lock()) {
    timerManager->callTimer([callbackID unsignedIntValue]);
  }
}

- (void)callIdleCallbacks:(nonnull NSNumber *)absoluteFrameStartMS
{
  // TODO(T53992765)(petetheheat) - Implement this
}

@end

@implementation RCTTimerScheduling {
  std::weak_ptr<facebook::react::TimerManager> _timerManager;
  dispatch_queue_t _queue;
  dispatch_source_t _wakeUp;
  CADisplayLink *_displayLink;
}

- (instancetype)init
{
  if (self = [super init]) {
    _queue = dispatch_queue_create("com.facebook.react.TimerWakeUp", DISPATCH_QUEUE_SERIAL);
  }
  return self;
}

- (void)setTimerManager:(std::weak_ptr<facebook::react::TimerManager>)timerManager
{
  _timerManager = timerManager;
}

// Called on the JS thread; the wake-up is owned by _queue.
- (void)scheduleWakeUp:(double)delayMS
{
  dispatch_async(_queue, ^{
    [self cancelWakeUpOnQueue];
    self->_wakeUp = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, self->_queue);
    dispatch_source_set_timer(
        self->_wakeUp,
        dispatch_time(DISPATCH_TIME_NOW, (int64_t)(MAX(delayMS, 0) * NSEC_PER_MSEC)),
        DISPATCH_TIME_FOREVER,
        0);
    __weak RCTTimerScheduling *weakSelf = self;
    dispatch_source_set_event_handler(self->_wakeUp, ^{
      RCTTimerScheduling *strongSelf = weakSelf;
      if (strongSelf == nil) {
        return;
      }
      [strongSelf cancelWakeUpOnQueue];
      if (auto timerManager = strongSelf->_timerManager.lock()) {
        timerManager->onTimerWakeUp();
      }
    });
    dispatch_resume(self->_wakeUp);
  });
}

- (void)cancelWakeUp
{
  dispatch_async(_queue, ^{
    [self cancelWakeUpOnQueue];
  });
}

- (void)cancelWakeUpOnQueue
{
  if (_wakeUp != nil) {
    dispatch_source_cancel(_wakeUp);
    _wakeUp = nil;
  }
}

- (void)requestAnimationFrame
{
  dispatch_async(dispatch_get_main_queue(), ^{
    if (self->_displayLink == nil) {
      self->_displayLink = [CADisplayLink displayLinkWithTarget:[RCTTimerSchedulingProxy proxyWithTarget:self]
                                                       selector:@selector(displayLinkDidFire)];
      [self->_displayLink addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
    }
    self->_displayLink.paused = NO;
  });
}

// Main thread: one frame per request.
- (void)displayLinkDidFire
{
  _displayLink.paused = YES;
  if (auto timerManager = _timerManager.lock()) {
    timerManager->onAnimationFrame();
  }
}

- (void)invalidate
{
  [self cancelWakeUp];
  dispatch_async(dispatch_get_main_queue(), ^{
    [self->_displayLink invalidate];
    self->_displayLink = nil;
  });
}

@end

ObjCTimerRegistry::ObjCTimerRegistry()
{
  jsTimerExecutor_ = [RCTJSTimerExecutor new];
  timing = [[RCTTiming alloc] initWithDelegate:jsTimerExecutor_];
  timerScheduling_ = [RCTTimerScheduling new];
}

bool ObjCTimerRegistry::supportsTimerScheduling() const
{
  return true;
}

void ObjCTimerRegistry::scheduleTimerWakeUp(double delayMS)
{
  [timerScheduling_ scheduleWakeUp:delayMS];
}

void ObjCTimerRegistry::cancelTimerWakeUp()
{
  [timerScheduling_ cancelWakeUp];
}

void ObjCTimerRegistry::requestAnimationFrame()
{
  [timerScheduling_ requestAnimationFrame];
}

void ObjCTimerRegistry::quit()
{
  [timerScheduling_ invalidate];
}

void ObjCTimerRegistry::createTimer(uint32_t timerID, double delayMS)
{
  [timing createTimerForNextFrame:@(timerID) duration:toSeconds(delayMS) jsSchedulingTime:nil repeats:NO];
}

void ObjCTimerRegistry::deleteTimer(uint32_t timerID)
{
  [timing deleteTimer:(double)timerID];
}

void ObjCTimerRegistry::createRecurringTimer(uint32_t timerID, double delayMS)
{
  [timing createTimerForNextFrame:@(timerID) duration:toSeconds(delayMS) jsSchedulingTime:nil repeats:YES];
}

void ObjCTimerRegistry::setTimerManager(std::weak_ptr<facebook::react::TimerManager> timerManager)
{
  [jsTimerExecutor_ setTimerManager:timerManager];
  [timerScheduling_ setTimerManager:timerManager];
}

// ObjC timing native module expects a NSTimeInterval which is always specified in seconds. JS expresses timer delay
// in ms. Perform a simple conversion here.
double ObjCTimerRegistry::toSeconds(double ms)
{
  return ms / 1000.0;
}
