/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTStatusBarAppearance.h"

#if !TARGET_OS_TV
#import "RCTAssert.h"
#import "RCTUtils.h"

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
static UIStatusBarStyle sStyle = UIStatusBarStyleDefault;
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
static BOOL sHidden = NO;
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
static UIStatusBarAnimation sUpdateAnimation = UIStatusBarAnimationNone;
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
static BOOL sVerticalBarDisabled = NO;

@implementation RCTStatusBarAppearance

+ (UIStatusBarStyle)style
{
  return sStyle;
}

+ (BOOL)hidden
{
  return sHidden;
}

+ (UIStatusBarAnimation)updateAnimation
{
  return sUpdateAnimation;
}

+ (BOOL)verticalBarDisabled
{
  return sVerticalBarDisabled;
}

+ (void)setStyle:(UIStatusBarStyle)style animated:(BOOL)animated
{
  RCTAssertMainQueue();
  sStyle = style;
  [self updateStatusBarAnimated:animated];
}

+ (void)setHidden:(BOOL)hidden withAnimation:(UIStatusBarAnimation)animation
{
  RCTAssertMainQueue();
  sHidden = hidden;
  sUpdateAnimation = animation;
  [self updateStatusBarAnimated:animation != UIStatusBarAnimationNone];
}

+ (void)setVerticalBarDisabled:(BOOL)disabled
{
  RCTAssertMainQueue();
  sVerticalBarDisabled = disabled;
#if defined(__IPHONE_OS_VERSION_MAX_ALLOWED) && __IPHONE_OS_VERSION_MAX_ALLOWED >= 270100 /* __IPHONE_27_1 */
  if (@available(iOS 27.1, *)) {
    for (UIViewController *viewController = RCTKeyWindow().rootViewController; viewController != nil;
         viewController = viewController.presentedViewController) {
      [viewController setNeedsUpdateOfVerticalBarConfiguration];
    }
  }
#endif
}

+ (void)updateStatusBarAnimated:(BOOL)animated
{
  UIViewController *viewController = RCTPresentedViewController();
  if (animated) {
    [UIView animateWithDuration:UINavigationControllerHideShowBarDuration
                     animations:^{
                       [viewController setNeedsStatusBarAppearanceUpdate];
                     }];
  } else {
    [viewController setNeedsStatusBarAppearanceUpdate];
  }
}

@end
#endif
