/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#import <UIKit/UIKit.h>

@class RCTSkiaNativeTouchGeometry;

NS_ASSUME_NONNULL_BEGIN

// Detached, geometry-only snapshot. Main-thread only. Mirrors ordinary flattening
// view-backed layers, not presentation geometry, layout, constraints or content.
// Base UIView proxies cannot reproduce arbitrary custom setter/convertRect side
// effects. Unsupported chains and non-finite/singular projections fail explicitly;
// there is no raster fallback. Real views/layers and captures are never written.
@interface RCTSkiaFrameGeometry : NSObject
- (nullable instancetype)initWithRoot:(UIView *)root
                               views:(NSArray<UIView *> *)views
                            captures:(NSArray<RCTSkiaNativeTouchGeometry *> *)captures;
- (BOOL)getPosition:(CGPoint *)position transform:(CATransform3D *)transform forView:(UIView *)view;
// Mutates proxies only. On the main thread, failure poisons the plan: discard it.
// Off-main calls are rejected before accessing plan state.
// center is optional and has UIView.center semantics, like the legacy projection.
- (BOOL)applyTransform:(CATransform3D)transform
            zPosition:(CGFloat)zPosition
               center:(nullable const CGPoint *)center
              forView:(UIView *)view;
- (BOOL)convertRect:(CGRect)rect fromView:(UIView *)source toView:(UIView *)target result:(CGRect *)result;
@end

NS_ASSUME_NONNULL_END
