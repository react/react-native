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

// An outset shadow layer without its mask. `drawRect` is set to the rect the shadow can draw into: its shadow rect,
// padded by the blur.
static CALayer *RCTCreateUnmaskedOutsetBoxShadowLayer(
    const facebook::react::BoxShadow &shadow,
    RCTCornerRadii cornerRadii,
    CGSize layerSize,
    CGRect *drawRect)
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
  CGPathRef shadowRectPath = RCTPathCreateWithRoundedRect(shadowRect, shadowRectCornerInsets, nil, NO);
  shadowLayer.shadowPath = shadowRectPath;
  CGPathRelease(shadowRectPath);

  *drawRect = CGRectInset(shadowRect, -2 * (shadow.blurRadius + 1), -2 * (shadow.blurRadius + 1));
  return shadowLayer;
}

// Masks `layer` to `outerPath` outside the view's own rounded box, where CSS draws outset shadows.
static void RCTMaskToOutsideOfView(CALayer *layer, RCTCornerRadii cornerRadii, CGPathRef outerPath)
{
  CAShapeLayer *mask = [CAShapeLayer new];
  [mask setContentsScale:[UIScreen mainScreen].scale];
  CGMutablePathRef path = CGPathCreateMutable();
  CGPathRef layerPath =
      RCTPathCreateWithRoundedRect(layer.bounds, RCTGetCornerInsets(cornerRadii, UIEdgeInsetsZero), nil, NO);
  CGPathAddPath(path, NULL, layerPath);
  CGPathAddPath(path, NULL, outerPath);
  mask.fillRule = kCAFillRuleEvenOdd;
  mask.path = path;
  layer.mask = mask;
  CGPathRelease(path);
  CGPathRelease(layerPath);
}

static CALayer *
RCTGetOutsetBoxShadowLayer(const facebook::react::BoxShadow &shadow, RCTCornerRadii cornerRadii, CGSize layerSize)
{
  CGRect drawRect;
  CALayer *shadowLayer = RCTCreateUnmaskedOutsetBoxShadowLayer(shadow, cornerRadii, layerSize, &drawRect);
  CGPathRef drawPath = RCTPathCreateWithRoundedRect(
      drawRect,
      RCTGetCornerInsets(cornerRadiiForBoxShadow(cornerRadii, shadow.spreadDistance), UIEdgeInsetsZero),
      nil,
      NO);
  RCTMaskToOutsideOfView(shadowLayer, cornerRadii, drawPath);
  CGPathRelease(drawPath);
  return shadowLayer;
}

// Rounding from clamping oversized radii (borderRadius: 9999 on a pill) can leave the radius a hair above half the
// side.
static const CGFloat kRoundedBoundsRadiusTolerance = 0.01;

// A layer's rounded bounds can stand in for the inset shadow's mask when the mask is a rounded rect Core Animation
// draws the same way: one circular radius on every corner, on a padding box that is not empty. The radius must also be
// at most half the shorter side, since past that RCTPathCreateWithRoundedRect and Core Animation shrink it
// differently. Views never get there (their radii are scaled to fit the box), but direct callers can.
static BOOL canClipToRoundedBounds(CGRect paddingRect, RCTCornerInsets cornerInsets)
{
  const CGSize radius = cornerInsets.topLeft;
  return paddingRect.size.width > 0 && paddingRect.size.height > 0 && radius.width == radius.height &&
      CGSizeEqualToSize(cornerInsets.topRight, radius) && CGSizeEqualToSize(cornerInsets.bottomLeft, radius) &&
      CGSizeEqualToSize(cornerInsets.bottomRight, radius) &&
      2 * radius.width <= fmin(paddingRect.size.width, paddingRect.size.height) + kRoundedBoundsRadiusTolerance;
}

static CALayer *RCTGetInsetBoxShadowLayer(
    const facebook::react::BoxShadow &shadow,
    RCTCornerRadii cornerRadii,
    UIEdgeInsets edgeInsets,
    CGSize layerSize)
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

  CGPathAddPath(path, NULL, shadowPath);

  CGRect clearRegionRect = CGRectOffset(shadowRect, shadow.offsetX, shadow.offsetY);
  clearRegionRect = CGRectInset(clearRegionRect, shadow.spreadDistance, shadow.spreadDistance);
  if (CGRectIsNull(clearRegionRect)) {
    clearRegionRect = CGRectMake(0, 0, 0, 0);
  }
  CGPathRef clearRegionPath = RCTPathCreateWithRoundedRect(
      clearRegionRect,
      RCTGetCornerInsets(cornerRadiiForBoxShadow(cornerRadii, -shadow.spreadDistance), edgeInsets),
      nil,
      YES);
  CGPathAddPath(path, NULL, clearRegionPath);

  const RCTCornerInsets paddingCornerInsets = RCTGetCornerInsets(cornerRadii, edgeInsets);
  if (canClipToRoundedBounds(shadowRect, paddingCornerInsets)) {
    // Clipping the layer to its own rounded bounds cuts the shadow to the same shape as the mask below, but Core
    // Animation draws it in place: a mask costs an offscreen render pass per shadow on every frame.
    // Giving the bounds the padding box's origin keeps the layer in the View's coordinates, so the path stays as is.
    shadowLayer.frame = shadowRect;
    shadowLayer.bounds = shadowRect;
    shadowLayer.shadowPath = path;
    shadowLayer.cornerRadius =
        fmin(paddingCornerInsets.topLeft.width, fmin(shadowRect.size.width, shadowRect.size.height) / 2);
    // The mask path has circular arcs. Set the curve explicitly rather than relying on the layer's default.
    shadowLayer.cornerCurve = kCACornerCurveCircular;
    shadowLayer.masksToBounds = YES;
  } else {
    shadowLayer.shadowPath = path;

    CGPathRef layerPath = RCTPathCreateWithRoundedRect(shadowRect, paddingCornerInsets, nil, NO);
    CAShapeLayer *mask = [CAShapeLayer new];
    mask.path = layerPath;
    shadowLayer.mask = mask;
    CGPathRelease(layerPath);
  }

  CGPathRelease(path);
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

// A solid ring on a view with continuous corners is drawn as a border, see RCTGetBoxShadowLayerWithCornerCurve.
static BOOL
isContinuousRing(const facebook::react::BoxShadow &shadow, RCTCornerRadii cornerRadii, CALayerCornerCurve cornerCurve)
{
  return [cornerCurve isEqualToString:kCACornerCurveContinuous] && isSolidRing(shadow) && isUniform(cornerRadii);
}

// An outset shadow drawn as a continuous ring, without a mask.
static BOOL isContinuousOutsetRing(
    const facebook::react::BoxShadow &shadow,
    RCTCornerRadii cornerRadii,
    CALayerCornerCurve cornerCurve)
{
  return !shadow.inset && isContinuousRing(shadow, cornerRadii, cornerCurve) &&
      isContinuousOutsetRingSupported(shadow, cornerRadii);
}

// Two or more outset shadows, each drawn with a mask, can share one mask.
static BOOL canShareOneMask(
    const std::vector<facebook::react::BoxShadow> &shadows,
    RCTCornerRadii cornerRadii,
    CALayerCornerCurve cornerCurve)
{
  if (shadows.size() < 2) {
    return NO;
  }
  for (const auto &shadow : shadows) {
    if (shadow.inset || isContinuousOutsetRing(shadow, cornerRadii, cornerCurve)) {
      return NO;
    }
  }
  return YES;
}

static CALayer *RCTGetOutsetBoxShadowsLayer(
    const std::vector<facebook::react::BoxShadow> &shadows,
    RCTCornerRadii cornerRadii,
    CGSize layerSize)
{
  // Core Animation renders each masked layer in its own offscreen pass, on every frame. All outset shadows are
  // masked by the same rounded box of the view, so they share one mask, on a layer that holds them all.
  CALayer *shadowsLayer = [CALayer layer];
  shadowsLayer.frame = CGRectMake(0, 0, layerSize.width, layerSize.height);
  CGRect drawRect = CGRectNull;
  // The first shadow is painted on top.
  for (auto it = shadows.rbegin(); it != shadows.rend(); ++it) {
    CGRect shadowDrawRect;
    [shadowsLayer addSublayer:RCTCreateUnmaskedOutsetBoxShadowLayer(*it, cornerRadii, layerSize, &shadowDrawRect)];
    drawRect = CGRectUnion(drawRect, shadowDrawRect);
  }
  // Each shadow is transparent beyond its own padded rect, so the rect around all of them can stand in for theirs.
  CGPathRef drawPath = CGPathCreateWithRect(drawRect, NULL);
  RCTMaskToOutsideOfView(shadowsLayer, cornerRadii, drawPath);
  CGPathRelease(drawPath);
  return shadowsLayer;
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
  if (shadow.inset) {
    if (isContinuousRing(shadow, cornerRadii, cornerCurve) && isUniform(edgeInsets)) {
      return RCTGetContinuousInsetRingLayer(shadow, cornerRadii, edgeInsets, layerSize);
    }
    return RCTGetInsetBoxShadowLayer(shadow, cornerRadii, edgeInsets, layerSize);
  } else {
    if (isContinuousOutsetRing(shadow, cornerRadii, cornerCurve)) {
      return RCTGetContinuousOutsetRingLayer(shadow, cornerRadii, layerSize);
    }
    return RCTGetOutsetBoxShadowLayer(shadow, cornerRadii, layerSize);
  }
}

NSArray<CALayer *> *RCTGetBoxShadowLayers(
    const std::vector<facebook::react::BoxShadow> &shadows,
    RCTCornerRadii cornerRadii,
    UIEdgeInsets edgeInsets,
    CGSize layerSize,
    CALayerCornerCurve cornerCurve)
{
  if (canShareOneMask(shadows, cornerRadii, cornerCurve)) {
    return @[ RCTGetOutsetBoxShadowsLayer(shadows, cornerRadii, layerSize) ];
  }
  NSMutableArray<CALayer *> *layers = [NSMutableArray arrayWithCapacity:shadows.size()];
  // The first shadow is painted on top.
  for (auto it = shadows.rbegin(); it != shadows.rend(); ++it) {
    [layers addObject:RCTGetBoxShadowLayerWithCornerCurve(*it, cornerRadii, edgeInsets, layerSize, cornerCurve)];
  }
  return layers;
}
