/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTSkiaFrameGeometry.h"
#import "RCTSkiaNativeTouchGeometry.h"
#import <QuartzCore/QuartzCore.h>

#include <cmath>

namespace {
bool finitePoint(CGPoint p)
{
  return std::isfinite(p.x) && std::isfinite(p.y);
}
bool finiteRect(CGRect r)
{
  return finitePoint(r.origin) && std::isfinite(r.size.width) && std::isfinite(r.size.height) &&
      r.size.width >= 0 && r.size.height >= 0;
}
bool finiteTransform(CATransform3D t)
{
  const CGFloat values[] = {t.m11, t.m12, t.m13, t.m14, t.m21, t.m22, t.m23, t.m24,
                            t.m31, t.m32, t.m33, t.m34, t.m41, t.m42, t.m43, t.m44};
  for (CGFloat value : values)
    if (!std::isfinite(value))
      return false;
  return true;
}
// UIKit is the projection oracle. A finite strictly convex projected quad
// rejects collapsed planes and horizon crossings over this rectangle without
// rebuilding the layer transform chain. Do not use a reverse UIKit conversion
// as a planar inverse: with depth, its z=0 plane need not be the source plane.
bool validProjection(UIView *source, UIView *target, CGRect rect)
{
  if (!finiteRect(rect))
    return false;
  // Probe a nonzero neighborhood even for empty bounds/rects.
  CGFloat x = rect.origin.x, y = rect.origin.y;
  CGFloat w = rect.size.width > 0 ? rect.size.width : 1;
  CGFloat h = rect.size.height > 0 ? rect.size.height : 1;
  CGPoint input[] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
  CGPoint output[4];
  for (int i = 0; i < 4; ++i) {
    if (!finitePoint(input[i]))
      return false;
    output[i] = [source convertPoint:input[i] toView:target];
    if (!finitePoint(output[i]))
      return false;
  }
  double sign = 0;
  for (int i = 0; i < 4; ++i) {
    CGPoint a = output[i], b = output[(i + 1) % 4], c = output[(i + 2) % 4];
    double cross = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
    if (!std::isfinite(cross) || cross == 0 || (i && (cross > 0) != (sign > 0)))
      return false;
    sign = cross;
  }
  return finiteRect([source convertRect:rect toView:target]);
}
} // namespace

@implementation RCTSkiaFrameGeometry {
  NSMapTable<UIView *, UIView *> *_proxies;
  UIView *_root;
  BOOL _valid;
}

- (instancetype)initWithRoot:(UIView *)root
                       views:(NSArray<UIView *> *)views
                    captures:(NSArray<RCTSkiaNativeTouchGeometry *> *)captures
{
  if (!(self = [super init]))
    return nil;
  if (![NSThread isMainThread])
    return nil;
  _proxies = [NSMapTable strongToStrongObjectsMapTable];
  NSMutableArray<UIView *> *ordered = [NSMutableArray arrayWithObject:root];
  [_proxies setObject:[UIView new] forKey:root];
  for (UIView *view in views) {
    NSMutableArray<UIView *> *chain = [NSMutableArray new];
    UIView *node = view;
    while (node && ![_proxies objectForKey:node]) {
      [chain addObject:node];
      node = node.superview;
    }
    if (!node || view.window != root.window)
      return nil;
    for (UIView *ancestor in chain.reverseObjectEnumerator) {
      [_proxies setObject:[UIView new] forKey:ancestor];
      [ordered addObject:ancestor];
    }
  }
  // Build the entire hierarchy first; only then copy geometry. No constraints,
  // autoresizing or layout calls are carried over from production views.
  for (UIView *view in ordered) {
    CALayer *layer = view.layer;
    if ([layer isKindOfClass:[CATransformLayer class]] ||
        layer.superlayer != view.superview.layer)
      return nil;
    UIView *proxy = [_proxies objectForKey:view];
    proxy.autoresizesSubviews = NO;
    proxy.autoresizingMask = UIViewAutoresizingNone;
    if (view != root)
      [[_proxies objectForKey:view.superview] addSubview:proxy];
  }
  for (UIView *view in ordered) {
    CALayer *source = view.layer;
    CGPoint position = source.position;
    CATransform3D transform = source.transform;
    BOOL foundCapture = NO;
    for (RCTSkiaNativeTouchGeometry *capture in captures) {
      if (capture.view == view) {
        if (foundCapture)
          return nil;
        foundCapture = YES;
        [capture getEffectiveRestoredPosition:&position transform:&transform];
      }
    }
    if (!finiteRect(source.bounds) || !finitePoint(position) || !finitePoint(source.anchorPoint) ||
        !std::isfinite(source.anchorPointZ) || !std::isfinite(source.zPosition) ||
        !finiteTransform(transform) || !finiteTransform(source.sublayerTransform))
      return nil;
    CALayer *target = [_proxies objectForKey:view].layer;
    target.bounds = source.bounds;
    target.position = position;
    target.anchorPoint = source.anchorPoint;
    target.anchorPointZ = source.anchorPointZ;
    target.zPosition = source.zPosition;
    target.transform = transform;
    target.sublayerTransform = source.sublayerTransform;
    target.geometryFlipped = source.geometryFlipped;
  }
  _root = [_proxies objectForKey:root];
  _valid = YES;
  if (![self validate])
    return nil;
  return self;
}

- (BOOL)validate
{
  for (UIView *proxy in _proxies.objectEnumerator) {
    if (!validProjection(proxy, _root, proxy.bounds)) {
      _valid = NO;
      return NO;
    }
  }
  return YES;
}

- (BOOL)getPosition:(CGPoint *)position transform:(CATransform3D *)transform forView:(UIView *)view
{
  if (![NSThread isMainThread])
    return NO;
  UIView *proxy = [_proxies objectForKey:view];
  if (!_valid || !proxy)
    return NO;
  *position = proxy.layer.position;
  *transform = proxy.layer.transform;
  return YES;
}

- (BOOL)applyTransform:(CATransform3D)transform
            zPosition:(CGFloat)zPosition
               center:(const CGPoint *)center
              forView:(UIView *)view
{
  if (![NSThread isMainThread])
    return NO;
  UIView *proxy = [_proxies objectForKey:view];
  if (!_valid || !proxy || !finiteTransform(transform) ||
      !std::isfinite(zPosition) || (center && !finitePoint(*center))) {
    _valid = NO;
    return NO;
  }
  proxy.layer.transform = transform;
  proxy.layer.zPosition = zPosition;
  if (center)
    proxy.center = *center;
  return [self validate];
}

- (BOOL)convertRect:(CGRect)rect fromView:(UIView *)source toView:(UIView *)target result:(CGRect *)result
{
  if (![NSThread isMainThread])
    return NO;
  UIView *from = [_proxies objectForKey:source], *to = [_proxies objectForKey:target];
  if (!_valid || !from || !to || !validProjection(from, to, rect))
    return NO;
  *result = [from convertRect:rect toView:to];
  return YES;
}
@end
