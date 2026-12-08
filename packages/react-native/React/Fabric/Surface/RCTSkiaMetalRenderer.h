/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/cxxstableapi/PrivateGuard.h>

#import <UIKit/UIKit.h>

#import "RCTSkiaFrameDrawPlan.h"

NS_ASSUME_NONNULL_BEGIN

@interface RCTSkiaMetalRenderer : NSObject
+ (nullable instancetype)renderer;
+ (nullable instancetype)rendererSharingSurfaceWith:(nullable RCTSkiaMetalRenderer *)parent;
// A first frame or layout change uses CPU. Empty display layers can then be
// attached alongside that complete frame for the next stable Metal commit.
- (BOOL)hasMatchingLayers:(const std::vector<facebook::react::skia::composition::MetalBatch> &)batches;
- (void)warmLayers:(const std::vector<facebook::react::skia::composition::MetalBatch> &)batches;
- (BOOL)prepareFrame:(const facebook::react::skia::composition::FrameDrawPlan &)plan
             batches:(const std::vector<facebook::react::skia::composition::MetalBatch> &)batches;
- (void)presentPrepared:(void (^)(CFTimeInterval time))presented;
- (void)discardPrepared;
- (void)removeLayers;
@end

NS_ASSUME_NONNULL_END
