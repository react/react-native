/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTSkiaScrollViewport.h"

static void *ScrollBoundsContext = &ScrollBoundsContext;

@implementation RCTSkiaScrollViewport {
  __weak UIView *_host;
  NSHashTable<UIScrollView *> *_scrollViews;
  void (^_invalidate)(void);
  CGRect _rasterBounds;
}

- (instancetype)initWithView:(UIView *)view invalidate:(void (^)(void))invalidate
{
  if ((self = [super init])) {
    _host = view;
    _scrollViews = [NSHashTable weakObjectsHashTable];
    _invalidate = [invalidate copy];
    _rasterBounds = CGRectNull;
  }
  return self;
}

- (void)updateScrollViews
{
  UIView *host = _host;
  for (UIScrollView *old in _scrollViews.allObjects) {
    if (![host isDescendantOfView:old]) {
      [old removeObserver:self forKeyPath:@"bounds" context:ScrollBoundsContext];
      [_scrollViews removeObject:old];
    }
  }
  for (UIView *view = host.superview; view; view = view.superview) {
    if ([view isKindOfClass:UIScrollView.class] && ![_scrollViews containsObject:(UIScrollView *)view]) {
      [_scrollViews addObject:(UIScrollView *)view];
      [view addObserver:self forKeyPath:@"bounds" options:0 context:ScrollBoundsContext];
    }
  }
}

- (CGRect)visibleBounds
{
  CGRect visible = _host.bounds;
  for (UIScrollView *view in _scrollViews) {
    if (view.clipsToBounds)
      visible = CGRectIntersection(visible, [_host convertRect:view.bounds fromView:view]);
  }
  return visible;
}

- (CGRect)boundsAround:(CGRect)visible margin:(CGFloat)fraction
{
  if (CGRectIsEmpty(visible))
    return CGRectZero;
  return CGRectIntersection(
      _host.bounds, CGRectInset(visible, -fraction * visible.size.width, -fraction * visible.size.height));
}

- (CGRect)rasterBounds
{
  [self updateScrollViews];
  CGRect visible = [self visibleBounds];
  // Leave room for UIKit to scroll until the next display-link callback.
  _rasterBounds = [self boundsAround:visible margin:0.5];
  return _rasterBounds;
}

- (void)observeValueForKeyPath:(NSString *)keyPath
                      ofObject:(id)object
                        change:(NSDictionary *)change
                       context:(void *)context
{
  if (context != ScrollBoundsContext) {
    [super observeValueForKeyPath:keyPath ofObject:object change:change context:context];
    return;
  }
  CGRect visible = [self visibleBounds];
  if (CGRectIsEmpty(visible)) {
    if (!CGRectIsEmpty(_rasterBounds))
      _invalidate();
  } else if (!CGRectContainsRect(_rasterBounds, [self boundsAround:visible margin:0.125])) {
    _invalidate();
  }
}

- (void)dealloc
{
  for (UIScrollView *view in _scrollViews)
    [view removeObserver:self forKeyPath:@"bounds" context:ScrollBoundsContext];
}

@end
