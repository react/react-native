/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <React/RCTBoxShadow.h>

using namespace facebook::react;

static BoxShadow outsetShadow(Float offsetX, Float offsetY, Float blurRadius, Float spreadDistance)
{
  return {
      .offsetX = offsetX,
      .offsetY = offsetY,
      .blurRadius = blurRadius,
      .spreadDistance = spreadDistance,
      .color = colorFromRGBA(0, 0, 0, 255),
      .inset = false,
  };
}

static BoxShadow insetShadow(Float offsetX, Float offsetY, Float blurRadius, Float spreadDistance)
{
  BoxShadow shadow = outsetShadow(offsetX, offsetY, blurRadius, spreadDistance);
  shadow.inset = true;
  return shadow;
}

static RCTCornerRadii uniformCornerRadii(CGFloat radius)
{
  return {radius, radius, radius, radius, radius, radius, radius, radius};
}

static CGRect shadowPathBounds(CALayer *shadowLayer)
{
  return CGPathGetBoundingBox(shadowLayer.shadowPath);
}

static CGRect maskPathBounds(CALayer *shadowLayer)
{
  return CGPathGetBoundingBox(((CAShapeLayer *)shadowLayer.mask).path);
}

#define RCTAssertRectEqual(actual, expected)   \
  XCTAssertTrue(                               \
      CGRectEqualToRect((actual), (expected)), \
      @"%@ is not equal to %@",                \
      NSStringFromCGRect(actual),              \
      NSStringFromCGRect(expected))

@interface RCTBoxShadowTests : XCTestCase

@end

@implementation RCTBoxShadowTests

- (void)testOutsetShadowWithNegativeSpreadOnZeroSizedLayerIsEmpty
{
  CALayer *shadowLayer =
      RCTGetBoxShadowLayer(outsetShadow(0, 1, 2, -1), uniformCornerRadii(8), UIEdgeInsetsZero, CGSizeZero);

  RCTAssertRectEqual(shadowPathBounds(shadowLayer), CGRectMake(0, 1, 0, 0));
  // Mask = layer rect (empty, at the origin) + shadow rect padded by 2 * (blur + 1).
  RCTAssertRectEqual(maskPathBounds(shadowLayer), CGRectMake(-6, -5, 12, 12));
}

- (void)testOutsetShadowWithNegativeSpreadClampsEachAxisIndependently
{
  CALayer *shadowLayer =
      RCTGetBoxShadowLayer(outsetShadow(0, 0, 0, -1), uniformCornerRadii(0), UIEdgeInsetsZero, CGSizeMake(100, 1));

  // The width shrinks by the spread on each side; the height cannot go below zero, so it collapses onto the centre.
  RCTAssertRectEqual(shadowPathBounds(shadowLayer), CGRectMake(1, 0.5, 98, 0));
}

- (void)testOutsetShadowWithNegativeSpreadSmallerThanLayer
{
  CALayer *shadowLayer =
      RCTGetBoxShadowLayer(outsetShadow(2, 3, 0, -5), uniformCornerRadii(0), UIEdgeInsetsZero, CGSizeMake(100, 50));

  RCTAssertRectEqual(shadowPathBounds(shadowLayer), CGRectMake(7, 8, 90, 40));
}

- (void)testOutsetShadowWithZeroSpread
{
  CALayer *shadowLayer =
      RCTGetBoxShadowLayer(outsetShadow(2, 3, 0, 0), uniformCornerRadii(0), UIEdgeInsetsZero, CGSizeMake(100, 50));

  RCTAssertRectEqual(shadowPathBounds(shadowLayer), CGRectMake(2, 3, 100, 50));
}

- (void)testOutsetShadowWithPositiveSpread
{
  CALayer *shadowLayer =
      RCTGetBoxShadowLayer(outsetShadow(2, 3, 0, 5), uniformCornerRadii(0), UIEdgeInsetsZero, CGSizeMake(100, 50));

  RCTAssertRectEqual(shadowPathBounds(shadowLayer), CGRectMake(-3, -2, 110, 60));
}

- (void)testContinuousInsetRingIsABorderOnThePaddingBox
{
  CALayer *layer = RCTGetBoxShadowLayerWithCornerCurve(
      insetShadow(0, 0, 0, 4),
      uniformCornerRadii(24),
      UIEdgeInsetsMake(2, 2, 2, 2),
      CGSizeMake(100, 50),
      kCACornerCurveContinuous);

  XCTAssertTrue(layer.shadowPath == nil);
  XCTAssertNil(layer.mask);
  RCTAssertRectEqual(layer.frame, CGRectMake(2, 2, 96, 46));
  XCTAssertEqual(layer.cornerRadius, 22);
  XCTAssertEqualObjects(layer.cornerCurve, kCACornerCurveContinuous);
  XCTAssertEqual(layer.borderWidth, 4);
}

- (void)testContinuousOutsetRingIsABorderAroundTheView
{
  CALayer *layer = RCTGetBoxShadowLayerWithCornerCurve(
      outsetShadow(0, 0, 0, 4),
      uniformCornerRadii(24),
      UIEdgeInsetsZero,
      CGSizeMake(100, 50),
      kCACornerCurveContinuous);

  XCTAssertTrue(layer.shadowPath == nil);
  RCTAssertRectEqual(layer.frame, CGRectMake(-4, -4, 108, 58));
  // The inner edge of the border has radius 28 - 4, the view's own corner.
  XCTAssertEqual(layer.cornerRadius, 28);
  XCTAssertEqualObjects(layer.cornerCurve, kCACornerCurveContinuous);
  XCTAssertEqual(layer.borderWidth, 4);
}

- (void)testCircularRingKeepsTheShadowPath
{
  CALayer *inset = RCTGetBoxShadowLayerWithCornerCurve(
      insetShadow(0, 0, 0, 4), uniformCornerRadii(24), UIEdgeInsetsZero, CGSizeMake(100, 50), kCACornerCurveCircular);
  CALayer *outset = RCTGetBoxShadowLayerWithCornerCurve(
      outsetShadow(0, 0, 0, 4), uniformCornerRadii(24), UIEdgeInsetsZero, CGSizeMake(100, 50), kCACornerCurveCircular);

  XCTAssertTrue(inset.shadowPath != nil);
  XCTAssertEqual(inset.borderWidth, 0);
  XCTAssertTrue(outset.shadowPath != nil);
  XCTAssertEqual(outset.borderWidth, 0);
}

- (void)testContinuousShadowsThatAreNotSolidRingsKeepTheShadowPath
{
  const CGSize size = CGSizeMake(100, 50);
  NSArray<CALayer *> *layers = @[
    // blurred
    RCTGetBoxShadowLayerWithCornerCurve(
        insetShadow(0, 0, 8, 4), uniformCornerRadii(24), UIEdgeInsetsZero, size, kCACornerCurveContinuous),
    // offset
    RCTGetBoxShadowLayerWithCornerCurve(
        outsetShadow(0, 2, 0, 4), uniformCornerRadii(24), UIEdgeInsetsZero, size, kCACornerCurveContinuous),
    // no spread
    RCTGetBoxShadowLayerWithCornerCurve(
        insetShadow(0, 0, 0, 0), uniformCornerRadii(24), UIEdgeInsetsZero, size, kCACornerCurveContinuous),
    // radii that differ per corner: the view itself is drawn with circular arcs then
    RCTGetBoxShadowLayerWithCornerCurve(
        insetShadow(0, 0, 0, 4), {24, 24, 8, 8, 24, 24, 8, 8}, UIEdgeInsetsZero, size, kCACornerCurveContinuous),
    // border widths that differ per edge
    RCTGetBoxShadowLayerWithCornerCurve(
        insetShadow(0, 0, 0, 4), uniformCornerRadii(24), UIEdgeInsetsMake(1, 2, 1, 2), size, kCACornerCurveContinuous),
    // outset spread larger than the radius: the CSS shadow radius is no longer radius + spread
    RCTGetBoxShadowLayerWithCornerCurve(
        outsetShadow(0, 0, 0, 8), uniformCornerRadii(4), UIEdgeInsetsZero, size, kCACornerCurveContinuous),
    // square corners: CSS gives the outset shadow square corners too
    RCTGetBoxShadowLayerWithCornerCurve(
        outsetShadow(0, 0, 0, 8), uniformCornerRadii(0), UIEdgeInsetsZero, size, kCACornerCurveContinuous),
  ];

  for (CALayer *layer in layers) {
    XCTAssertTrue(layer.shadowPath != nil);
    XCTAssertEqual(layer.borderWidth, 0);
  }
}

@end
