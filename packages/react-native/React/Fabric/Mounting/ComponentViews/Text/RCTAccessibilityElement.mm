/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTAccessibilityElement.h"

#import <React/RCTUtils.h>

@implementation RCTAccessibilityElement

- (CGRect)accessibilityFrame
{
  UIView *container = (UIView *)self.accessibilityContainer;
  if (CGRectEqualToRect(_frameInContainerSpace, CGRectZero)) {
    return UIAccessibilityConvertFrameToScreenCoordinates(container.bounds, container);
  } else {
    return UIAccessibilityConvertFrameToScreenCoordinates(_frameInContainerSpace, container);
  }
}

- (BOOL)accessibilityActivate
{
  if (_activationURL == nil) {
    return [super accessibilityActivate];
  }
  [RCTSharedApplication() openURL:_activationURL options:@{} completionHandler:nil];
  return YES;
}

@end
