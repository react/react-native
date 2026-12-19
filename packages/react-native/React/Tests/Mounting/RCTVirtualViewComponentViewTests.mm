/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTScrollViewComponentView.h>
#import <React/RCTVirtualViewComponentView.h>
#import <React/RCTVirtualViewContainerState.h>
#import <XCTest/XCTest.h>
#import <react/renderer/core/LayoutMetrics.h>

using facebook::react::EmptyLayoutMetrics;
using facebook::react::LayoutMetrics;

#if TARGET_OS_IOS

static void RCTLayOutVirtualView(RCTVirtualViewComponentView *virtualView)
{
  LayoutMetrics layoutMetrics = EmptyLayoutMetrics;
  layoutMetrics.frame.size = {.width = 100, .height = 50};
  [virtualView updateLayoutMetrics:layoutMetrics oldLayoutMetrics:EmptyLayoutMetrics];
}

static BOOL RCTScrollViewTracksVirtualView(
    RCTScrollViewComponentView *scrollView,
    RCTVirtualViewComponentView *virtualView)
{
  NSSet *virtualViews = [scrollView.virtualViewContainerState valueForKey:@"virtualViews"];
  return [virtualViews containsObject:virtualView];
}

@interface RCTVirtualViewComponentViewTests : XCTestCase
@end

@implementation RCTVirtualViewComponentViewTests

- (void)testScrollViewAndVirtualViewDeallocateWithoutRecycling
{
  __weak RCTScrollViewComponentView *weakScrollView = nil;
  __weak RCTVirtualViewComponentView *weakVirtualView = nil;

  @autoreleasepool {
    UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
    RCTScrollViewComponentView *scrollView =
        [[RCTScrollViewComponentView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
    RCTVirtualViewComponentView *virtualView = [[RCTVirtualViewComponentView alloc] initWithFrame:CGRectZero];
    [scrollView.scrollView addSubview:virtualView];
    [window addSubview:scrollView];
    RCTLayOutVirtualView(virtualView);
    XCTAssertTrue(RCTScrollViewTracksVirtualView(scrollView, virtualView));

    [scrollView removeFromSuperview];
    window.windowScene = nil;
    weakScrollView = scrollView;
    weakVirtualView = virtualView;
  }

  XCTAssertNil(weakScrollView);
  XCTAssertNil(weakVirtualView);
}

- (void)testPrepareForRecycleRemovesVirtualViewFromItsScrollView
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  RCTScrollViewComponentView *scrollView =
      [[RCTScrollViewComponentView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  RCTVirtualViewComponentView *virtualView = [[RCTVirtualViewComponentView alloc] initWithFrame:CGRectZero];
  [scrollView.scrollView addSubview:virtualView];
  [window addSubview:scrollView];
  RCTLayOutVirtualView(virtualView);
  XCTAssertTrue(RCTScrollViewTracksVirtualView(scrollView, virtualView));

  [virtualView prepareForRecycle];

  XCTAssertFalse(RCTScrollViewTracksVirtualView(scrollView, virtualView));
  window.windowScene = nil;
}

- (void)testVirtualViewRegistersWithNewScrollViewAfterReparenting
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  RCTScrollViewComponentView *firstScrollView =
      [[RCTScrollViewComponentView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  RCTScrollViewComponentView *secondScrollView =
      [[RCTScrollViewComponentView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  RCTVirtualViewComponentView *virtualView = [[RCTVirtualViewComponentView alloc] initWithFrame:CGRectZero];
  [window addSubview:firstScrollView];
  [window addSubview:secondScrollView];
  [firstScrollView.scrollView addSubview:virtualView];
  RCTLayOutVirtualView(virtualView);

  [virtualView removeFromSuperview];
  [secondScrollView.scrollView addSubview:virtualView];
  RCTLayOutVirtualView(virtualView);

  XCTAssertTrue(RCTScrollViewTracksVirtualView(secondScrollView, virtualView));
  [virtualView prepareForRecycle];
  XCTAssertFalse(RCTScrollViewTracksVirtualView(secondScrollView, virtualView));
  window.windowScene = nil;
}

@end

#endif
