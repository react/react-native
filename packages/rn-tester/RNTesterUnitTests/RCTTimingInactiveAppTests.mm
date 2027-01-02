/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <UIKit/UIKit.h>
#import <XCTest/XCTest.h>

#import <React/RCTTiming.h>

static constexpr NSTimeInterval kTestDuration = 0.5;
// 0.5 s at 60 frames per second is 30 calls, plus some margin.
static constexpr NSUInteger kMaxCallCount = 40;

@interface RCTTimingInactiveAppTests : XCTestCase <RCTTimingDelegate>
@end

@implementation RCTTimingInactiveAppTests {
  RCTTiming *_timing;
  NSUInteger _callCount;
  BOOL _requestsNextFrame;
}

- (void)setUp
{
  [super setUp];
  _callCount = 0;
  _requestsNextFrame = NO;
  _timing = [[RCTTiming alloc] initWithDelegate:self];
}

- (void)tearDown
{
  _requestsNextFrame = NO;
  [_timing deleteTimer:1];
  [_timing deleteTimer:2];
  [_timing invalidate];
  _timing = nil;
  // Undo the notification that `runInactiveApp` posts, for other observers in this process.
  [[NSNotificationCenter defaultCenter] postNotificationName:UIApplicationDidBecomeActiveNotification object:nil];
  [super tearDown];
}

- (void)callTimers:(NSArray<NSNumber *> *)timers
{
  _callCount += timers.count;
  if (_requestsNextFrame) {
    __weak RCTTiming *weakTiming = _timing;
    // JS runs the callback in a later turn of the run loop.
    [[NSRunLoop currentRunLoop] performBlock:^{
      [weakTiming createTimerForNextFrame:@1 duration:0 jsSchedulingTime:nil repeats:NO];
    }];
  }
}

- (void)immediatelyCallTimer:(NSNumber *)callbackID
{
}

- (void)callIdleCallbacks:(NSNumber *)absoluteFrameStartMS
{
}

- (void)runInactiveApp
{
  [[NSNotificationCenter defaultCenter] postNotificationName:UIApplicationWillResignActiveNotification object:nil];
  NSDate *end = [NSDate dateWithTimeIntervalSinceNow:kTestDuration];
  while (end.timeIntervalSinceNow > 0) {
    [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:end];
  }
}

- (void)testAnimationFrameLoopRunsAtMostOncePerFrame
{
  _requestsNextFrame = YES;
  [_timing createTimerForNextFrame:@1 duration:0 jsSchedulingTime:nil repeats:NO];

  [self runInactiveApp];

  XCTAssertGreaterThan(_callCount, 1u);
  XCTAssertLessThanOrEqual(_callCount, kMaxCallCount);
}

- (void)testLaterTimerDoesNotDelayAnimationFrameLoop
{
  _requestsNextFrame = YES;
  // While this timer waits, each animation frame moves the sleep timer to an earlier time.
  [_timing createTimerForNextFrame:@2 duration:60 jsSchedulingTime:nil repeats:NO];
  [_timing createTimerForNextFrame:@1 duration:0 jsSchedulingTime:nil repeats:NO];

  [self runInactiveApp];

  XCTAssertGreaterThan(_callCount, 1u);
  XCTAssertLessThanOrEqual(_callCount, kMaxCallCount);
}

- (void)testShortIntervalRunsAtMostOncePerFrame
{
  [_timing createTimerForNextFrame:@1 duration:0.01 jsSchedulingTime:nil repeats:YES];

  [self runInactiveApp];

  XCTAssertGreaterThan(_callCount, 1u);
  XCTAssertLessThanOrEqual(_callCount, kMaxCallCount);
}

@end
