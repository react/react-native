/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTPausedInDebuggerOverlayController.h"

#import <QuartzCore/QuartzCore.h>
#import <React/RCTDevBanner.h>

// The debugger frontend sends a generic message with each pause; the banner shows React Native's own wording, which
// also tells someone who is not debugging what happened to the app.
static NSString *const RCTPausedInDebuggerMessage = @"App paused in debugger";
static NSString *const RCTPausedInDebuggerSubtitle = @"Tap to resume";
static NSString *const RCTPausedInDebuggerResumeFromDebuggerSubtitle = @"Resume from the debugger";

static const CGFloat RCTPausedInDebuggerBannerMinHeight = 46;
static const CGFloat RCTPausedInDebuggerIconSize = 28;
static const CGFloat RCTPausedInDebuggerSubtitleFontSize = 10.5;

static UIColor *RCTPausedInDebuggerBackgroundColor(void)
{
  return [UIColor colorWithDynamicProvider:^UIColor *(UITraitCollection *traits) {
    return traits.userInterfaceStyle == UIUserInterfaceStyleDark
        ? [UIColor colorWithRed:1 green:0.92 blue:0.55 alpha:1]
        : [UIColor colorWithRed:1 green:0.962 blue:0.789 alpha:1];
  }];
}

/**
 * The paused-in-debugger state of the dev banner: a yellow capsule with a leading pause icon and a "Tap to resume"
 * line, over a dimmed app that takes no touches. It stays on top of any loading banner, and a tap on it resumes.
 * Without onResume, its second line asks to resume from the debugger instead, and taps do nothing; -showSnapshot then
 * draws it while the main thread is blocked.
 */
@interface RCTPausedInDebuggerBanner : RCTDevBanner
@property (nonatomic, copy, nullable) dispatch_block_t onResume;
@end

@implementation RCTPausedInDebuggerBanner

- (NSString *)subtitle
{
  return _onResume != nil ? RCTPausedInDebuggerSubtitle : RCTPausedInDebuggerResumeFromDebuggerSubtitle;
}

- (void)show
{
  [self showMessage:RCTPausedInDebuggerMessage
                color:UIColor.blackColor
      backgroundColor:RCTPausedInDebuggerBackgroundColor()
        dismissButton:NO];
}

- (void)showSnapshot
{
  [self showSnapshotOfMessage:RCTPausedInDebuggerMessage
                        color:UIColor.blackColor
              backgroundColor:RCTPausedInDebuggerBackgroundColor()];
}

#if !TARGET_OS_TV
// Below the loading banners' windows, so they stay readable and tappable above the dimming while the app is paused.
- (UIWindowLevel)windowLevel
{
  return UIWindowLevelStatusBar + 1;
}
#endif

- (BOOL)dimsBackground
{
  return YES;
}

- (NSUInteger)stackLevel
{
  return 0;
}

- (CGFloat)minimumHeight
{
  return RCTPausedInDebuggerBannerMinHeight;
}

- (NSDirectionalEdgeInsets)labelInsets
{
  CGFloat iconInset = (RCTPausedInDebuggerBannerMinHeight - RCTPausedInDebuggerIconSize) / 2;
  return NSDirectionalEdgeInsetsMake(7, iconInset, 7, 16);
}

- (UIView *)makeLeadingAccessoryView
{
  UIImageSymbolConfiguration *configuration =
      [[UIImageSymbolConfiguration configurationWithPointSize:RCTPausedInDebuggerIconSize]
          configurationByApplyingConfiguration:[UIImageSymbolConfiguration configurationWithPaletteColors:@[
            // The capsule's glass deepens its light fill, so the bars take the color it renders at.
            [UIColor colorWithDynamicProvider:^UIColor *(UITraitCollection *traits) {
              return traits.userInterfaceStyle == UIUserInterfaceStyleDark
                  ? [UIColor colorWithRed:1 green:0.92 blue:0.55 alpha:1]
                  : [UIColor colorWithRed:1 green:0.953 blue:0.682 alpha:1];
            }],
            [UIColor colorWithRed:0.343 green:0.269 blue:0.105 alpha:1],
          ]]];
  UIImageView *icon = [[UIImageView alloc] initWithImage:[UIImage systemImageNamed:@"pause.circle.fill"
                                                                 withConfiguration:configuration]];
  icon.contentMode = UIViewContentModeScaleAspectFit;
  icon.translatesAutoresizingMaskIntoConstraints = NO;
  [NSLayoutConstraint activateConstraints:@[
    [icon.widthAnchor constraintEqualToConstant:RCTPausedInDebuggerIconSize],
    [icon.heightAnchor constraintEqualToConstant:RCTPausedInDebuggerIconSize],
  ]];
  return icon;
}

- (NSAttributedString *)attributedTextForMessage:(NSString *)message textColor:(UIColor *)textColor
{
  NSMutableAttributedString *text = [[super attributedTextForMessage:message textColor:textColor] mutableCopy];
  NSParagraphStyle *messageStyle = [text attribute:NSParagraphStyleAttributeName atIndex:0 effectiveRange:nil];
  [text appendAttributedString:[[NSAttributedString alloc]
                                   initWithString:[@"\n" stringByAppendingString:[self subtitle]]
                                       attributes:@{
                                         NSParagraphStyleAttributeName : messageStyle,
                                         NSFontAttributeName :
                                             [UIFont systemFontOfSize:RCTPausedInDebuggerSubtitleFontSize
                                                               weight:UIFontWeightRegular],
                                         NSForegroundColorAttributeName : [textColor colorWithAlphaComponent:0.6],
                                       }]];
  return text;
}

- (NSString *)accessibilityLabelForMessage:(NSString *)message
{
  return [NSString stringWithFormat:@"%@. %@.", message, [self subtitle]];
}

- (void)didTapCapsule
{
  if (_onResume != nil) {
    _onResume();
  }
}

@end

@implementation RCTPausedInDebuggerOverlayController {
  // A dedicated banner, so the paused state neither replaces nor is replaced by the loading messages.
  RCTPausedInDebuggerBanner *_banner;
}

- (instancetype)init
{
  if (self = [super init]) {
    _banner = [RCTPausedInDebuggerBanner new];
  }
  return self;
}

- (void)showWithMessage:(__unused NSString *)message onResume:(void (^)(void))onResume
{
  _banner.onResume = onResume;
  if (onResume == nil) {
    // The main thread is blocked, possibly inside a Core Animation commit, so the banner's window can't reach the
    // screen.
    [_banner showSnapshot];
    return;
  }
  [_banner show];
  // Committed at once, because the main thread may block before the run loop commits, e.g. when JS pauses on it.
  [CATransaction flush];
}

- (void)hide
{
  [_banner hide];
}

@end
