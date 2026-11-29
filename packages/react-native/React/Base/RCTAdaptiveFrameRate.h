/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <Foundation/Foundation.h>
#import <QuartzCore/QuartzCore.h>

NS_ASSUME_NONNULL_BEGIN

/**
 * Chooses a frame rate range for a display link from how long its recent
 * frames took to process. Frames run at the screen's maximum rate while the
 * work fits the frame budget, and step down to a steady 60, 30 or 24 fps when
 * it does not, rather than dropping frames unevenly.
 *
 * Not thread safe: use each instance from the thread its display link ticks on.
 */
@interface RCTAdaptiveFrameRate : NSObject

/**
 * Returns nil when maximumFramesPerSecond is 60 or less, so callers leave
 * their display link at its default rate.
 */
+ (nullable instancetype)adaptiveFrameRateForMaximumFramesPerSecond:(NSInteger)maximumFramesPerSecond;

/**
 * Uses the main screen's maximum frame rate. Main thread only, because it
 * reads UIScreen.
 */
+ (nullable instancetype)adaptiveFrameRateForMainScreen;

- (instancetype)initWithMaximumFramesPerSecond:(NSInteger)maximumFramesPerSecond NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@property (nonatomic, readonly) CAFrameRateRange currentRange;

/**
 * Records how long one frame's work took. Returns YES when this changed
 * currentRange, which is when the display link needs to be updated.
 */
- (BOOL)recordFrameWorkDuration:(NSTimeInterval)seconds;

#if !TARGET_OS_OSX
- (void)applyToDisplayLink:(CADisplayLink *)displayLink;
#endif

@end

#if !TARGET_OS_OSX

/**
 * Adapts the frame rate of the display links that one target ticks for. Each
 * new display link, and each one that ticks again after a pause of more than
 * 250 ms, starts over at the screen's maximum rate with no samples. Work
 * measured for one animation then does not slow down the next.
 *
 * Not thread safe: use it only from the display link's tick, on the main thread.
 */
@interface RCTAdaptiveFrameRateController : NSObject

/**
 * Follows the main screen's maximum frame rate, which it reads each time a
 * display link starts over.
 */
- (instancetype)init;

/**
 * Uses maximumFramesPerSecond in place of the main screen's maximum.
 */
- (instancetype)initWithMaximumFramesPerSecond:(NSInteger)maximumFramesPerSecond;

/**
 * Records the work that one tick of displayLink did between two
 * CACurrentMediaTime() readings, and sets the display link's
 * preferredFrameRateRange when the chosen range changes.
 */
- (void)recordFrameWorkFrom:(CFTimeInterval)startTime
                         to:(CFTimeInterval)endTime
             forDisplayLink:(CADisplayLink *)displayLink;

@end

#endif

NS_ASSUME_NONNULL_END
