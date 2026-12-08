/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import "../../Fabric/Surface/RCTSkiaScrollViewport.h"

@interface RCTSkiaScrollViewportTests : XCTestCase
@end

@implementation RCTSkiaScrollViewportTests

- (void)testRasterWindowFollowsTheOwningScrollView
{
  UIScrollView *first = [[UIScrollView alloc] initWithFrame:CGRectMake(0, 0, 100, 150)];
  first.contentSize = CGSizeMake(100, 6000);
  UIView *host = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 6000)];
  [first addSubview:host];
  __block int invalidations = 0;
  RCTSkiaScrollViewport *viewport = [[RCTSkiaScrollViewport alloc] initWithView:host
                                                                     invalidate:^{
                                                                       ++invalidations;
                                                                     }];
  XCTAssertTrue(CGRectEqualToRect(viewport.rasterBounds, CGRectMake(0, 0, 100, 225)));
  first.contentOffset = CGPointMake(0, 30);
  XCTAssertEqual(invalidations, 0);
  first.contentOffset = CGPointMake(0, 2000);
  XCTAssertGreaterThan(invalidations, 0);
  XCTAssertTrue(CGRectEqualToRect(viewport.rasterBounds, CGRectMake(0, 1925, 100, 300)));

  UIScrollView *second = [[UIScrollView alloc] initWithFrame:first.frame];
  second.contentSize = first.contentSize;
  [second addSubview:host];
  XCTAssertTrue(CGRectEqualToRect(viewport.rasterBounds, CGRectMake(0, 0, 100, 225)));
  invalidations = 0;
  first.contentOffset = CGPointMake(0, 4000);
  XCTAssertEqual(invalidations, 0);
  second.contentOffset = CGPointMake(0, 1000);
  XCTAssertGreaterThan(invalidations, 0);
}

- (void)testOffscreenHostReleasesItsRasterWindowAndCanReturn
{
  UIScrollView *outer = [[UIScrollView alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
  outer.contentSize = CGSizeMake(200, 1000);
  UIScrollView *inner = [[UIScrollView alloc] initWithFrame:CGRectMake(0, 0, 200, 150)];
  [outer addSubview:inner];
  inner.contentSize = CGSizeMake(200, 5000);
  UIView *host = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 200, 5000)];
  [inner addSubview:host];
  __block BOOL invalidated = NO;
  RCTSkiaScrollViewport *viewport = [[RCTSkiaScrollViewport alloc] initWithView:host
                                                                     invalidate:^{
                                                                       invalidated = YES;
                                                                     }];
  XCTAssertFalse(CGRectIsEmpty(viewport.rasterBounds));
  outer.contentOffset = CGPointMake(0, 700);
  XCTAssertTrue(invalidated);
  XCTAssertTrue(CGRectIsEmpty(viewport.rasterBounds));
  invalidated = NO;
  outer.contentOffset = CGPointZero;
  XCTAssertTrue(invalidated);
  XCTAssertFalse(CGRectIsEmpty(viewport.rasterBounds));
}

@end
