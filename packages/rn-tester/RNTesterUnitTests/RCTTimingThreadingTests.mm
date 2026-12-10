/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <React/RCTTiming.h>

#import <atomic>
#import <memory>
#import <mutex>
#import <set>

@interface RCTTiming (Testing)
- (void)appDidMoveToBackground;
- (void)appDidMoveToForeground;
@end

// Timers are created and deleted on the JS thread, while frames can arrive on
// another thread: app state changes deliver one on the main thread, and with
// `enableTimersOnMainThreadIOS` the display link does too.
@interface RCTTimingThreadingTests : XCTestCase <RCTTimingDelegate>
@end

@implementation RCTTimingThreadingTests {
  RCTTiming *_timing;
  std::mutex _callbacksMutex;
  std::multiset<int> _callbacks;
  std::atomic<int> _pauseCallbacks;
}

- (void)setUp
{
  [super setUp];
  _callbacks.clear();
  _pauseCallbacks = 0;
  _timing = [[RCTTiming alloc] initWithDelegate:self];
  __weak RCTTimingThreadingTests *weakSelf = self;
  _timing.pauseCallback = ^{
    RCTTimingThreadingTests *strongSelf = weakSelf;
    if (strongSelf != nil) {
      strongSelf->_pauseCallbacks++;
    }
  };
}

- (void)tearDown
{
  [_timing invalidate];
  _timing = nil;
  [super tearDown];
}

- (void)callTimers:(NSArray<NSNumber *> *)timers
{
  std::lock_guard<std::mutex> lock(_callbacksMutex);
  for (NSNumber *timer in timers) {
    _callbacks.insert(timer.intValue);
  }
}

- (void)immediatelyCallTimer:(NSNumber *)callbackID
{
  std::lock_guard<std::mutex> lock(_callbacksMutex);
  _callbacks.insert(callbackID.intValue);
}

- (void)callIdleCallbacks:(NSNumber *)absoluteFrameStartMS
{
}

- (size_t)callbackCountFor:(int)timerID
{
  std::lock_guard<std::mutex> lock(_callbacksMutex);
  return _callbacks.count(timerID);
}

- (void)testPausesAfterTheLastTimerFires
{
  [_timing createTimerForNextFrame:@1 duration:0 jsSchedulingTime:nil repeats:NO];
  XCTAssertFalse(_timing.paused);

  [_timing didUpdateFrame:nil];
  XCTAssertEqual([self callbackCountFor:1], 1u);
  // A frame that called a timer stays unpaused, in case the timer schedules another.
  XCTAssertFalse(_timing.paused);

  [_timing didUpdateFrame:nil];
  XCTAssertTrue(_timing.paused);
}

- (void)testTimerCreatedAfterPausingStartsTheTimersAgain
{
  [_timing createTimerForNextFrame:@1 duration:0 jsSchedulingTime:nil repeats:NO];
  [_timing didUpdateFrame:nil];
  [_timing didUpdateFrame:nil];
  XCTAssertTrue(_timing.paused);
  int pauseCallbacks = _pauseCallbacks.load();

  [_timing createTimerForNextFrame:@2 duration:0 jsSchedulingTime:nil repeats:NO];

  XCTAssertFalse(_timing.paused);
  XCTAssertEqual(_pauseCallbacks.load(), pauseCallbacks + 1);
  [_timing didUpdateFrame:nil];
  XCTAssertEqual([self callbackCountFor:2], 1u);
}

- (void)testTimerCreatedInTheBackgroundFiresWithoutTheDisplayLink
{
  [_timing createTimerForNextFrame:@1 duration:0 jsSchedulingTime:nil repeats:NO];
  XCTAssertFalse(_timing.paused);

  [_timing appDidMoveToBackground];
  XCTAssertTrue(_timing.paused);

  // The display link doesn't tick in the background: only the sleep timer,
  // on this thread's run loop, can fire the timers.
  [_timing createTimerForNextFrame:@2 duration:0 jsSchedulingTime:nil repeats:NO];
  NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:2];
  while ([self callbackCountFor:2] == 0 && [deadline timeIntervalSinceNow] > 0) {
    [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
  }

  XCTAssertEqual([self callbackCountFor:1], 1u);
  XCTAssertEqual([self callbackCountFor:2], 1u);
  [_timing appDidMoveToForeground];
}

- (void)testNoTimerIsLostWhenCreatedWhileFramesRunOnAnotherThread
{
  constexpr int kTimers = 2000;
  auto done = std::make_shared<std::atomic<bool>>(false);

  // Frames on this thread, the way the display link delivers them.
  NSThread *frames = [[NSThread alloc] initWithBlock:^{
    while (!done->load()) {
      [self->_timing didUpdateFrame:nil];
    }
  }];
  [frames start];

  // Timers created and deleted from another thread, the way JS does.
  dispatch_queue_t js = dispatch_queue_create("RCTTimingThreadingTests.js", DISPATCH_QUEUE_SERIAL);
  dispatch_sync(js, ^{
    for (int i = 0; i < kTimers; i++) {
      [self->_timing createTimerForNextFrame:@(i) duration:0 jsSchedulingTime:nil repeats:NO];
      if (i % 3 == 0) {
        [self->_timing deleteTimer:i];
      }
    }
  });

  // Every timer that wasn't deleted fires, so none was left behind while
  // the frames switched to paused.
  NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:5];
  BOOL allFired = NO;
  while (!allFired && [deadline timeIntervalSinceNow] > 0) {
    allFired = YES;
    // Timers 0, 3, 6, ... were deleted, possibly after they fired; check the others.
    for (int i = 0; i < kTimers && allFired; i++) {
      allFired = i % 3 == 0 || [self callbackCountFor:i] > 0;
    }
    if (!allFired) {
      [NSThread sleepForTimeInterval:0.01];
    }
  }
  done->store(true);
  while (frames.executing) {
    [NSThread sleepForTimeInterval:0.001];
  }

  for (int i = 0; i < kTimers; i++) {
    if (i % 3 != 0) {
      XCTAssertEqual([self callbackCountFor:i], 1u, @"timer %d", i);
    }
  }
  // With no timer left, the next frame pauses the timers.
  [_timing didUpdateFrame:nil];
  XCTAssertTrue(_timing.paused);
}

@end
