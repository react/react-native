/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTPullToRefreshViewComponentView.h>
#import <React/RCTScrollViewComponentView.h>
#import <XCTest/XCTest.h>
#import <react/renderer/components/FBReactNativeSpec/Props.h>

using facebook::react::Props;
using facebook::react::PullToRefreshViewProps;

#if TARGET_OS_IOS

static Props::Shared makeRefreshProps(bool refreshing)
{
  auto props = std::make_shared<PullToRefreshViewProps>();
  props->refreshing = refreshing;
  return props;
}

static NSUInteger countAnimations(CALayer *layer)
{
  NSUInteger count = layer.animationKeys.count;
  for (CALayer *sublayer in layer.sublayers) {
    count += countAnimations(sublayer);
  }
  return count;
}

@interface RCTPullToRefreshViewComponentViewTests : XCTestCase
@end

@implementation RCTPullToRefreshViewComponentViewTests {
  UIWindow *_window;
  RCTScrollViewComponentView *_scrollView;
  RCTPullToRefreshViewComponentView *_component;
  Props::Shared _currentProps;
}

- (void)setUp
{
  [super setUp];
  _window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  _scrollView = [[RCTScrollViewComponentView alloc] initWithFrame:_window.bounds];
  _scrollView.scrollView.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
  _scrollView.scrollView.contentSize = CGSizeMake(320, 2000);
  _component = [RCTPullToRefreshViewComponentView new];
  [_scrollView addSubview:_component];
  [self enterWindow];
}

- (void)tearDown
{
  [_scrollView removeFromSuperview];
  _window = nil;
  _currentProps = nullptr;
  [super tearDown];
}

- (void)enterWindow
{
  [_window addSubview:_scrollView];
  [_window layoutIfNeeded];
  [CATransaction flush];
}

// Core Animation drops the animations of layers outside the layer tree when it commits, hence the flushes
- (void)leaveWindow
{
  [_scrollView removeFromSuperview];
  [CATransaction flush];
}

- (void)setRefreshing:(BOOL)refreshing
{
  auto props = makeRefreshProps(refreshing);
  [_component updateProps:props oldProps:_currentProps];
  _currentProps = props;
  [_window layoutIfNeeded];
}

- (UIRefreshControl *)refreshControl
{
  return _scrollView.scrollView.refreshControl;
}

- (void)testRefreshingStartedOffscreenBeginsWhenReturningToWindow
{
  [self leaveWindow];
  [self setRefreshing:YES];
  XCTAssertEqual(_scrollView.scrollView.contentOffset.y, 0);

  [self enterWindow];
  XCTAssertTrue(self.refreshControl.isRefreshing);
  XCTAssertLessThan(_scrollView.scrollView.contentOffset.y, 0);
}

- (void)testRefreshingStartedAndEndedOffscreenLeavesNoGap
{
  [self leaveWindow];
  [self setRefreshing:YES];
  [self setRefreshing:NO];
  [self enterWindow];

  XCTAssertFalse(self.refreshControl.isRefreshing);
  XCTAssertEqual(_scrollView.scrollView.contentOffset.y, 0);
}

- (void)testSpinnerKeepsAnimatingWhenReturningToWindow
{
  [self setRefreshing:YES];
  CGPoint contentOffset = _scrollView.scrollView.contentOffset;
  UIEdgeInsets contentInset = _scrollView.scrollView.contentInset;

  [self leaveWindow];
  XCTAssertEqual(countAnimations(self.refreshControl.layer), 0u);

  [self enterWindow];
  XCTAssertTrue(self.refreshControl.isRefreshing);
  XCTAssertGreaterThan(countAnimations(self.refreshControl.layer), 0u);
  XCTAssertEqual(_scrollView.scrollView.contentOffset.y, contentOffset.y);
  XCTAssertEqual(_scrollView.scrollView.contentInset.top, contentInset.top);
}

- (void)testSpinnerKeepsAnimatingWhenReturningToWindowWithAnimationsDisabled
{
  [self setRefreshing:YES];
  [self leaveWindow];
  [UIView performWithoutAnimation:^{
    [self enterWindow];
  }];

  XCTAssertTrue(self.refreshControl.isRefreshing);
  XCTAssertGreaterThan(countAnimations(self.refreshControl.layer), 0u);
}

- (void)testScrollPositionIsKeptWhenReturningToWindowWhileRefreshing
{
  [self setRefreshing:YES];
  _scrollView.scrollView.contentOffset = CGPointMake(0, 300);

  [self leaveWindow];
  [self enterWindow];

  XCTAssertTrue(self.refreshControl.isRefreshing);
  XCTAssertEqual(_scrollView.scrollView.contentOffset.y, 300);
}

@end

#endif
