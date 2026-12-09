/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import "../../Fabric/Surface/RCTSkiaNativeTouchGeometry.h"

@interface RCTSkiaNativeTouchGeometryTests : XCTestCase
@end

@implementation RCTSkiaNativeTouchGeometryTests

- (void)testTrackingThroughNestedPerspectivePreservesTheCapturedPlane
{
  UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 480, 640)];
  UIView *parent = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 280, 300)];
  [root addSubview:parent];
  parent.bounds = CGRectMake(13, 21, 280, 300);
  parent.center = CGPointMake(148, 205);
  CATransform3D camera = CATransform3DIdentity;
  camera.m34 = -1.0 / 350;
  parent.layer.sublayerTransform = CATransform3DRotate(camera, 0.18, 0, 1, 0);
  parent.layer.transform = CATransform3DMakeRotation(0.31, 0, 1, 0);

  UIView *control = [[UIView alloc] initWithFrame:CGRectMake(12, 35, 80, 60)];
  [parent addSubview:control];
  control.bounds = CGRectMake(19, 11, 80, 60);
  control.layer.anchorPoint = CGPointMake(0.61, 0.36);
  control.layer.zPosition = 4;
  control.layer.anchorPointZ = 2;
  control.layer.transform = CATransform3DMakeRotation(0.24, 0, 0, 1);
  CGPoint position = control.layer.position;
  CATransform3D transform = control.layer.transform;

  simd_double3x3 captured = simd_matrix(
      simd_make_double3(1.3, 0.13, 0.0017), simd_make_double3(-0.11, 0.91, -0.0007), simd_make_double3(90, 100, 1));
  RCTSkiaNativeTouchGeometry *geometry = [[RCTSkiaNativeTouchGeometry alloc] initWithView:control localToRoot:captured];
  [geometry applyInRoot:root];
  for (int y = 0; y <= 60; y += 15) {
    for (int x = 0; x <= 80; x += 20) {
      simd_double3 expected = simd_mul(captured, simd_make_double3(x, y, 1));
      CGPoint actual = [control convertPoint:CGPointMake(x + 19, y + 11) toView:root];
      XCTAssertEqualWithAccuracy(actual.x, expected.x / expected.z, 0.001);
      XCTAssertEqualWithAccuracy(actual.y, expected.y / expected.z, 0.001);
    }
  }

  [geometry restore];
  XCTAssertTrue(CGPointEqualToPoint(control.layer.position, position));
  XCTAssertTrue(CATransform3DEqualToTransform(control.layer.transform, transform));
}

- (void)testScrollDuringNativeTrackingKeepsTheTouchDownCoordinates
{
  UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  UIScrollView *scroll = [[UIScrollView alloc] initWithFrame:root.bounds];
  scroll.contentSize = CGSizeMake(320, 900);
  [root addSubview:scroll];
  UISwitch *control = [[UISwitch alloc] initWithFrame:CGRectMake(20, 140, 0, 0)];
  [scroll addSubview:control];
  CGPoint local = CGPointMake(10, 12);
  CGPoint down = [control convertPoint:local toView:root];
  CGPoint origin = [control convertPoint:CGPointZero toView:root];
  simd_double3x3 captured = matrix_identity_double3x3;
  captured.columns[2] = simd_make_double3(origin.x, origin.y, 1);
  RCTSkiaNativeTouchGeometry *geometry = [[RCTSkiaNativeTouchGeometry alloc] initWithView:control localToRoot:captured];

  for (CGFloat offset : {24.0, 56.0}) {
    scroll.contentOffset = CGPointMake(0, offset);
    [geometry applyInRoot:root];
    CGPoint tracked = [control convertPoint:local toView:root];
    XCTAssertEqualWithAccuracy(tracked.x, down.x, 0.001);
    XCTAssertEqualWithAccuracy(tracked.y, down.y, 0.001);
  }
  [geometry restore];
  XCTAssertEqualWithAccuracy([control convertPoint:local toView:root].y, down.y - 56, 0.001);
}

@end
