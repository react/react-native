/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

@interface RCTSwiftUIContainerViewWrapper : NSObject

- (UIView *_Nullable)contentView;

// Filters apply in the order they are added, and a filter can be added more
// than once. To set the filters of a view, call `beginFilterUpdates`, then the
// `add*` methods in order, then `commitFilterUpdates`. An `add*` call outside
// this pair appends to the current filters.
- (void)beginFilterUpdates;
- (void)commitFilterUpdates;
- (void)addBlurRadius:(NSNumber *)radius;
- (void)addGrayscale:(NSNumber *)grayscale;
- (void)addDropShadow:(NSNumber *)standardDeviation x:(NSNumber *)x y:(NSNumber *)y color:(UIColor *)color;
- (void)addSaturation:(NSNumber *)saturation;
- (void)addContrast:(NSNumber *)contrast;
- (void)addHueRotate:(NSNumber *)degrees;
- (void)updateContentView:(UIView *)view;
- (UIView *_Nullable)hostingView;
- (void)resetStyles;
- (void)updateLayoutWithBounds:(CGRect)bounds;

@end

NS_ASSUME_NONNULL_END
