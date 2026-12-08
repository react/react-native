/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <react/renderer/components/text/SkiaSurface.h>
#import "RCTSurfaceTouchHandler+Internal.h"

#import <React/RCTIdentifierPool.h>
#import <React/RCTLog.h>
#import <React/RCTUtils.h>
#import <React/RCTViewComponentView.h>
#import "Surface/RCTSkiaFabricInternals.h"

#import "RCTConversions.h"
#import "RCTSurfacePointerHandler+Internal.h"
#import "RCTTouchableComponentViewProtocol.h"

#if !TARGET_OS_TV

using namespace facebook::react;

typedef NS_ENUM(NSInteger, RCTTouchEventType) {
  RCTTouchEventTypeTouchStart,
  RCTTouchEventTypeTouchMove,
  RCTTouchEventTypeTouchEnd,
  RCTTouchEventTypeTouchCancel,
};

struct ActiveTouch {
  Touch touch;
  SharedTouchEventEmitter eventEmitter;

  /*
   * A component view on which the touch was begun.
   */
  __strong UIView<RCTComponentViewProtocol> *componentView = nil;

  struct Hasher {
    size_t operator()(const ActiveTouch &activeTouch) const
    {
      return std::hash<decltype(activeTouch.touch.identifier)>()(activeTouch.touch.identifier);
    }
  };

  struct Comparator {
    bool operator()(const ActiveTouch &lhs, const ActiveTouch &rhs) const
    {
      return lhs.touch.identifier == rhs.touch.identifier;
    }
  };
};

static void UpdateActiveTouchWithUITouch(
    ActiveTouch &activeTouch,
    UITouch *uiTouch,
    UIView *rootComponentView,
    CGPoint rootViewOriginOffset)
{
  CGPoint offsetPoint = [uiTouch locationInView:activeTouch.componentView];
  CGPoint pagePoint = [uiTouch locationInView:rootComponentView];
  CGPoint screenPoint = [rootComponentView convertPoint:pagePoint
                                      toCoordinateSpace:rootComponentView.window.screen.coordinateSpace];
  pagePoint = CGPointMake(pagePoint.x + rootViewOriginOffset.x, pagePoint.y + rootViewOriginOffset.y);

  activeTouch.touch.offsetPoint = RCTPointFromCGPoint(offsetPoint);
  activeTouch.touch.screenPoint = RCTPointFromCGPoint(screenPoint);
  activeTouch.touch.pagePoint = RCTPointFromCGPoint(pagePoint);

  activeTouch.touch.timestamp = uiTouch.timestamp;
  activeTouch.touch.timeStamp = RCTHighResTimeStampFromSeconds(uiTouch.timestamp);

  if (RCTForceTouchAvailable()) {
    activeTouch.touch.force = RCTZeroIfNaN(uiTouch.force / uiTouch.maximumPossibleForce);
  }
}

static ActiveTouch CreateTouchWithUITouch(UITouch *uiTouch, UIView *rootComponentView, CGPoint rootViewOriginOffset)
{
  ActiveTouch activeTouch = {};

  // Find closest Fabric-managed touchable view
  UIView *componentView = uiTouch.view;
  while (componentView) {
    if ([componentView respondsToSelector:@selector(touchEventEmitterAtPoint:)]) {
      activeTouch.eventEmitter = [(id<RCTTouchableComponentViewProtocol>)componentView
          touchEventEmitterAtPoint:[uiTouch locationInView:componentView]];
      activeTouch.touch.target = (Tag)componentView.tag;
      activeTouch.componentView = componentView;
      break;
    }
    componentView = componentView.superview;
  }

  UpdateActiveTouchWithUITouch(activeTouch, uiTouch, rootComponentView, rootViewOriginOffset);
  return activeTouch;
}

static BOOL AllTouchesAreCancelledOrEnded(NSSet<UITouch *> *touches)
{
  for (UITouch *touch in touches) {
    if (touch.phase == UITouchPhaseBegan || touch.phase == UITouchPhaseMoved || touch.phase == UITouchPhaseStationary) {
      return NO;
    }
  }
  return YES;
}

static BOOL AnyTouchesChanged(NSSet<UITouch *> *touches)
{
  for (UITouch *touch in touches) {
    if (touch.phase == UITouchPhaseBegan || touch.phase == UITouchPhaseMoved) {
      return YES;
    }
  }
  return NO;
}

/**
 * Surprisingly, `__unsafe_unretained id` pointers are not regular pointers
 * and `std::hash<>` cannot hash them.
 * This is quite trivial but decent implementation of hasher function
 * inspired by this research: https://stackoverflow.com/a/21062520/496389.
 */
template <typename PointerT>
struct PointerHasher {
  constexpr std::size_t operator()(const PointerT &value) const
  {
    return reinterpret_cast<size_t>(value);
  }
};

@interface RCTSurfaceTouchHandler () <UIGestureRecognizerDelegate>
@end

@implementation RCTSurfaceTouchHandler {
  std::unordered_map<__unsafe_unretained UITouch *, ActiveTouch, PointerHasher<__unsafe_unretained UITouch *>>
      _activeTouches;

  /*
   * The touches that `cancelTouchesInView:` cancelled and that have not ended.
   * UIKit keeps reporting them, and their events are dropped.
   */
  std::unordered_set<__unsafe_unretained UITouch *, PointerHasher<__unsafe_unretained UITouch *>> _cancelledTouches;

  /*
   * The view whose touches were cancelled last.
   */
  __weak UIView *_cancelledTouchesView;
  NSHashTable<UITouch *> *_cancelledSceneTouches;

  /*
   * We hold the view weakly to prevent a retain cycle.
   */
  __weak UIView *_rootComponentView;
  NSMutableDictionary<NSNumber *, UITouch *> *_virtualTouches;
  NSMapTable<UITouch *, RCTSkiaScene *> *_touchScenes;
  RCTIdentifierPool<17> _identifierPool;

  RCTSurfacePointerHandler *_pointerHandler;
}

- (instancetype)init
{
  if (self = [super initWithTarget:nil action:nil]) {
    // `cancelsTouchesInView` and `delaysTouches*` are needed in order
    // to be used as a top level event delegated recognizer.
    // Otherwise, lower-level components not built using React Native,
    // will fail to recognize gestures.
    self.cancelsTouchesInView = NO;
    self.delaysTouchesBegan = NO; // This is default value.
    self.delaysTouchesEnded = NO;

    self.delegate = self;

    if (RCTGetDispatchW3CPointerEvents()) {
      _pointerHandler = [[RCTSurfacePointerHandler alloc] init];
    }
  }

  return self;
}

RCT_NOT_IMPLEMENTED(-(instancetype)initWithTarget : (id)target action : (SEL)action)

- (void)attachToView:(UIView *)view
{
  RCTAssert(self.view == nil, @"RCTTouchHandler already has attached view.");

  [view addGestureRecognizer:self];
  _rootComponentView = view;

  if (_pointerHandler != nil) {
    [_pointerHandler attachToView:view];
  }
}

- (void)detachFromView:(UIView *)view
{
  RCTAssertParam(view);
  RCTAssert(self.view == view, @"RCTTouchHandler attached to another view.");

  [view removeGestureRecognizer:self];
  _rootComponentView = nil;

  if (_pointerHandler != nil) {
    [_pointerHandler detachFromView:view];
  }
}

- (void)_registerTouches:(NSSet<UITouch *> *)touches
{
  for (UITouch *touch in touches) {
    auto activeTouch = CreateTouchWithUITouch(touch, _rootComponentView, _viewOriginOffset);
    activeTouch.touch.identifier = _identifierPool.dequeue();
    _activeTouches.emplace(touch, activeTouch);
  }
}

- (void)_updateTouches:(NSSet<UITouch *> *)touches
{
  for (UITouch *touch in touches) {
    auto iterator = _activeTouches.find(touch);
    if (iterator == _activeTouches.end()) {
      RCTLogWarn(@"Inconsistency between local and UIKit touch registries");
      continue;
    }

    UpdateActiveTouchWithUITouch(iterator->second, touch, _rootComponentView, _viewOriginOffset);
  }
}

- (void)_unregisterTouches:(NSSet<UITouch *> *)touches
{
  for (UITouch *touch in touches) {
    auto iterator = _activeTouches.find(touch);
    if (iterator == _activeTouches.end()) {
      RCTLogWarn(@"Inconsistency between local and UIKit touch registries");
      continue;
    }
    auto &activeTouch = iterator->second;
    _identifierPool.enqueue(activeTouch.touch.identifier);
    _activeTouches.erase(touch);
  }
}

- (std::vector<ActiveTouch>)_activeTouchesFromTouches:(NSSet<UITouch *> *)touches
{
  std::vector<ActiveTouch> activeTouches;
  activeTouches.reserve(touches.count);

  for (UITouch *touch in touches) {
    auto iterator = _activeTouches.find(touch);
    if (iterator == _activeTouches.end()) {
      RCTLogWarn(@"Inconsistency between local and UIKit touch registries");
      continue;
    }
    activeTouches.push_back(iterator->second);
  }

  return activeTouches;
}

- (void)_dispatchActiveTouches:(std::vector<ActiveTouch>)activeTouches eventType:(RCTTouchEventType)eventType
{
  TouchEvent event = {};
  std::unordered_set<ActiveTouch, ActiveTouch::Hasher, ActiveTouch::Comparator> changedActiveTouches = {};
  std::unordered_set<SharedTouchEventEmitter> uniqueEventEmitters = {};
  BOOL isEndishEventType = eventType == RCTTouchEventTypeTouchEnd || eventType == RCTTouchEventTypeTouchCancel;

  for (const auto &activeTouch : activeTouches) {
    if (!activeTouch.eventEmitter) {
      continue;
    }

    changedActiveTouches.insert(activeTouch);
    event.changedTouches.insert(activeTouch.touch);
    uniqueEventEmitters.insert(activeTouch.eventEmitter);
  }

  for (const auto &pair : _activeTouches) {
    if (!pair.second.eventEmitter) {
      continue;
    }

    if (isEndishEventType && event.changedTouches.find(pair.second.touch) != event.changedTouches.end()) {
      continue;
    }

    event.touches.insert(pair.second.touch);
  }

  for (const auto &eventEmitter : uniqueEventEmitters) {
    event.targetTouches.clear();

    for (const auto &pair : _activeTouches) {
      if (pair.second.eventEmitter == eventEmitter) {
        event.targetTouches.insert(pair.second.touch);
      }
    }

    switch (eventType) {
      case RCTTouchEventTypeTouchStart:
        eventEmitter->onTouchStart(event);
        break;
      case RCTTouchEventTypeTouchMove:
        eventEmitter->onTouchMove(event);
        break;
      case RCTTouchEventTypeTouchEnd:
        eventEmitter->onTouchEnd(event);
        break;
      case RCTTouchEventTypeTouchCancel:
        eventEmitter->onTouchCancel(event);
        break;
    }
  }
}

#pragma mark - `UIResponder`-ish touch-delivery methods

- (void)observeSceneTouches:(NSSet<UITouch *> *)touches
{
  for (UITouch *touch in touches) {
    RCTSkiaScene *scene = [_touchScenes objectForKey:touch];
    if (!scene && touch.phase == UITouchPhaseBegan) {
      scene = [RCTSkiaScene sceneContainingView:touch.view withinRoot:_rootComponentView];
      if (scene) {
        if (!_touchScenes)
          _touchScenes = [NSMapTable weakToWeakObjectsMapTable];
        [_touchScenes setObject:scene forKey:touch];
      }
    }
    if (scene)
      [scene observeNativeTouches:[NSSet setWithObject:touch]];
  }
}

- (BOOL)isVirtualTouch:(UITouch *)touch
{
  RCTSkiaScene *scene = [_touchScenes objectForKey:touch];
  return scene && _virtualTouches[@(scene.surfaceId)] == touch;
}

- (NSSet<UITouch *> *)endSceneTouches:(NSSet<UITouch *> *)touches phase:(skia::TouchPhase)phase
{
  NSMutableSet<UITouch *> *native = nil;
  for (UITouch *touch in touches) {
    RCTSkiaScene *scene = [_touchScenes objectForKey:touch];
    if ([self isVirtualTouch:touch]) {
      if (!native)
        native = [touches mutableCopy];
      [native removeObject:touch];
      [_virtualTouches removeObjectForKey:@(scene.surfaceId)];
      [self sendSceneTouch:touch phase:phase];
    } else if (scene) {
      // A native ancestor can scroll after the last move, even while the finger stays still.
      [scene observeNativeTouches:[NSSet setWithObject:touch]];
    }
    [_touchScenes removeObjectForKey:touch];
    if (scene)
      dispatch_async(dispatch_get_main_queue(), ^{
        [scene endNativeTouches:[NSSet setWithObject:touch]];
      });
  }
  return native ?: touches;
}

- (BOOL)sendSceneTouch:(UITouch *)touch phase:(skia::TouchPhase)phase
{
  RCTSkiaScene *scene = [_touchScenes objectForKey:touch];
  UIView *host = scene.gestureHost;
  if (!host)
    return NO;
  CGPoint eventPage = [touch locationInView:_rootComponentView];
  eventPage.x += _viewOriginOffset.x;
  eventPage.y += _viewOriginOffset.y;
  if (phase == skia::TouchPhase::Start)
    return touch.view == host && [scene beginVirtualTouch:touch pagePoint:eventPage];

  CGPoint page = [touch locationInView:host];
  CGPoint screen = [touch locationInView:nil];
  return skia::touch(
             scene.surfaceId,
             (Tag)host.tag,
             phase,
             {page.x, page.y},
             {screen.x, screen.y},
             touch.timestamp * 1000,
             false,
             {},
             {eventPage.x, eventPage.y}) != skia::TouchResult::Ignored;
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
  [super touchesBegan:touches withEvent:event];
  [self observeSceneTouches:touches];
  touches = [touches objectsPassingTest:^BOOL(UITouch *touch, BOOL *stop) {
    if ([[self->_touchScenes objectForKey:touch] suppressesTouch:touch]) {
      [self rememberCancelledSceneTouch:touch];
      return NO;
    }
    return YES;
  }];
  if (_touchScenes.count) {
    touches = [touches objectsPassingTest:^BOOL(UITouch *touch, BOOL *stop) {
      RCTSkiaScene *scene = [self->_touchScenes objectForKey:touch];
      if (!scene || touch.view != scene.gestureHost || self->_virtualTouches[@(scene.surfaceId)])
        return YES;
      // A surface owns one Skia gesture stream. Other surfaces can share
      // this UIKit recognizer without competing for that stream.
      for (const auto &pair : self->_activeTouches) {
        RCTSkiaScene *activeScene = [self->_touchScenes objectForKey:pair.first];
        if (activeScene && activeScene.surfaceId == scene.surfaceId)
          return YES;
      }
      if (![self sendSceneTouch:touch phase:skia::TouchPhase::Start])
        return YES;
      if (!self->_virtualTouches)
        self->_virtualTouches = [NSMutableDictionary new];
      self->_virtualTouches[@(scene.surfaceId)] = touch;
      return NO;
    }];
  }

  touches = [self _touchesWithoutTouchesBeganInCancelledView:touches];
  [self _registerTouches:touches];
  [self _dispatchActiveTouches:[self _activeTouchesFromTouches:touches] eventType:RCTTouchEventTypeTouchStart];

  if (self.state == UIGestureRecognizerStatePossible) {
    self.state = UIGestureRecognizerStateBegan;
  } else if (self.state == UIGestureRecognizerStateBegan) {
    self.state = UIGestureRecognizerStateChanged;
  }
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
  [super touchesMoved:touches withEvent:event];
  [self observeSceneTouches:touches];
  if (_virtualTouches.count) {
    touches = [touches objectsPassingTest:^BOOL(UITouch *touch, BOOL *stop) {
      if (![self isVirtualTouch:touch])
        return YES;
      [self sendSceneTouch:touch phase:skia::TouchPhase::Move];
      return NO;
    }];
  }

  touches = [self _touchesWithoutCancelledTouches:touches forgettingThem:NO];
  [self _updateTouches:touches];
  [self _dispatchActiveTouches:[self _activeTouchesFromTouches:touches] eventType:RCTTouchEventTypeTouchMove];

  self.state = UIGestureRecognizerStateChanged;
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
  [super touchesEnded:touches withEvent:event];
  touches = [self endSceneTouches:touches phase:skia::TouchPhase::End];
  touches = [self _touchesWithoutCancelledTouches:touches forgettingThem:YES];
  [self _updateTouches:touches];
  [self _dispatchActiveTouches:[self _activeTouchesFromTouches:touches] eventType:RCTTouchEventTypeTouchEnd];
  [self _unregisterTouches:touches];

  if (AllTouchesAreCancelledOrEnded(event.allTouches)) {
    self.state = UIGestureRecognizerStateEnded;
  } else if (AnyTouchesChanged(event.allTouches)) {
    self.state = UIGestureRecognizerStateChanged;
  }
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
  [super touchesCancelled:touches withEvent:event];
  touches = [self endSceneTouches:touches phase:skia::TouchPhase::Cancel];
  touches = [self _touchesWithoutCancelledTouches:touches forgettingThem:YES];
  [self _updateTouches:touches];
  [self _dispatchActiveTouches:[self _activeTouchesFromTouches:touches] eventType:RCTTouchEventTypeTouchCancel];
  [self _unregisterTouches:touches];

  if (AllTouchesAreCancelledOrEnded(event.allTouches)) {
    self.state = UIGestureRecognizerStateCancelled;
  } else if (AnyTouchesChanged(event.allTouches)) {
    self.state = UIGestureRecognizerStateChanged;
  }
}

- (void)reset
{
  [super reset];
  if (_touchScenes.count) {
    [self endSceneTouches:[NSSet setWithArray:_touchScenes.keyEnumerator.allObjects] phase:skia::TouchPhase::Cancel];
  }
  [_virtualTouches removeAllObjects];

  _cancelledTouches.clear();

  if (!_activeTouches.empty()) {
    std::vector<ActiveTouch> activeTouches;
    activeTouches.reserve(_activeTouches.size());

    for (const auto &pair : _activeTouches) {
      activeTouches.push_back(pair.second);
    }

    [self _dispatchActiveTouches:activeTouches eventType:RCTTouchEventTypeTouchCancel];

    // Force-unregistering all the touches.
    _activeTouches.clear();
    _identifierPool.reset();
  }
}

- (BOOL)canPreventGestureRecognizer:(__unused UIGestureRecognizer *)preventedGestureRecognizer
{
  return NO;
}

- (BOOL)canBePreventedByGestureRecognizer:(UIGestureRecognizer *)preventingGestureRecognizer
{
  // We fail in favour of other external gesture recognizers.
  // iOS will ask `delegate`'s opinion about this gesture recognizer little bit later.
  return ![preventingGestureRecognizer.view isDescendantOfView:self.view];
}

#pragma mark - UIGestureRecognizerDelegate

- (BOOL)gestureRecognizer:(__unused UIGestureRecognizer *)gestureRecognizer
    shouldRequireFailureOfGestureRecognizer:(UIGestureRecognizer *)otherGestureRecognizer
{
  // Same condition for `failure of` as for `be prevented by`.
  return [self canBePreventedByGestureRecognizer:otherGestureRecognizer];
}

- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gestureRecognizer
    shouldRecognizeSimultaneouslyWithGestureRecognizer:(UIGestureRecognizer *)otherGestureRecognizer
{
  BOOL canBePrevented = [self canBePreventedByGestureRecognizer:otherGestureRecognizer];
  if (canBePrevented && otherGestureRecognizer.cancelsTouchesInView) {
    [self _cancelTouches];
  }
  return NO;
}

#pragma mark -

- (void)rememberCancelledSceneTouch:(UITouch *)touch
{
  if (!_cancelledSceneTouches)
    _cancelledSceneTouches = [NSHashTable weakObjectsHashTable];
  [_cancelledSceneTouches addObject:touch];
}

- (void)cancelSceneTouches:(NSSet<UITouch *> *)touches
{
  for (UITouch *touch in touches) {
    if ([self isVirtualTouch:touch]) {
      [_virtualTouches removeObjectForKey:@([_touchScenes objectForKey:touch].surfaceId)];
      [self rememberCancelledSceneTouch:touch];
      [self sendSceneTouch:touch phase:skia::TouchPhase::Cancel];
    }
  }
  NSSet<UITouch *> *active = [touches objectsPassingTest:^BOOL(UITouch *touch, BOOL *stop) {
    return self->_activeTouches.count(touch) && ![self->_cancelledSceneTouches containsObject:touch];
  }];
  if (active.count) {
    for (UITouch *touch in active)
      [self rememberCancelledSceneTouch:touch];
    [self _dispatchActiveTouches:[self _activeTouchesFromTouches:active] eventType:RCTTouchEventTypeTouchCancel];
    [self _unregisterTouches:active];
  }
  [_pointerHandler cancelScenePointers:touches];
}

- (void)cancelTouchesInView:(UIView *)view
{
  for (UITouch *touch in _virtualTouches.allValues) {
    if ([touch.view isDescendantOfView:view]) {
      [_virtualTouches removeObjectForKey:@([_touchScenes objectForKey:touch].surfaceId)];
      _cancelledTouches.insert(touch);
      [self sendSceneTouch:touch phase:skia::TouchPhase::Cancel];
    }
  }
  NSMutableSet<UITouch *> *touches = [NSMutableSet new];
  for (const auto &pair : _activeTouches) {
    if ([pair.second.componentView isDescendantOfView:view]) {
      [touches addObject:pair.first];
    }
  }

  if (touches.count > 0) {
    [self _dispatchActiveTouches:[self _activeTouchesFromTouches:touches] eventType:RCTTouchEventTypeTouchCancel];
    [self _unregisterTouches:touches];
    for (UITouch *touch in touches) {
      _cancelledTouches.insert(touch);
    }
    _cancelledTouchesView = view;
  }

  [_pointerHandler cancelPointersInView:view];
}

/*
 * A touch that begins inside the view whose touches were cancelled, while one of those touches is still down,
 * is part of the gesture that the view took. JavaScript is not told about it. Returns the other touches.
 */
- (NSSet<UITouch *> *)_touchesWithoutTouchesBeganInCancelledView:(NSSet<UITouch *> *)touches
{
  UIView *cancelledTouchesView = _cancelledTouchesView;
  if (_cancelledTouches.empty() || cancelledTouchesView == nil) {
    return touches;
  }

  NSMutableSet<UITouch *> *remainingTouches = [NSMutableSet setWithCapacity:touches.count];
  for (UITouch *touch in touches) {
    if ([touch.view isDescendantOfView:cancelledTouchesView]) {
      _cancelledTouches.insert(touch);
    } else {
      [remainingTouches addObject:touch];
    }
  }
  return remainingTouches;
}

- (NSSet<UITouch *> *)_touchesWithoutCancelledTouches:(NSSet<UITouch *> *)touches forgettingThem:(BOOL)forgettingThem
{
  if (_cancelledTouches.empty() && !_cancelledSceneTouches.count) {
    return touches;
  }

  NSMutableSet<UITouch *> *remainingTouches = [NSMutableSet setWithCapacity:touches.count];
  for (UITouch *touch in touches) {
    if ([_cancelledSceneTouches containsObject:touch]) {
      if (forgettingThem)
        [_cancelledSceneTouches removeObject:touch];
      continue;
    }
    auto iterator = _cancelledTouches.find(touch);
    if (iterator == _cancelledTouches.end()) {
      [remainingTouches addObject:touch];
    } else if (forgettingThem) {
      _cancelledTouches.erase(iterator);
    }
  }
  return remainingTouches;
}

- (void)_cancelTouches
{
  [self setEnabled:NO];
  [self setEnabled:YES];
}

@end

#endif // !TARGET_OS_TV
