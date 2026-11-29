/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <React/RCTAdaptiveFrameRate.h>

#define RCTAssertRange(actual, expectedMinimum, expectedMaximum, expectedPreferred) \
  do {                                                                              \
    CAFrameRateRange range = (actual);                                              \
    XCTAssertEqual(range.minimum, (expectedMinimum));                               \
    XCTAssertEqual(range.maximum, (expectedMaximum));                               \
    XCTAssertEqual(range.preferred, (expectedPreferred));                           \
  } while (0)

// Binary fractions, so that frame times add up exactly at the 250 ms pause boundary.
static const NSTimeInterval RCTFastFrameWork = 1.0 / 256;
static const NSTimeInterval RCTSlowFrameWork = 1.0 / 16;

@interface RCTSpyDisplayLink : CADisplayLink
@property (nonatomic, readonly) NSUInteger rangeWriteCount;
@end

@implementation RCTSpyDisplayLink {
  CAFrameRateRange _preferredFrameRateRange;
}

- (CAFrameRateRange)preferredFrameRateRange
{
  return _preferredFrameRateRange;
}

- (void)setPreferredFrameRateRange:(CAFrameRateRange)preferredFrameRateRange
{
  _preferredFrameRateRange = preferredFrameRateRange;
  _rangeWriteCount++;
}

@end

@interface RCTAdaptiveFrameRateTests : XCTestCase
@end

@implementation RCTAdaptiveFrameRateTests

static void RCTRecordSamples(RCTAdaptiveFrameRate *frameRate, NSTimeInterval seconds, NSUInteger count)
{
  for (NSUInteger i = 0; i < count; i++) {
    [frameRate recordFrameWorkDuration:seconds];
  }
}

static CAFrameRateRange RCTRangeAfterAveraging(NSTimeInterval seconds)
{
  RCTAdaptiveFrameRate *frameRate = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:120];
  RCTRecordSamples(frameRate, seconds, 4);
  return frameRate.currentRange;
}

// Each frame starts as the previous one ends. Returns when the last one ended.
static CFTimeInterval RCTRecordFrames(
    RCTAdaptiveFrameRateController *controller,
    CADisplayLink *displayLink,
    CFTimeInterval startTime,
    NSTimeInterval workDuration,
    NSUInteger count)
{
  CFTimeInterval time = startTime;
  for (NSUInteger i = 0; i < count; i++) {
    [controller recordFrameWorkFrom:time to:time + workDuration forDisplayLink:displayLink];
    time += workDuration;
  }
  return time;
}

- (void)testStartsAtScreenMaximum
{
  RCTAdaptiveFrameRate *frameRate = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:120];

  RCTAssertRange(frameRate.currentRange, 60, 120, 120);
}

- (void)testFastWorkStaysAtScreenMaximum
{
  RCTAdaptiveFrameRate *frameRate = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:120];

  RCTRecordSamples(frameRate, 0.004, 4);

  RCTAssertRange(frameRate.currentRange, 60, 120, 120);
}

- (void)testWorkOverScreenBudgetDropsTo60
{
  RCTAdaptiveFrameRate *frameRate = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:120];

  RCTRecordSamples(frameRate, 0.010, 4);

  RCTAssertRange(frameRate.currentRange, 30, 60, 60);
}

- (void)testWorkOver60BudgetDropsTo30
{
  RCTAdaptiveFrameRate *frameRate = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:120];

  RCTRecordSamples(frameRate, 0.020, 4);

  RCTAssertRange(frameRate.currentRange, 24, 30, 30);
}

- (void)testWorkOver30BudgetDropsTo24
{
  RCTAdaptiveFrameRate *frameRate = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:120];

  RCTRecordSamples(frameRate, 0.050, 4);

  RCTAssertRange(frameRate.currentRange, 10, 24, 24);
}

- (void)testWorkAtScreenBudgetDropsTo60
{
  RCTAssertRange(RCTRangeAfterAveraging(1.0 / 120 - 1e-6), 60, 120, 120);
  RCTAssertRange(RCTRangeAfterAveraging(1.0 / 120), 30, 60, 60);
  RCTAssertRange(RCTRangeAfterAveraging(1.0 / 120 + 1e-6), 30, 60, 60);
}

- (void)testWorkAt60BudgetDropsTo30
{
  RCTAssertRange(RCTRangeAfterAveraging(1.0 / 60 - 1e-6), 30, 60, 60);
  RCTAssertRange(RCTRangeAfterAveraging(1.0 / 60), 24, 30, 30);
  RCTAssertRange(RCTRangeAfterAveraging(1.0 / 60 + 1e-6), 24, 30, 30);
}

- (void)testWorkAt30BudgetDropsTo24
{
  RCTAssertRange(RCTRangeAfterAveraging(1.0 / 30 - 1e-6), 24, 30, 30);
  RCTAssertRange(RCTRangeAfterAveraging(1.0 / 30), 10, 24, 24);
  RCTAssertRange(RCTRangeAfterAveraging(1.0 / 30 + 1e-6), 10, 24, 24);
}

- (void)testFewerThanFourSamplesKeepRange
{
  RCTAdaptiveFrameRate *frameRate = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:120];

  for (NSUInteger i = 0; i < 3; i++) {
    XCTAssertFalse([frameRate recordFrameWorkDuration:0.050]);
  }

  RCTAssertRange(frameRate.currentRange, 60, 120, 120);
}

- (void)testAveragesTheLastFourSamples
{
  RCTAdaptiveFrameRate *frameRate = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:120];

  RCTRecordSamples(frameRate, 0.004, 3);
  [frameRate recordFrameWorkDuration:0.020];

  // (3 * 0.004 + 0.020) / 4 = 0.008, inside the 1/120 s budget.
  RCTAssertRange(frameRate.currentRange, 60, 120, 120);

  [frameRate recordFrameWorkDuration:0.020];

  // (2 * 0.004 + 2 * 0.020) / 4 = 0.012, over the 1/120 s budget.
  RCTAssertRange(frameRate.currentRange, 30, 60, 60);
}

- (void)testRecoversWhenWorkGetsFast
{
  RCTAdaptiveFrameRate *frameRate = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:120];
  RCTRecordSamples(frameRate, 0.050, 4);

  RCTRecordSamples(frameRate, 0.004, 4);

  RCTAssertRange(frameRate.currentRange, 60, 120, 120);
}

- (void)testReturnsYesOnlyWhenRangeChanges
{
  RCTAdaptiveFrameRate *frameRate = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:120];

  RCTRecordSamples(frameRate, 0.010, 3);
  XCTAssertTrue([frameRate recordFrameWorkDuration:0.010]);
  XCTAssertFalse([frameRate recordFrameWorkDuration:0.010]);

  // (3 * 0.010 + 0.001) / 4 = 0.00775, back inside the 1/120 s budget.
  XCTAssertTrue([frameRate recordFrameWorkDuration:0.001]);
  XCTAssertFalse([frameRate recordFrameWorkDuration:0.001]);
}

- (void)testTopTierFollowsScreenMaximum
{
  RCTAdaptiveFrameRate *frameRate = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:90];

  RCTAssertRange(frameRate.currentRange, 60, 90, 90);
}

- (void)testTopTierBudgetFollowsScreenMaximum
{
  RCTAdaptiveFrameRate *at90Hz = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:90];
  RCTAdaptiveFrameRate *at120Hz = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:120];

  RCTRecordSamples(at90Hz, 0.010, 4);
  RCTRecordSamples(at120Hz, 0.010, 4);

  RCTAssertRange(at90Hz.currentRange, 60, 90, 90);
  RCTAssertRange(at120Hz.currentRange, 30, 60, 60);
}

- (void)testMaximumBelow60IsTreatedAs60
{
  RCTAdaptiveFrameRate *frameRate = [[RCTAdaptiveFrameRate alloc] initWithMaximumFramesPerSecond:0];
  RCTAssertRange(frameRate.currentRange, 60, 60, 60);
}

- (void)testFactoryAdaptsOnlyAbove60Hz
{
  XCTAssertNil([RCTAdaptiveFrameRate adaptiveFrameRateForMaximumFramesPerSecond:30]);
  XCTAssertNil([RCTAdaptiveFrameRate adaptiveFrameRateForMaximumFramesPerSecond:60]);
  XCTAssertNotNil([RCTAdaptiveFrameRate adaptiveFrameRateForMaximumFramesPerSecond:61]);
  RCTAssertRange([RCTAdaptiveFrameRate adaptiveFrameRateForMaximumFramesPerSecond:120].currentRange, 60, 120, 120);
}

- (void)testControllerWritesRangeOnlyWhenItChanges
{
  RCTAdaptiveFrameRateController *controller =
      [[RCTAdaptiveFrameRateController alloc] initWithMaximumFramesPerSecond:120];
  RCTSpyDisplayLink *displayLink = [RCTSpyDisplayLink new];

  CFTimeInterval time = RCTRecordFrames(controller, displayLink, 0, RCTFastFrameWork, 8);

  RCTAssertRange(displayLink.preferredFrameRateRange, 60, 120, 120);
  XCTAssertEqual(displayLink.rangeWriteCount, 1u);

  RCTRecordFrames(controller, displayLink, time, 0.010, 8);

  RCTAssertRange(displayLink.preferredFrameRateRange, 30, 60, 60);
  XCTAssertEqual(displayLink.rangeWriteCount, 2u);
}

- (void)testControllerLeavesDisplayLinkAloneAt60Hz
{
  RCTAdaptiveFrameRateController *controller =
      [[RCTAdaptiveFrameRateController alloc] initWithMaximumFramesPerSecond:60];
  RCTSpyDisplayLink *displayLink = [RCTSpyDisplayLink new];

  RCTRecordFrames(controller, displayLink, 0, RCTSlowFrameWork, 8);

  XCTAssertEqual(displayLink.rangeWriteCount, 0u);
}

- (void)testControllerStartsOverForNewDisplayLink
{
  RCTAdaptiveFrameRateController *controller =
      [[RCTAdaptiveFrameRateController alloc] initWithMaximumFramesPerSecond:120];
  RCTSpyDisplayLink *previousDisplayLink = [RCTSpyDisplayLink new];
  RCTSpyDisplayLink *displayLink = [RCTSpyDisplayLink new];
  CFTimeInterval time = RCTRecordFrames(controller, previousDisplayLink, 0, RCTSlowFrameWork, 4);
  RCTAssertRange(previousDisplayLink.preferredFrameRateRange, 10, 24, 24);

  time = RCTRecordFrames(controller, displayLink, time, RCTFastFrameWork, 1);

  RCTAssertRange(displayLink.preferredFrameRateRange, 60, 120, 120);
  XCTAssertEqual(displayLink.rangeWriteCount, 1u);

  RCTRecordFrames(controller, displayLink, time, RCTFastFrameWork, 3);

  XCTAssertEqual(displayLink.rangeWriteCount, 1u);
}

- (void)testControllerStartsOverAfterPause
{
  RCTAdaptiveFrameRateController *controller =
      [[RCTAdaptiveFrameRateController alloc] initWithMaximumFramesPerSecond:120];
  RCTSpyDisplayLink *displayLink = [RCTSpyDisplayLink new];
  CFTimeInterval pauseStart = RCTRecordFrames(controller, displayLink, 0, RCTSlowFrameWork, 4);
  RCTAssertRange(displayLink.preferredFrameRateRange, 10, 24, 24);

  RCTRecordFrames(controller, displayLink, pauseStart + 0.25 + 1.0 / 1024, RCTFastFrameWork, 1);

  RCTAssertRange(displayLink.preferredFrameRateRange, 60, 120, 120);
}

- (void)testControllerKeepsSamplesAcross250msPause
{
  RCTAdaptiveFrameRateController *controller =
      [[RCTAdaptiveFrameRateController alloc] initWithMaximumFramesPerSecond:120];
  RCTSpyDisplayLink *displayLink = [RCTSpyDisplayLink new];
  CFTimeInterval pauseStart = RCTRecordFrames(controller, displayLink, 0, RCTSlowFrameWork, 4);

  RCTRecordFrames(controller, displayLink, pauseStart + 0.25, RCTFastFrameWork, 1);

  // (3 * 62.5 ms + 3.9 ms) / 4 = 47.8 ms, still over the 1/30 s budget.
  RCTAssertRange(displayLink.preferredFrameRateRange, 10, 24, 24);
}

- (void)testControllerDoesNotKeepDisplayLinkAlive
{
  RCTAdaptiveFrameRateController *controller =
      [[RCTAdaptiveFrameRateController alloc] initWithMaximumFramesPerSecond:120];
  __weak RCTSpyDisplayLink *weakDisplayLink;

  @autoreleasepool {
    RCTSpyDisplayLink *displayLink = [RCTSpyDisplayLink new];
    weakDisplayLink = displayLink;
    RCTRecordFrames(controller, displayLink, 0, RCTFastFrameWork, 1);
  }

  XCTAssertNil(weakDisplayLink);
}

@end
