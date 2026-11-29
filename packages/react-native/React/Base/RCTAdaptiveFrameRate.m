/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTAdaptiveFrameRate.h"

#if !TARGET_OS_OSX
#import <UIKit/UIKit.h>

#import "RCTAssert.h"
#endif

#define RCTFrameWorkSampleCount 4

@implementation RCTAdaptiveFrameRate {
  NSInteger _maximumFramesPerSecond;
  NSTimeInterval _samples[RCTFrameWorkSampleCount];
  NSUInteger _recordedSampleCount;
}

+ (nullable instancetype)adaptiveFrameRateForMaximumFramesPerSecond:(NSInteger)maximumFramesPerSecond
{
  return maximumFramesPerSecond > 60 ? [[self alloc] initWithMaximumFramesPerSecond:maximumFramesPerSecond] : nil;
}

+ (nullable instancetype)adaptiveFrameRateForMainScreen
{
#if TARGET_OS_OSX
  return nil;
#else
  RCTAssertMainQueue();
  return [self adaptiveFrameRateForMaximumFramesPerSecond:UIScreen.mainScreen.maximumFramesPerSecond];
#endif
}

- (instancetype)initWithMaximumFramesPerSecond:(NSInteger)maximumFramesPerSecond
{
  if ((self = [super init])) {
    _maximumFramesPerSecond = MAX(maximumFramesPerSecond, 60);
    _currentRange = [self rangeForFrameWorkDuration:0];
  }
  return self;
}

- (BOOL)recordFrameWorkDuration:(NSTimeInterval)seconds
{
  _samples[_recordedSampleCount % RCTFrameWorkSampleCount] = seconds;
  _recordedSampleCount++;
  if (_recordedSampleCount < RCTFrameWorkSampleCount) {
    return NO;
  }

  NSTimeInterval total = 0;
  for (NSUInteger i = 0; i < RCTFrameWorkSampleCount; i++) {
    total += _samples[i];
  }
  CAFrameRateRange range = [self rangeForFrameWorkDuration:total / RCTFrameWorkSampleCount];
  if (CAFrameRateRangeIsEqualToRange(range, _currentRange)) {
    return NO;
  }
  _currentRange = range;
  return YES;
}

- (CAFrameRateRange)rangeForFrameWorkDuration:(NSTimeInterval)seconds
{
  if (seconds < 1.0 / _maximumFramesPerSecond) {
    return CAFrameRateRangeMake(60, _maximumFramesPerSecond, _maximumFramesPerSecond);
  }
  if (seconds < 1.0 / 60) {
    return CAFrameRateRangeMake(30, 60, 60);
  }
  if (seconds < 1.0 / 30) {
    return CAFrameRateRangeMake(24, 30, 30);
  }
  return CAFrameRateRangeMake(10, 24, 24);
}

#if !TARGET_OS_OSX
- (void)applyToDisplayLink:(CADisplayLink *)displayLink
{
  displayLink.preferredFrameRateRange = _currentRange;
}
#endif

@end

#if !TARGET_OS_OSX

// More than twice the 100 ms between frames at the slowest range's 10 fps
// minimum, so only a pause or a stalled main thread reaches it.
static const CFTimeInterval RCTFrameWorkPauseThreshold = 0.25;

@implementation RCTAdaptiveFrameRateController {
  RCTAdaptiveFrameRate *_Nullable (^_makeAdaptiveFrameRate)(void);
  RCTAdaptiveFrameRate *_Nullable _adaptiveFrameRate;
  __weak CADisplayLink *_displayLink;
  CFTimeInterval _lastFrameWorkEnd;
}

- (instancetype)init
{
  return [self initWithAdaptiveFrameRateFactory:^{
    return [RCTAdaptiveFrameRate adaptiveFrameRateForMainScreen];
  }];
}

- (instancetype)initWithMaximumFramesPerSecond:(NSInteger)maximumFramesPerSecond
{
  return [self initWithAdaptiveFrameRateFactory:^{
    return [RCTAdaptiveFrameRate adaptiveFrameRateForMaximumFramesPerSecond:maximumFramesPerSecond];
  }];
}

- (instancetype)initWithAdaptiveFrameRateFactory:(RCTAdaptiveFrameRate *_Nullable (^)(void))factory
{
  if ((self = [super init])) {
    _makeAdaptiveFrameRate = factory;
  }
  return self;
}

- (void)recordFrameWorkFrom:(CFTimeInterval)startTime
                         to:(CFTimeInterval)endTime
             forDisplayLink:(CADisplayLink *)displayLink
{
  if (displayLink != _displayLink || startTime - _lastFrameWorkEnd > RCTFrameWorkPauseThreshold) {
    _displayLink = displayLink;
    _adaptiveFrameRate = _makeAdaptiveFrameRate();
    [_adaptiveFrameRate applyToDisplayLink:displayLink];
  }
  _lastFrameWorkEnd = endTime;

  if ([_adaptiveFrameRate recordFrameWorkDuration:endTime - startTime]) {
    [_adaptiveFrameRate applyToDisplayLink:displayLink];
  }
}

@end

#endif
