/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/cxxstableapi/PrivateGuard.h>

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

// Bounds the Skia backing stores of a content host inside native scroll views.
@interface RCTSkiaScrollViewport : NSObject
- (instancetype)initWithView:(UIView *)view invalidate:(void (^)(void))invalidate;
- (CGRect)rasterBounds;
@end

NS_ASSUME_NONNULL_END
