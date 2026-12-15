/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTBoxShadow.h"

#import <React/RCTConversions.h>

#import <react/renderer/graphics/Color.h>

#import <math.h>

using namespace facebook::react;
// See https://drafts.csswg.org/css-backgrounds/#shadow-shape
static CGFloat adjustedCornerRadius(CGFloat cornerRadius, CGFloat spreadDistance)
{
  CGFloat adjustment = spreadDistance;
  (void)adjustment;
  if (cornerRadius < abs(spreadDistance)) {
    const CGFloat r = cornerRadius / (CGFloat)abs(spreadDistance);
    const CGFloat p = (CGFloat)pow(r - 1.0, 3.0);
    adjustment *= 1.0 + p;
  }

  return fmax(cornerRadius + adjustment, 0);
}

static RCTCornerRadii cornerRadiiForBoxShadow(RCTCornerRadii cornerRadii, CGFloat spreadDistance)
{
  return {
      adjustedCornerRadius(cornerRadii.topLeftHorizontal, spreadDistance),
      adjustedCornerRadius(cornerRadii.topLeftVertical, spreadDistance),
      adjustedCornerRadius(cornerRadii.topRightHorizontal, spreadDistance),
      adjustedCornerRadius(cornerRadii.topRightVertical, spreadDistance),
      adjustedCornerRadius(cornerRadii.bottomLeftHorizontal, spreadDistance),
      adjustedCornerRadius(cornerRadii.bottomLeftVertical, spreadDistance),
      adjustedCornerRadius(cornerRadii.bottomRightHorizontal, spreadDistance),
      adjustedCornerRadius(cornerRadii.bottomRightVertical, spreadDistance)};
}

static CGRect insetRect(CGRect rect, CGFloat left, CGFloat top, CGFloat right, CGFloat bottom)
{
  return CGRectMake(
      rect.origin.x + left, rect.origin.y + top, rect.size.width - right - left, rect.size.height - bottom - top);
}

static CGColorRef colorRefFromSharedColor(const SharedColor &color)
{
  CGColorRef colorRef = RCTUIColorFromSharedColor(color).CGColor;
  return (colorRef != nullptr) ? colorRef : [UIColor blackColor].CGColor;
}

static CALayer *initBoxShadowLayer(const BoxShadow &shadow, CGSize layerSize)
{
  CALayer *shadowLayer = [CALayer layer];
  shadowLayer.frame = CGRectMake(0, 0, layerSize.width, layerSize.height);
  shadowLayer.shadowColor = colorRefFromSharedColor(shadow.color);
  // Default is (0, -3) believe it or not
  shadowLayer.shadowOffset = CGSizeMake(0, 0);
  shadowLayer.shadowOpacity = 1;
  // Apple's blur is not quite what we want and seems to be a bit overbearing
  // with the radius. This is an eyeballed adjustment that has the blur looking
  // more like the web.
  shadowLayer.shadowRadius = shadow.blurRadius / 2;
  shadowLayer.contentsScale = [UIScreen mainScreen].scale;

  return shadowLayer;
}

static CALayer *RCTGetOutsetBoxShadowLayer(
    const facebook::react::BoxShadow &shadow,
    RCTCornerRadii cornerRadii,
    CGSize layerSize,
    RCTBorderPathFactory pathFactory)
{
  CALayer *shadowLayer = initBoxShadowLayer(shadow, layerSize);

  const RCTCornerInsets shadowRectCornerInsets =
      RCTGetCornerInsets(cornerRadiiForBoxShadow(cornerRadii, shadow.spreadDistance), UIEdgeInsetsZero);

  // A negative spread can shrink the shadow rect to zero but not past it: CGRectInset would return CGRectNull, which
  // ends up as NaN in CoreGraphics. Capping each inset at half the size keeps the rect centred on the layer.
  const CGRect bounds = shadowLayer.bounds;
  CGRect shadowRect = CGRectInset(
      bounds,
      fmin(-shadow.spreadDistance, bounds.size.width / 2),
      fmin(-shadow.spreadDistance, bounds.size.height / 2));
  shadowRect = CGRectOffset(shadowRect, shadow.offsetX, shadow.offsetY);
  const CGFloat inset = -shadow.spreadDistance;
  CGPathRef shadowRectPath = pathFactory
      ? pathFactory(shadowRect, cornerRadii, UIEdgeInsetsMake(inset, inset, inset, inset), NO)
      : RCTPathCreateWithRoundedRect(shadowRect, shadowRectCornerInsets, nil, NO);
  shadowLayer.shadowPath = shadowRectPath;

  CAShapeLayer *mask = [CAShapeLayer new];
  [mask setContentsScale:[UIScreen mainScreen].scale];
  CGMutablePathRef path = CGPathCreateMutable();
  CGPathRef layerPath = pathFactory
      ? pathFactory(shadowLayer.bounds, cornerRadii, UIEdgeInsetsZero, NO)
      : RCTPathCreateWithRoundedRect(shadowLayer.bounds, RCTGetCornerInsets(cornerRadii, UIEdgeInsetsZero), nil, NO);
  CGPathAddPath(path, NULL, layerPath);
  // A rounded mask would cut off the outer tips of square and concave shadows.
  CGPathRef paddedShadowRectPath = RCTPathCreateWithRoundedRect(
      CGRectInset(shadowRect, -2 * (shadow.blurRadius + 1), -2 * (shadow.blurRadius + 1)),
      pathFactory ? RCTCornerInsets{} : shadowRectCornerInsets,
      nil,
      NO);
  CGPathAddPath(path, NULL, paddedShadowRectPath);
  mask.fillRule = kCAFillRuleEvenOdd;
  mask.path = path;
  shadowLayer.mask = mask;

  CGPathRelease(path);
  CGPathRelease(shadowRectPath);
  CGPathRelease(layerPath);
  CGPathRelease(paddedShadowRectPath);

  return shadowLayer;
}

static CALayer *RCTGetInsetBoxShadowLayer(
    const facebook::react::BoxShadow &shadow,
    RCTCornerRadii cornerRadii,
    UIEdgeInsets edgeInsets,
    CGSize layerSize,
    RCTBorderPathFactory pathFactory)
{
  CALayer *shadowLayer = initBoxShadowLayer(shadow, layerSize);

  CGMutablePathRef path = CGPathCreateMutable();
  // This shadow is padded by the blur to make sure blur artifacts can be cast
  // if the clear region is right on the border of the layer
  CGRect shadowRect =
      insetRect(shadowLayer.bounds, edgeInsets.left, edgeInsets.top, edgeInsets.right, edgeInsets.bottom);
  if (CGRectIsNull(shadowRect)) {
    shadowRect = CGRectMake(0, 0, 0, 0);
  }
  CGPathRef shadowPath =
      RCTPathCreateWithRoundedRect(CGRectInset(shadowRect, -shadow.blurRadius, -shadow.blurRadius), {}, nil, NO);

  CGPathRef layerPath = pathFactory
      ? pathFactory(shadowRect, cornerRadii, edgeInsets, NO)
      : RCTPathCreateWithRoundedRect(shadowRect, RCTGetCornerInsets(cornerRadii, edgeInsets), nil, NO);
  CGPathAddPath(path, NULL, shadowPath);

  CGRect clearRegionRect = CGRectOffset(shadowRect, shadow.offsetX, shadow.offsetY);
  clearRegionRect = CGRectInset(clearRegionRect, shadow.spreadDistance, shadow.spreadDistance);
  if (CGRectIsNull(clearRegionRect)) {
    clearRegionRect = CGRectMake(0, 0, 0, 0);
  }
  const CGFloat spread = shadow.spreadDistance;
  CGPathRef clearRegionPath = pathFactory
      ? pathFactory(
            clearRegionRect,
            cornerRadii,
            UIEdgeInsetsMake(
                edgeInsets.top + spread,
                edgeInsets.left + spread,
                edgeInsets.bottom + spread,
                edgeInsets.right + spread),
            YES)
      : RCTPathCreateWithRoundedRect(
            clearRegionRect,
            RCTGetCornerInsets(cornerRadiiForBoxShadow(cornerRadii, -shadow.spreadDistance), edgeInsets),
            nil,
            YES);
  CGPathAddPath(path, NULL, clearRegionPath);

  shadowLayer.shadowPath = path;

  CAShapeLayer *mask = [CAShapeLayer new];
  mask.path = layerPath;
  shadowLayer.mask = mask;

  CGPathRelease(path);
  CGPathRelease(layerPath);
  CGPathRelease(shadowPath);
  CGPathRelease(clearRegionPath);

  return shadowLayer;
}

// The shadow paths above are built from circular arcs. A view with `borderCurve: 'continuous'` has its corners drawn
// by Core Animation (layer.cornerCurve), and no public API gives that curve as a path: UIBezierPath's rounded rect is
// close for small radii but changes shape once the radius passes about a third of the side. A solid ring, the shadow
// that is most often used as a border or a focus ring, is drawn as a layer border instead, which Core Animation gives
// the view's own corner curve.
static BOOL isUniform(RCTCornerRadii cornerRadii)
{
  const CGFloat r = cornerRadii.topLeftHorizontal;
  return cornerRadii.topLeftVertical == r && cornerRadii.topRightHorizontal == r && cornerRadii.topRightVertical == r &&
      cornerRadii.bottomLeftHorizontal == r && cornerRadii.bottomLeftVertical == r &&
      cornerRadii.bottomRightHorizontal == r && cornerRadii.bottomRightVertical == r;
}

static BOOL isUniform(UIEdgeInsets edgeInsets)
{
  return edgeInsets.top == edgeInsets.left && edgeInsets.bottom == edgeInsets.left &&
      edgeInsets.right == edgeInsets.left;
}

// A ring is a solid band: no blur, no offset, a positive spread.
static BOOL isSolidRing(const facebook::react::BoxShadow &shadow)
{
  return shadow.blurRadius == 0 && shadow.offsetX == 0 && shadow.offsetY == 0 && shadow.spreadDistance > 0;
}

static CALayer *createRingLayer(CGRect frame, CGFloat cornerRadius, CGFloat width, const SharedColor &color)
{
  CALayer *ringLayer = [CALayer layer];
  ringLayer.frame = frame;
  ringLayer.cornerRadius = cornerRadius;
  ringLayer.cornerCurve = kCACornerCurveContinuous;
  ringLayer.borderWidth = width;
  ringLayer.borderColor = colorRefFromSharedColor(color);
  ringLayer.contentsScale = [UIScreen mainScreen].scale;
  return ringLayer;
}

// Inset ring: a border on the padding box. Its inner edge has radius (padding radius - spread), clamped at 0, which
// is the clear region's radius from cornerRadiiForBoxShadow for every radius (below the spread the CSS formula is
// negative and clamps to 0 too).
static CALayer *RCTGetContinuousInsetRingLayer(
    const facebook::react::BoxShadow &shadow,
    RCTCornerRadii cornerRadii,
    UIEdgeInsets edgeInsets,
    CGSize layerSize)
{
  CGRect paddingRect = insetRect(
      CGRectMake(0, 0, layerSize.width, layerSize.height),
      edgeInsets.left,
      edgeInsets.top,
      edgeInsets.right,
      edgeInsets.bottom);
  if (CGRectIsNull(paddingRect)) {
    paddingRect = CGRectZero;
  }
  return createRingLayer(
      paddingRect, fmax(cornerRadii.topLeftHorizontal - edgeInsets.left, 0), shadow.spreadDistance, shadow.color);
}

// Outset ring: a border around the border box, spread wide. Its inner edge (radius + spread - spread) is the view's
// own corner, so the ring covers exactly the area outside the view, as the masked shadow does. That holds while the
// radius is at least the spread: below it, cornerRadiiForBoxShadow gives the shadow a smaller radius than
// radius + spread (0 for square corners, which have no curve to follow anyway).
static BOOL isContinuousOutsetRingSupported(const facebook::react::BoxShadow &shadow, RCTCornerRadii cornerRadii)
{
  return cornerRadii.topLeftHorizontal >= shadow.spreadDistance;
}

static CALayer *
RCTGetContinuousOutsetRingLayer(const facebook::react::BoxShadow &shadow, RCTCornerRadii cornerRadii, CGSize layerSize)
{
  const CGFloat spread = shadow.spreadDistance;
  return createRingLayer(
      CGRectInset(CGRectMake(0, 0, layerSize.width, layerSize.height), -spread, -spread),
      cornerRadii.topLeftHorizontal + spread,
      spread,
      shadow.color);
}

CALayer *RCTGetBoxShadowLayer(
    const facebook::react::BoxShadow &shadow,
    RCTCornerRadii cornerRadii,
    UIEdgeInsets edgeInsets,
    CGSize layerSize)
{
  return RCTGetBoxShadowLayerWithCornerCurve(shadow, cornerRadii, edgeInsets, layerSize, kCACornerCurveCircular);
}

CALayer *RCTGetBoxShadowLayerWithCornerCurve(
    const facebook::react::BoxShadow &shadow,
    RCTCornerRadii cornerRadii,
    UIEdgeInsets edgeInsets,
    CGSize layerSize,
    CALayerCornerCurve cornerCurve)
{
  const BOOL continuousRing =
      [cornerCurve isEqualToString:kCACornerCurveContinuous] && isSolidRing(shadow) && isUniform(cornerRadii);
  if (shadow.inset) {
    if (continuousRing && isUniform(edgeInsets)) {
      return RCTGetContinuousInsetRingLayer(shadow, cornerRadii, edgeInsets, layerSize);
    }
    return RCTGetInsetBoxShadowLayer(shadow, cornerRadii, edgeInsets, layerSize, nil);
  } else {
    if (continuousRing && isContinuousOutsetRingSupported(shadow, cornerRadii)) {
      return RCTGetContinuousOutsetRingLayer(shadow, cornerRadii, layerSize);
    }
    return RCTGetOutsetBoxShadowLayer(shadow, cornerRadii, layerSize, nil);
  }
}

CALayer *RCTGetBoxShadowLayerWithPath(
    const facebook::react::BoxShadow &shadow,
    RCTCornerRadii cornerRadii,
    UIEdgeInsets edgeInsets,
    CGSize layerSize,
    RCTBorderPathFactory pathFactory)
{
  return shadow.inset ? RCTGetInsetBoxShadowLayer(shadow, cornerRadii, edgeInsets, layerSize, pathFactory)
                      : RCTGetOutsetBoxShadowLayer(shadow, cornerRadii, layerSize, pathFactory);
}
