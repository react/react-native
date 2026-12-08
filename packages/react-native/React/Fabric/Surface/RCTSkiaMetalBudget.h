/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/cxxstableapi/PrivateGuard.h>

#import <Foundation/Foundation.h>

@interface RCTSkiaMetalSurfaceBudget : NSObject
- (size_t)surfaceRoom;
- (BOOL)holdsOnlyBytes:(size_t)bytes;
@end

@interface RCTSkiaMetalReservation : NSObject
@property (nonatomic, readonly) size_t bytes;
- (instancetype)initWithBytes:(size_t)bytes budget:(RCTSkiaMetalSurfaceBudget *)budget;
- (BOOL)resizeToBytes:(size_t)bytes;
- (void)beginPresentation;
- (void)beginTargetFlush;
- (void)reuseCompletedTarget;
- (void)relinquish;
@end
