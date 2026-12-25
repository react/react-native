/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <ImageIO/ImageIO.h>
#import <XCTest/XCTest.h>

#import <React/RCTAnimatedImage.h>
#import <React/RCTUIImageViewAnimated.h>

@interface RCTUIImageViewAnimated (Testing)
- (BOOL)paused;
- (void)stop;
@end

// A 2×2 GIF with a red and a blue frame that loops forever.
static RCTAnimatedImage *RCTTwoFrameAnimatedImage(void)
{
  NSMutableData *data = [NSMutableData data];
  CGImageDestinationRef destination =
      CGImageDestinationCreateWithData((__bridge CFMutableDataRef)data, CFSTR("com.compuserve.gif"), 2, NULL);
  NSDictionary *gifProperties =
      @{(__bridge NSString *)kCGImagePropertyGIFDictionary : @{(__bridge NSString *)kCGImagePropertyGIFLoopCount : @0}};
  CGImageDestinationSetProperties(destination, (__bridge CFDictionaryRef)gifProperties);
  NSDictionary *frameProperties = @{
    (__bridge NSString *)kCGImagePropertyGIFDictionary : @{(__bridge NSString *)kCGImagePropertyGIFDelayTime : @0.1}
  };
  for (UIColor *color in @[ UIColor.redColor, UIColor.blueColor ]) {
    UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(2, 2)];
    UIImage *frame = [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) {
      [color setFill];
      [context fillRect:CGRectMake(0, 0, 2, 2)];
    }];
    CGImageDestinationAddImage(destination, frame.CGImage, (__bridge CFDictionaryRef)frameProperties);
  }
  CGImageDestinationFinalize(destination);
  CFRelease(destination);
  return [[RCTAnimatedImage alloc] initWithData:data scale:1];
}

@interface RCTUIImageViewAnimatedTests : XCTestCase
@end

@implementation RCTUIImageViewAnimatedTests {
  UIWindow *_window;
  RCTUIImageViewAnimated *_view;
}

- (void)setUp
{
  [super setUp];
  _window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  _view = [[RCTUIImageViewAnimated alloc] initWithFrame:CGRectMake(0, 0, 10, 10)];
}

- (void)testTheFixtureIsAnimated
{
  RCTAnimatedImage *image = RCTTwoFrameAnimatedImage();
  XCTAssertNotNil(image);
  XCTAssertEqual(image.animatedImageFrameCount, 2u);
}

- (void)testAnimationPausesOffWindowAndResumesWhenShownAgain
{
  [_window addSubview:_view];
  _view.image = RCTTwoFrameAnimatedImage();
  XCTAssertFalse([_view paused]);

  [_view removeFromSuperview];
  XCTAssertTrue([_view paused]);

  [_window addSubview:_view];
  XCTAssertFalse([_view paused]);
}

- (void)testAnimationPausesWhenAnAncestorLeavesTheWindow
{
  // removeClippedSubviews detaches a parent of the image view, not the view itself.
  UIView *container = [UIView new];
  [container addSubview:_view];
  [_window addSubview:container];
  _view.image = RCTTwoFrameAnimatedImage();
  XCTAssertFalse([_view paused]);

  [container removeFromSuperview];
  XCTAssertTrue([_view paused]);

  [_window addSubview:container];
  XCTAssertFalse([_view paused]);
}

- (void)testImageSetOffWindowStartsWhenTheViewIsShown
{
  _view.image = RCTTwoFrameAnimatedImage();
  XCTAssertTrue([_view paused]);
  // The first frame is shown even before the view is in a window.
  XCTAssertNotNil(_view.image);

  [_window addSubview:_view];
  XCTAssertFalse([_view paused]);
}

- (void)testStoppedAnimationStaysStoppedWhenShownAgain
{
  [_window addSubview:_view];
  _view.image = RCTTwoFrameAnimatedImage();
  [_view stop];

  [_view removeFromSuperview];
  [_window addSubview:_view];

  XCTAssertTrue([_view paused]);
}

- (void)testImageReplacedOffWindowStartsTheNewAnimationWhenShown
{
  _view.image = RCTTwoFrameAnimatedImage();
  _view.image = nil;
  _view.image = RCTTwoFrameAnimatedImage();
  XCTAssertTrue([_view paused]);

  [_window addSubview:_view];

  XCTAssertFalse([_view paused]);
}

- (void)testImageClearedOffWindowDoesNotAnimateWhenShown
{
  _view.image = RCTTwoFrameAnimatedImage();
  _view.image = nil;

  [_window addSubview:_view];

  XCTAssertNil(_view.image);
  XCTAssertFalse([[_view valueForKey:@"pausedOffWindow"] boolValue]);
}

@end
