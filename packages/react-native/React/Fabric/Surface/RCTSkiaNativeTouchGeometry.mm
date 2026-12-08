/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTSkiaNativeTouchGeometry.h"

#import <QuartzCore/QuartzCore.h>

#include <cmath>

@implementation RCTSkiaNativeTouchGeometry {
  simd_double3x3 _localToRoot;
  CGPoint _scenePosition;
  CGPoint _inputPosition;
  CATransform3D _sceneTransform;
  CATransform3D _inputTransform;
  BOOL _adjusted;
}

- (instancetype)initWithView:(UIView *)view localToRoot:(simd_double3x3)localToRoot
{
  if ((self = [super init])) {
    _view = view;
    _localToRoot = localToRoot;
  }
  return self;
}

- (void)getEffectiveRestoredPosition:(CGPoint *)position transform:(CATransform3D *)transform
{
  CALayer *layer = _view.layer;
  *position = _adjusted && CGPointEqualToPoint(layer.position, _inputPosition) ? _scenePosition : layer.position;
  *transform = _adjusted && CATransform3DEqualToTransform(layer.transform, _inputTransform)
      ? _sceneTransform : layer.transform;
}

- (void)restore
{
  if (!_adjusted)
    return;
  CALayer *layer = _view.layer;
  [CATransaction begin];
  [CATransaction setDisableActions:YES];
  if (CGPointEqualToPoint(layer.position, _inputPosition))
    layer.position = _scenePosition;
  if (CATransform3DEqualToTransform(layer.transform, _inputTransform))
    layer.transform = _sceneTransform;
  [layer removeAnimationForKey:@"RCTSkiaInputPosition"];
  [layer removeAnimationForKey:@"RCTSkiaInputTransform"];
  [CATransaction commit];
  _adjusted = NO;
}

static void displayValue(CALayer *layer, NSString *keyPath, NSString *key, NSValue *value)
{
  CABasicAnimation *visual = [CABasicAnimation animationWithKeyPath:keyPath];
  visual.fromValue = value;
  visual.toValue = value;
  visual.duration = 1;
  visual.fillMode = kCAFillModeForwards;
  visual.removedOnCompletion = NO;
  [layer addAnimation:visual forKey:key];
}

// A layer's position lies on a plane at zPosition in the parent. Convert
// through the whole ancestor chain before projecting that plane to 2D.
static simd_double3x3 positionPlane(CALayer *layer, CALayer *root)
{
  CATransform3D t = CATransform3DMakeTranslation(0, 0, layer.zPosition);
  for (CALayer *parent = layer.superlayer; parent; parent = parent.superlayer) {
    CGRect bounds = parent.bounds;
    double x = bounds.origin.x + parent.anchorPoint.x * bounds.size.width;
    double y = bounds.origin.y + parent.anchorPoint.y * bounds.size.height;
    t = CATransform3DConcat(t, CATransform3DMakeTranslation(-x, -y, -parent.anchorPointZ));
    t = CATransform3DConcat(t, parent.sublayerTransform);
    if (parent == root) {
      t = CATransform3DConcat(t, CATransform3DMakeTranslation(x, y, parent.anchorPointZ));
      break;
    }
    if (![parent isKindOfClass:[CATransformLayer class]]) {
      CATransform3D flatten = CATransform3DIdentity;
      flatten.m33 = 0;
      t = CATransform3DConcat(t, flatten);
    }
    t = CATransform3DConcat(t, parent.transform);
    t = CATransform3DConcat(t, CATransform3DMakeTranslation(parent.position.x, parent.position.y, parent.zPosition));
  }
  return simd_matrix(
      simd_make_double3(t.m11, t.m12, t.m14),
      simd_make_double3(t.m21, t.m22, t.m24),
      simd_make_double3(t.m41, t.m42, t.m44));
}

// Express the captured plane relative to the current layer anchor.
// CALayer applies its transform around the anchor, then adds position.
static BOOL
trackingGeometry(UIView *view, UIView *root, simd_double3x3 localToRoot, CGPoint *position, CATransform3D *transform)
{
  UIView *parent = view.superview;
  CGRect bounds = view.bounds;
  double width = CGRectGetWidth(bounds), height = CGRectGetHeight(bounds);
  if (width <= 0 || height <= 0)
    return NO;
  CALayer *layer = view.layer;
  const auto plane = positionPlane(layer, root.layer);
  if (simd_determinant(plane) == 0)
    return NO;
  const auto localToParent = simd_mul(simd_inverse(plane), localToRoot);
  simd_double2 movement[4];
  for (int i = 0; i < 4; ++i) {
    double x = (i & 1) ? width : 0, y = (i & 2) ? height : 0;
    simd_double3 mapped = simd_mul(localToParent, simd_make_double3(x, y, 1));
    if (!std::isfinite(mapped.z) || mapped.z == 0)
      return NO;
    CGPoint point = CGPointMake(mapped.x / mapped.z, mapped.y / mapped.z);
    if (!std::isfinite(point.x) || !std::isfinite(point.y))
      return NO;
    CGPoint current = [view convertPoint:CGPointMake(bounds.origin.x + x, bounds.origin.y + y) toView:parent];
    movement[i] = simd_make_double2(point.x, point.y) - simd_make_double2(current.x, current.y);
  }
  // Preserve the control's native depth transform when only its position changed.
  if (CATransform3DIsIdentity(parent.layer.sublayerTransform) && simd_length(movement[1] - movement[0]) < 0.001 &&
      simd_length(movement[2] - movement[0]) < 0.001 && simd_length(movement[3] - movement[0]) < 0.001) {
    *position = CGPointMake(layer.position.x + movement[0].x, layer.position.y + movement[0].y);
    *transform = layer.transform;
    return YES;
  }
  const auto origin = localToParent.columns[2].xy;
  const auto columnX = localToParent.columns[0].xy;
  const auto columnY = localToParent.columns[1].xy;
  const auto denominator = simd_make_double2(localToParent.columns[0].z, localToParent.columns[1].z);
  const auto anchor = simd_make_double2(layer.anchorPoint.x * width, layer.anchorPoint.y * height);
  const double w = localToParent.columns[2].z + simd_dot(denominator, anchor);
  if (!std::isfinite(w) || w == 0)
    return NO;
  const auto center = (origin + columnX * anchor.x + columnY * anchor.y) / w;
  const auto x = (columnX - center * denominator.x) / w;
  const auto y = (columnY - center * denominator.y) / w;
  *position = CGPointMake(center.x, center.y);
  *transform = CATransform3DIdentity;
  // Keep the projected plane at zPosition even for a control with a depth anchor.
  transform->m43 = layer.anchorPointZ;
  transform->m11 = x.x;
  transform->m12 = x.y;
  transform->m14 = denominator.x / w;
  transform->m21 = y.x;
  transform->m22 = y.y;
  transform->m24 = denominator.y / w;
  return YES;
}

- (void)applyInRoot:(UIView *)root
{
  UIView *view = _view;
  if (!view || ![view isDescendantOfView:root] || !view.superview)
    return;
  CALayer *layer = view.layer;
  if (_adjusted && CGPointEqualToPoint(layer.position, _inputPosition) &&
      CATransform3DEqualToTransform(layer.transform, _inputTransform)) {
    // Scrolling an ancestor changes the captured plane without moving this layer.
    CGPoint position;
    CATransform3D transform;
    if (trackingGeometry(view, root, _localToRoot, &position, &transform) &&
        CGPointEqualToPoint(position, _inputPosition) && CATransform3DEqualToTransform(transform, _inputTransform))
      return;
  }
  [self restore];
  if (!trackingGeometry(view, root, _localToRoot, &_inputPosition, &_inputTransform))
    return;
  _scenePosition = layer.position;
  _sceneTransform = layer.transform;
  BOOL move = !CGPointEqualToPoint(_inputPosition, _scenePosition);
  BOOL transform = !CATransform3DEqualToTransform(_inputTransform, _sceneTransform);
  if (!move && !transform)
    return;
  [CATransaction begin];
  [CATransaction setDisableActions:YES];
  if (move) {
    layer.position = _inputPosition;
    displayValue(layer, @"position", @"RCTSkiaInputPosition", [NSValue valueWithCGPoint:_scenePosition]);
  }
  if (transform) {
    layer.transform = _inputTransform;
    displayValue(layer, @"transform", @"RCTSkiaInputTransform", [NSValue valueWithCATransform3D:_sceneTransform]);
  }
  [CATransaction commit];
  _adjusted = YES;
}
@end
