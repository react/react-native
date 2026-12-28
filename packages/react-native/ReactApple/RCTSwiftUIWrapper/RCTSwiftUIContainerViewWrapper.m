/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTSwiftUIContainerViewWrapper.h"

@import RCTSwiftUI;

@interface RCTSwiftUIContainerViewWrapper ()
@property (nonatomic, strong) RCTSwiftUIContainerView *swiftContainerView;
@end

@implementation RCTSwiftUIContainerViewWrapper

- (instancetype)init
{
  if (self = [super init]) {
    _swiftContainerView = [RCTSwiftUIContainerView new];
  }
  return self;
}

- (UIView *_Nullable)contentView
{
  return [self.swiftContainerView contentView];
}

- (UIView *_Nullable)hostingView
{
  return [self.swiftContainerView hostingView];
}

- (void)resetStyles
{
  [self.swiftContainerView resetStyles];
}

- (void)beginFilterUpdates
{
  [self.swiftContainerView beginFilterUpdates];
}

- (void)commitFilterUpdates
{
  [self.swiftContainerView commitFilterUpdates];
}

- (void)updateContentView:(UIView *)view
{
  return [self.swiftContainerView updateContentView:view];
}

- (void)addBlurRadius:(NSNumber *)radius
{
  [self.swiftContainerView addBlurRadius:radius];
}

- (void)addGrayscale:(NSNumber *)grayscale
{
  [self.swiftContainerView addGrayscale:grayscale];
}

- (void)addSaturation:(NSNumber *)saturation
{
  [self.swiftContainerView addSaturation:saturation];
}

- (void)addContrast:(NSNumber *)contrast
{
  [self.swiftContainerView addContrast:contrast];
}

- (void)addHueRotate:(NSNumber *)degrees
{
  [self.swiftContainerView addHueRotate:degrees];
}

- (void)addDropShadow:(NSNumber *)standardDeviation x:(NSNumber *)x y:(NSNumber *)y color:(UIColor *)color
{
  [self.swiftContainerView addDropShadowWithStandardDeviation:standardDeviation x:x y:y color:color];
}

- (void)updateLayoutWithBounds:(CGRect)bounds
{
  [self.swiftContainerView updateLayoutWithBounds:bounds];
}

@end
