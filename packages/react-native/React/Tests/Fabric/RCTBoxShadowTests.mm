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

- (void)testInsetShadowWithUniformCircularCornersClipsToThePaddingBox
{
  CALayer *layer = RCTGetBoxShadowLayer(
      insetShadow(0, 2, 8, 0), uniformCornerRadii(10), UIEdgeInsetsMake(3, 3, 3, 3), CGSizeMake(100, 50));

  XCTAssertNil(layer.mask);
  XCTAssertTrue(layer.masksToBounds);
  RCTAssertRectEqual(layer.frame, CGRectMake(3, 3, 94, 44));
  // The padding box corner: the border radius minus the border width.
  XCTAssertEqual(layer.cornerRadius, 7);
  XCTAssertEqualObjects(layer.cornerCurve, kCACornerCurveCircular);
  // The bounds keep the View's coordinates, so the shadow path is the masked one: the padding box grown by the blur.
  RCTAssertRectEqual(layer.bounds, CGRectMake(3, 3, 94, 44));
  RCTAssertRectEqual(shadowPathBounds(layer), CGRectMake(-5, -5, 110, 60));
}

- (void)testInsetShadowWithSquareCornersClipsToThePaddingBox
{
  CALayer *layer =
      RCTGetBoxShadowLayer(insetShadow(4, 4, 0, 0), uniformCornerRadii(0), UIEdgeInsetsZero, CGSizeMake(100, 50));

  XCTAssertNil(layer.mask);
  XCTAssertTrue(layer.masksToBounds);
  RCTAssertRectEqual(layer.frame, CGRectMake(0, 0, 100, 50));
  XCTAssertEqual(layer.cornerRadius, 0);
}

- (void)testInsetShadowWithBorderWiderThanTheRadiusClipsToSquareCorners
{
  CALayer *layer = RCTGetBoxShadowLayer(
      insetShadow(0, 0, 4, 0), uniformCornerRadii(2), UIEdgeInsetsMake(5, 5, 5, 5), CGSizeMake(100, 50));

  XCTAssertNil(layer.mask);
  RCTAssertRectEqual(layer.frame, CGRectMake(5, 5, 90, 40));
  XCTAssertEqual(layer.cornerRadius, 0);
}

- (void)testInsetShadowOnAPillClipsToThePaddingBox
{
  // A radius of half the height is the largest that both the mask path and Core Animation draw as given.
  CALayer *layer =
      RCTGetBoxShadowLayer(insetShadow(0, 2, 6, 0), uniformCornerRadii(25), UIEdgeInsetsZero, CGSizeMake(100, 50));

  XCTAssertNil(layer.mask);
  XCTAssertEqual(layer.cornerRadius, 25);
}

- (void)testInsetShadowOnAPillWithARadiusJustPastHalfTheHeightClipsToThePaddingBox
{
  // Scaling borderRadius: 9999 down to fit can land a float rounding error above half the height.
  CALayer *layer = RCTGetBoxShadowLayer(
      insetShadow(0, 2, 6, 0), uniformCornerRadii(25.000002), UIEdgeInsetsZero, CGSizeMake(100, 50));

  XCTAssertNil(layer.mask);
  XCTAssertEqual(layer.cornerRadius, 25);
}

- (void)testInsetShadowWithAFractionalBorderClipsToThePaddingBox
{
  CALayer *layer = RCTGetBoxShadowLayer(
      insetShadow(0, 2, 8, 0), uniformCornerRadii(10), UIEdgeInsetsMake(0.5, 0.5, 0.5, 0.5), CGSizeMake(100, 50));

  XCTAssertNil(layer.mask);
  RCTAssertRectEqual(layer.frame, CGRectMake(0.5, 0.5, 99, 49));
  XCTAssertEqual(layer.cornerRadius, 9.5);
}

- (void)testInsetShadowWithOneBorderOnSquareCornersClipsToThePaddingBox
{
  CALayer *layer = RCTGetBoxShadowLayer(
      insetShadow(0, 2, 8, 0), uniformCornerRadii(0), UIEdgeInsetsMake(0, 2, 0, 0), CGSizeMake(100, 50));

  XCTAssertNil(layer.mask);
  RCTAssertRectEqual(layer.frame, CGRectMake(2, 0, 98, 50));
  XCTAssertEqual(layer.cornerRadius, 0);
}

- (void)testClippedInsetShadowPathKeepsTheClearRegion
{
  // Padding box (3, 3, 94, 44). The clear region is moved by the offset (4, 6) and shrunk by the spread 5, so it is
  // (12, 14, 84, 34), past the padding box at the bottom.
  CALayer *layer = RCTGetBoxShadowLayer(
      insetShadow(4, 6, 0, 5), uniformCornerRadii(0), UIEdgeInsetsMake(3, 3, 3, 3), CGSizeMake(100, 50));

  XCTAssertNil(layer.mask);
  CGPathRef path = layer.shadowPath;
  // Inside the clear region: no shadow.
  XCTAssertFalse(CGPathContainsPoint(path, NULL, CGPointMake(13, 15), NO));
  XCTAssertFalse(CGPathContainsPoint(path, NULL, CGPointMake(95, 43), NO));
  // Between the padding box edge and the clear region: shadow.
  XCTAssertTrue(CGPathContainsPoint(path, NULL, CGPointMake(11, 33), NO));
  XCTAssertTrue(CGPathContainsPoint(path, NULL, CGPointMake(53, 13), NO));
  XCTAssertTrue(CGPathContainsPoint(path, NULL, CGPointMake(96.5, 33), NO));
}

- (void)testClippedInsetShadowWithABorderAndASpreadHasRoundedClearRegionCorners
{
  // Radius 16 and border 3: the clip has radius 13. The spread 4 shrinks the clear region to (7, 7, 86, 36), with the
  // CSS spread radius 16 - 4 = 12, less the border: 9.
  CALayer *layer = RCTGetBoxShadowLayer(
      insetShadow(0, 0, 0, 4), uniformCornerRadii(16), UIEdgeInsetsMake(3, 3, 3, 3), CGSizeMake(100, 50));

  XCTAssertNil(layer.mask);
  RCTAssertRectEqual(layer.frame, CGRectMake(3, 3, 94, 44));
  XCTAssertEqual(layer.cornerRadius, 13);
  CGPathRef path = layer.shadowPath;
  // The middle of the clear region, and a point inside its rounded corner: no shadow.
  XCTAssertFalse(CGPathContainsPoint(path, NULL, CGPointMake(50, 25), NO));
  XCTAssertFalse(CGPathContainsPoint(path, NULL, CGPointMake(12, 12), NO));
  // Just inside the clear region's bounding box but outside its rounded corner: shadow.
  XCTAssertTrue(CGPathContainsPoint(path, NULL, CGPointMake(8, 8), NO));
  // The band between the padding box and the clear region: shadow.
  XCTAssertTrue(CGPathContainsPoint(path, NULL, CGPointMake(5, 25), NO));
}

- (void)testInsetShadowsThatCoreAnimationCannotClipKeepTheMask
{
  const CGSize size = CGSizeMake(100, 50);
  NSArray<CALayer *> *layers = @[
    // radii that differ per corner
    RCTGetBoxShadowLayer(insetShadow(0, 2, 8, 0), {24, 24, 8, 8, 24, 24, 8, 8}, UIEdgeInsetsZero, size),
    // elliptical corners
    RCTGetBoxShadowLayer(insetShadow(0, 2, 8, 0), {12, 6, 12, 6, 12, 6, 12, 6}, UIEdgeInsetsZero, size),
    // border widths that differ per edge make the inner corners elliptical
    RCTGetBoxShadowLayer(insetShadow(0, 2, 8, 0), uniformCornerRadii(10), UIEdgeInsetsMake(2, 4, 2, 4), size),
    // a radius larger than half the side: the mask path and Core Animation shrink it differently
    RCTGetBoxShadowLayer(insetShadow(0, 2, 8, 0), uniformCornerRadii(30), UIEdgeInsetsZero, size),
    // borders that fill the view leave no padding box
    RCTGetBoxShadowLayer(insetShadow(0, 2, 8, 0), uniformCornerRadii(0), UIEdgeInsetsMake(25, 0, 25, 0), size),
    // borders wider than the view give the padding box a negative size
    RCTGetBoxShadowLayer(insetShadow(0, 2, 8, 0), uniformCornerRadii(0), UIEdgeInsetsMake(30, 60, 30, 60), size),
  ];

  for (CALayer *layer in layers) {
    XCTAssertNotNil(layer.mask);
    XCTAssertFalse(layer.masksToBounds);
    RCTAssertRectEqual(layer.frame, CGRectMake(0, 0, 100, 50));
  }
}

- (void)testOutsetShadowKeepsTheMask
{
  CALayer *layer =
      RCTGetBoxShadowLayer(outsetShadow(0, 2, 8, 0), uniformCornerRadii(10), UIEdgeInsetsZero, CGSizeMake(100, 50));

  XCTAssertNotNil(layer.mask);
  XCTAssertFalse(layer.masksToBounds);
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

- (void)testOutsetShadowsShareOneMask
{
  const std::vector<BoxShadow> shadows = {outsetShadow(0, 10, 15, -3), outsetShadow(0, 4, 6, -4)};

  NSArray<CALayer *> *layers = RCTGetBoxShadowLayers(
      shadows, uniformCornerRadii(12), UIEdgeInsetsZero, CGSizeMake(100, 50), kCACornerCurveCircular);

  XCTAssertEqual(layers.count, 1u);
  CALayer *layer = layers.firstObject;
  XCTAssertNotNil(layer.mask);
  RCTAssertRectEqual(layer.frame, CGRectMake(0, 0, 100, 50));
  XCTAssertEqual(layer.sublayers.count, 2u);
  for (CALayer *shadowLayer in layer.sublayers) {
    XCTAssertNil(shadowLayer.mask);
    XCTAssertTrue(shadowLayer.shadowPath != nil);
  }
  // The first shadow is painted on top, so it is the last sublayer.
  const CGRect top = shadowPathBounds(layer.sublayers.lastObject);
  const CGRect bottom = shadowPathBounds(layer.sublayers.firstObject);
  XCTAssertEqualWithAccuracy(top.origin.y, 13, 0.001);
  XCTAssertEqualWithAccuracy(top.size.width, 94, 0.001);
  XCTAssertEqualWithAccuracy(bottom.origin.y, 8, 0.001);
  XCTAssertEqualWithAccuracy(bottom.size.width, 92, 0.001);

  // The mask covers the shadows outside the view, and not the view itself.
  CGPathRef maskPath = ((CAShapeLayer *)layer.mask).path;
  XCTAssertTrue(CGPathContainsPoint(maskPath, nil, CGPointMake(50, 70), YES));
  XCTAssertFalse(CGPathContainsPoint(maskPath, nil, CGPointMake(50, 25), YES));
  // Outside the view's rounded corner, but inside its bounds.
  XCTAssertTrue(CGPathContainsPoint(maskPath, nil, CGPointMake(1, 1), YES));
}

- (void)testShadowsThatCannotShareOneMaskKeepALayerEach
{
  const CGSize size = CGSizeMake(100, 50);
  // A single shadow.
  XCTAssertEqual(
      RCTGetBoxShadowLayers(
          {outsetShadow(0, 2, 8, 0)}, uniformCornerRadii(12), UIEdgeInsetsZero, size, kCACornerCurveCircular)
          .count,
      1u);
  XCTAssertNotNil(
      RCTGetBoxShadowLayers(
          {outsetShadow(0, 2, 8, 0)}, uniformCornerRadii(12), UIEdgeInsetsZero, size, kCACornerCurveCircular)
          .firstObject.mask);
  // An inset shadow is drawn inside the view.
  XCTAssertEqual(
      RCTGetBoxShadowLayers(
          {outsetShadow(0, 2, 8, 0), insetShadow(0, 2, 8, 0)},
          uniformCornerRadii(12),
          UIEdgeInsetsZero,
          size,
          kCACornerCurveCircular)
          .count,
      2u);
  // A continuous ring is a border, without a mask.
  XCTAssertEqual(
      RCTGetBoxShadowLayers(
          {outsetShadow(0, 2, 8, 0), outsetShadow(0, 0, 0, 4)},
          uniformCornerRadii(24),
          UIEdgeInsetsZero,
          size,
          kCACornerCurveContinuous)
          .count,
      2u);
  // The same ring with circular corners is a masked shadow.
  XCTAssertEqual(
      RCTGetBoxShadowLayers(
          {outsetShadow(0, 2, 8, 0), outsetShadow(0, 0, 0, 4)},
          uniformCornerRadii(24),
          UIEdgeInsetsZero,
          size,
          kCACornerCurveCircular)
          .count,
      1u);
}

- (void)testSharedMaskCoversEveryShadow
{
  NSArray<CALayer *> *layers = RCTGetBoxShadowLayers(
      {outsetShadow(-40, 0, 0, 0), outsetShadow(40, 0, 0, 0)},
      uniformCornerRadii(12),
      UIEdgeInsetsZero,
      CGSizeMake(100, 50),
      kCACornerCurveCircular);

  CGPathRef maskPath = ((CAShapeLayer *)layers.firstObject.mask).path;
  XCTAssertTrue(CGPathContainsPoint(maskPath, nil, CGPointMake(-20, 25), YES));
  XCTAssertTrue(CGPathContainsPoint(maskPath, nil, CGPointMake(120, 25), YES));
}

- (void)testSeparateLayersKeepThePaintOrder
{
  NSArray<CALayer *> *layers = RCTGetBoxShadowLayers(
      {outsetShadow(0, 2, 8, 0), outsetShadow(0, 0, 0, 4)},
      uniformCornerRadii(24),
      UIEdgeInsetsZero,
      CGSizeMake(100, 50),
      kCACornerCurveContinuous);

  // The first shadow is painted on top, so the ring comes first.
  XCTAssertEqual(layers.firstObject.borderWidth, 4);
  XCTAssertNotNil(layers.lastObject.mask);
}

@end
