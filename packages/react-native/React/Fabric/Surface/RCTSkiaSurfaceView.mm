/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTViewComponentView.h>
#import <os/signpost.h>
#import <UIKit/UIGestureRecognizerSubclass.h>
#import "../Mounting/RCTComponentViewRegistry.h"
#import "../RCTConversions.h"
#import "../RCTSurfaceTouchHandler+Internal.h"
#import "RCTSkiaFabricInternals.h"
#import "RCTSkiaImageLoader.h"
#import "RCTSkiaMetalRenderer.h"
#import "RCTSkiaCPUFramePlan.h"
#import "RCTSkiaFrameInputState.h"
#import "RCTSkiaNativeTouchGeometry.h"
#import "RCTSkiaScrollViewport.h"

#import <react/renderer/components/text/SkiaSurface.h>

using namespace facebook::react;

namespace {
os_log_t renderLog()
{
  static os_log_t log = os_log_create("org.reactnative.fabric", "Skia");
  return log;
}

float scalar(const std::vector<int32_t> &entries, size_t i)
{
  float value;
  memcpy(&value, &entries[i], sizeof(value));
  return value;
}
} // namespace

@interface RCTSkiaRasterLayer : CALayer {
 @public
  skia::FrameHandle scene;
}
@property (nonatomic, assign) CGRect rasterBounds;
@property (nonatomic, assign) CGFloat rasterScale;
@property (nonatomic, assign) int rasterRevision;
@end

@implementation RCTSkiaRasterLayer
@end

// Native components keep ownership of their own mask. Each mask in this chain
// intersects an additional clip inherited from a flattened Fabric ancestor.
@interface RCTSkiaClipLayer : CAShapeLayer
@property (nonatomic, strong) CALayer *componentMask;
@property (nonatomic, copy) NSArray<UIBezierPath *> *paths;
@end
@implementation RCTSkiaClipLayer
@end

@interface RCTSkiaAccessibilityElement : UIAccessibilityElement
@property (nonatomic) int surface;
@property (nonatomic) int nodeTag;
@property (nonatomic) int flags;
@end

@implementation RCTSkiaAccessibilityElement
- (BOOL)accessibilityActivate
{
  return (_flags & skia::Clickable) && skia::performSemanticAction(_surface, _nodeTag, skia::Clickable);
}
- (BOOL)accessibilityScroll:(UIAccessibilityScrollDirection)direction
{
  bool forward = direction == UIAccessibilityScrollDirectionDown || direction == UIAccessibilityScrollDirectionRight;
  bool backward = direction == UIAccessibilityScrollDirectionUp || direction == UIAccessibilityScrollDirectionLeft;
  int action = forward ? skia::ScrollForward : skia::ScrollBackward;
  return (forward || backward) && (_flags & action) && skia::performSemanticAction(_surface, _nodeTag, action);
}
@end

// Keep the component's own layer values separate from the flattened ancestors.
@interface RCTSkiaNativeLayerState : NSObject
@property CGFloat zPosition;
@property float opacity;
@property float projectedOpacity;
@property CATransform3D transform;
@property CATransform3D projectedTransform;
@end
@implementation RCTSkiaNativeLayerState
@end

@interface RCTSkiaScene () <UIGestureRecognizerDelegate>
- (void)displayFrame;
- (void)displaySurface;
@end

@interface RCTSkiaDisplayLinkTarget : NSObject
@property (nonatomic, weak) RCTSkiaScene *scene;
@end

@implementation RCTSkiaDisplayLinkTarget
- (void)displayLinkDidFire:(CADisplayLink *)link
{
  [_scene displaySurface];
}
@end

// Observe native touches from their beginning so UIKit can deliver a real
// touchesCancelled: when the frame that authorized the stream is retired.
@interface RCTSkiaNativeCancellationRecognizer : UIGestureRecognizer
@property (nonatomic, readonly) BOOL retired;
- (void)cancelActiveTouches;
@end

@implementation RCTSkiaNativeCancellationRecognizer {
  NSMutableSet<UITouch *> *_active;
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
  if (!_active)
    _active = [NSMutableSet new];
  [_active unionSet:touches];
}

- (void)cancelActiveTouches
{
  if (_retired || !_active.count || self.state != UIGestureRecognizerStatePossible)
    return;

  // Recognizing cancels delivery to controls. A continuous gesture that
  // already began can survive that transition and must be cancelled explicitly.
  NSCountedSet<UIGestureRecognizer *> *local = [NSCountedSet new];
  for (UITouch *touch in _active) {
    for (UIGestureRecognizer *other in touch.gestureRecognizers) {
      if ([self canPreventGestureRecognizer:other])
        [local addObject:other];
    }
  }
  _retired = YES;
  self.state = UIGestureRecognizerStateBegan;
  for (UIGestureRecognizer *other in local) {
    if ((other.state == UIGestureRecognizerStateBegan || other.state == UIGestureRecognizerStateChanged) &&
        other.numberOfTouches <= [local countForObject:other]) {
      other.enabled = NO;
      other.enabled = YES;
    }
  }
}

- (void)finishTouches:(NSSet<UITouch *> *)touches
{
  [_active minusSet:touches];
  if (!_active.count) {
    self.state = self.state == UIGestureRecognizerStateBegan ? UIGestureRecognizerStateEnded
                                                             : UIGestureRecognizerStateFailed;
  }
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
  [self finishTouches:touches];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
  [self finishTouches:touches];
}

- (BOOL)canBePreventedByGestureRecognizer:(UIGestureRecognizer *)other
{
  return NO;
}

- (BOOL)canPreventGestureRecognizer:(UIGestureRecognizer *)other
{
  // Ancestor handlers and gestures outside this scene retain their streams.
  return other.view != self.view && [other.view isDescendantOfView:self.view];
}

- (void)reset
{
  [_active removeAllObjects];
  [super reset];
  if (_retired) {
    dispatch_async(dispatch_get_main_queue(), ^{
      [self.view removeGestureRecognizer:self];
    });
  }
}
@end

static NSHashTable<RCTSkiaScene *> *gestureScenes;

@interface RCTSkiaInputFrame : NSObject {
 @public
  skia::HitFrameHandle geometry;
  uint64_t mountEpoch;
}
@end
@implementation RCTSkiaInputFrame
@end

@implementation RCTSkiaScene {
  BOOL _stopped;
  UIPanGestureRecognizer *_embeddedPan;
  RCTSkiaNativeCancellationRecognizer *_nativeCancellation;
  CGPoint _embeddedStart;
  CGPoint _embeddedTranslation;
  __weak RCTSkiaInputFrame *_embeddedStartFrame;
  NSTimeInterval _embeddedStartTime;
  BOOL _embeddedDragging;
  __weak UIView *_root;
  __weak RCTComponentViewRegistry *_registry;
  int _surface;
  int _host;
  __weak RCTSkiaScene *_surfaceScene;
  RCTSkiaScrollViewport *_scrollViewport;
  NSMutableDictionary<NSNumber *, RCTSkiaScene *> *_contentScenes;
  NSMutableDictionary<NSNumber *, RCTSkiaRasterLayer *> *_layers;
  NSMutableDictionary<NSNumber *, RCTSkiaAccessibilityElement *> *_elements;
  NSMapTable<CALayer *, RCTSkiaNativeLayerState *> *_nativeLayers;
  NSHashTable<CALayer *> *_clippedLayers;
  NSHashTable<CALayer *> *_frameClips;
  CADisplayLink *_displayLink;
  RCTSkiaMetalRenderer *_metal;
  RCTSkiaFrameInputState *_publication;
  skia::FrameHandle _sceneToken;
  uint64_t _ownerEpoch;
  uint64_t _mountEpoch;
  BOOL _needsCPURecovery;
  BOOL _retriedMetalRecovery;
  NSHashTable<UITouch *> *_suppressedTouches;
  NSHashTable<UITouch *> *_observedTouches;
  skia::HitFrameHandle _latestInputGeometry;
  NSMapTable<UITouch *, RCTSkiaInputFrame *> *_touchFrames;
  NSMutableArray<RCTSkiaNativeTouchGeometry *> *_nativeInput;
  NSMapTable<UITouch *, RCTSkiaNativeTouchGeometry *> *_nativeTouches;
}

- (instancetype)initWithRoot:(UIView *)root
                    registry:(RCTComponentViewRegistry *)registry
                   surfaceId:(int)surfaceId
                    useMetal:(BOOL)useMetal
{
  return [self initWithRoot:root registry:registry surfaceId:surfaceId host:surfaceId
                      metal:useMetal ? [RCTSkiaMetalRenderer renderer] : nil];
}

- (instancetype)initWithRoot:(UIView *)root
                    registry:(RCTComponentViewRegistry *)registry
                   surfaceId:(int)surfaceId
                        host:(int)host
                       metal:(RCTSkiaMetalRenderer *)metal
{
  if ((self = [super init])) {
    _host = host;
    if (!gestureScenes)
      gestureScenes = [NSHashTable weakObjectsHashTable];
    if (host == surfaceId) {
      // Retire the old root while it still owns the shared surface registration.
      // stop also removes its content scenes from the gesture registry.
      for (RCTSkiaScene *scene in gestureScenes.allObjects) {
        if (scene->_surface == surfaceId && scene->_host == surfaceId)
          [scene stop];
      }
    }
    [gestureScenes addObject:self];
    _root = root;
    [self installNativeCancellationRecognizer];
    _embeddedPan = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(handleEmbeddedPan:)];
    _embeddedPan.maximumNumberOfTouches = 1;
    _embeddedPan.delaysTouchesBegan = NO;
    _embeddedPan.delegate = self;
    [root addGestureRecognizer:_embeddedPan];
    _suppressedTouches = [NSHashTable weakObjectsHashTable];
    _observedTouches = [NSHashTable weakObjectsHashTable];
    _publication = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:++_ownerEpoch];
    _nativeInput = [NSMutableArray new];
    _nativeTouches = [NSMapTable weakToStrongObjectsMapTable];
    _touchFrames = [NSMapTable weakToStrongObjectsMapTable];
    _registry = registry;
    _surface = surfaceId;
    _metal = metal;
    _nativeLayers = [NSMapTable weakToStrongObjectsMapTable];
    _clippedLayers = [NSHashTable weakObjectsHashTable];
    _layers = [NSMutableDictionary new];
    _elements = [NSMutableDictionary new];
    if (host != surfaceId)
      return self;
    NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
    [center addObserver:self selector:@selector(trimRasterCaches:) name:UIApplicationDidReceiveMemoryWarningNotification object:nil];
    [center addObserver:self selector:@selector(trimRasterCaches:) name:UIApplicationDidEnterBackgroundNotification object:nil];
    _contentScenes = [NSMutableDictionary new];
    __weak RCTSkiaScene *weakSelf = self;
    skia::attach(
        surfaceId,
        [weakSelf] {
          dispatch_async(dispatch_get_main_queue(), ^{
            [weakSelf invalidate];
          });
        },
        skia::loadPlatformImage,
        [](std::function<void()> prepare) {
          dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
            prepare();
          });
        });
  }
  return self;
}

- (void)trimRasterCaches:(NSNotification *)notification
{
  skia::trimRasterCaches(_surface);
}

- (void)installNativeCancellationRecognizer
{
  _nativeCancellation = [RCTSkiaNativeCancellationRecognizer new];
  _nativeCancellation.delegate = self;
  _nativeCancellation.delaysTouchesBegan = NO;
  _nativeCancellation.delaysTouchesEnded = NO;
  _nativeCancellation.cancelsTouchesInView = YES;
  [_root addGestureRecognizer:_nativeCancellation];
}

- (int)surfaceId
{
  return _surface;
}

- (void)updateContentHosts
{
  const auto hosts = skia::nativeContentHosts(_surface);
  if (hosts.empty() && !_contentScenes.count)
    return;
  NSMutableDictionary *next = [NSMutableDictionary dictionaryWithCapacity:hosts.size()];
  for (int host : hosts) {
    RCTViewComponentView *view = (RCTViewComponentView *)[_registry findComponentViewWithTag:host];
    if (![view isKindOfClass:RCTViewComponentView.class])
      continue;
    RCTSkiaScene *scene = _contentScenes[@(host)];
    if (scene.gestureHost != view) {
      [scene stop];
      scene = [[RCTSkiaScene alloc] initWithRoot:view
                                        registry:_registry
                                       surfaceId:_surface
                                            host:host
                                           metal:_metal ? [RCTSkiaMetalRenderer rendererSharingSurfaceWith:_metal] : nil];
      scene->_surfaceScene = self;
      __weak RCTSkiaScene *owner = self;
      scene->_scrollViewport = [[RCTSkiaScrollViewport alloc] initWithView:view
                                                                invalidate:^{
                                                                  [owner invalidate];
                                                                }];
      view.skiaScene = scene;
    }
    next[@(host)] = scene;
  }
  for (NSNumber *host in _contentScenes)
    if (!next[host])
      [_contentScenes[host] stop];
  _contentScenes = next;
}

+ (BOOL)clipMask:(CALayer *)mask containsLocalPoint:(CGPoint)point
{
  if ([mask isKindOfClass:RCTSkiaClipLayer.class]) {
    for (UIBezierPath *path in ((RCTSkiaClipLayer *)mask).paths) {
      if (![path containsPoint:point]) {
        return NO;
      }
    }
  }
  return YES;
}

+ (instancetype)sceneContainingView:(UIView *)view withinRoot:(UIView *)root
{
  if (!gestureScenes.count)
    return nil;
  for (; view; view = view.superview) {
    if ([view isKindOfClass:RCTViewComponentView.class]) {
      RCTSkiaScene *scene = ((RCTViewComponentView *)view).skiaScene;
      if (scene)
        return scene;
    }
    if (view == root)
      break;
  }
  return nil;
}

- (RCTSkiaScene *)sceneForVirtualTag:(int)tag
{
  if (!skia::virtualProps(_surface, tag))
    return nil;
  int ancestor = skia::nativeResponderHost(_surface, tag);
  UIView *view = [_registry findComponentViewWithTag:ancestor];
  return [RCTSkiaScene sceneContainingView:view withinRoot:_root];
}

+ (instancetype)sceneForGestureTag:(NSNumber *)tag
{
  for (RCTSkiaScene *surface in gestureScenes) {
    if (surface->_host == surface->_surface) {
      RCTSkiaScene *scene = [surface sceneForVirtualTag:tag.intValue];
      if (scene)
        return scene;
    }
  }
  return nil;
}

- (UIView *)gestureHost
{
  return _root;
}

- (BOOL)resolveGestureTag:(NSNumber *)tag
                  atPoint:(CGPoint)point
                transform:(CGAffineTransform *)transform
                   bounds:(CGRect *)bounds
{
  auto path = skia::gesturePath(_surface, _host, {point.x, point.y}, 1);
  for (size_t i = 0; i + 12 <= path.size(); i += 12) {
    if (path[i] != tag.intValue)
      continue;
    *bounds = CGRectMake(0, 0, path[i + 1], path[i + 2]);
    *transform = CGAffineTransformMake(
        scalar(path, i + 3),
        scalar(path, i + 6),
        scalar(path, i + 4),
        scalar(path, i + 7),
        scalar(path, i + 5),
        scalar(path, i + 8));
    return YES;
  }
  return NO;
}

- (void)restoreNativeLayer:(CALayer *)layer
{
  RCTSkiaNativeLayerState *original = [_nativeLayers objectForKey:layer];
  if (!original)
    return;
  layer.zPosition = original.zPosition;
  if (layer.opacity == original.projectedOpacity)
    layer.opacity = original.opacity;
  if (CATransform3DEqualToTransform(layer.transform, original.projectedTransform))
    layer.transform = original.transform;
  [_nativeLayers removeObjectForKey:layer];
  [self removeSceneClip:layer];
  [_clippedLayers removeObject:layer];
}

+ (BOOL)prepareToRecycleComponentView:(UIView *)view
{
  BOOL reusable = YES;
  for (RCTSkiaScene *scene in gestureScenes) {
    for (RCTSkiaNativeTouchGeometry *capture in scene->_nativeInput.copy) {
      if (capture.view == view || [capture.view isDescendantOfView:view]) {
        reusable = NO;
        [capture restore];
        for (UITouch *touch in scene->_nativeTouches.keyEnumerator.allObjects) {
          if ([scene->_nativeTouches objectForKey:touch] == capture)
            [scene->_nativeTouches removeObjectForKey:touch];
        }
        [scene->_nativeInput removeObject:capture];
      }
    }
    [scene restoreNativeLayer:view.layer];
  }
  if ([view isKindOfClass:RCTViewComponentView.class]) {
    RCTSkiaScene *scene = ((RCTViewComponentView *)view).skiaScene;
    if (scene && scene->_host != scene->_surface)
      [scene stop];
  }
  return reusable;
}

- (BOOL)gestureRecognizer:(UIGestureRecognizer *)recognizer shouldReceiveTouch:(UITouch *)touch
{
  if ([RCTSkiaScene sceneContainingView:touch.view withinRoot:_root] != self)
    return NO;
  if ([recognizer isKindOfClass:RCTSkiaNativeCancellationRecognizer.class])
    return recognizer == _nativeCancellation && !_nativeCancellation.retired && touch.view != _root;
  // An enabled native scroll view owns its pan. A disabled one may be sized
  // to its entire document inside a virtual scroll view.
  BOOL hasDisabledScroll = NO;
  for (UIView *view = touch.view; view && view != _root; view = view.superview) {
    if ([view isKindOfClass:UIScrollView.class]) {
      if (((UIScrollView *)view).scrollEnabled)
        return NO;
      hasDisabledScroll = YES;
    }
  }
  if (hasDisabledScroll && recognizer.numberOfTouches == 0) {
    _embeddedStart = [touch locationInView:_root];
    _embeddedStartTime = touch.timestamp;
  }
  return hasDisabledScroll;
}

- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)recognizer
{
  if ([recognizer isKindOfClass:RCTSkiaNativeCancellationRecognizer.class])
    return YES;
  CGPoint delta = [_embeddedPan translationInView:_root];
  _embeddedTranslation = delta;
  facebook::react::Point start{_embeddedStart.x, _embeddedStart.y};
  RCTSkiaInputFrame *frame = [self frameAtTime:_embeddedStartTime];
  _embeddedStartFrame = frame;
  return frame && skia::canPanFromEmbeddedView(_surface, _host, start, {delta.x, delta.y}, frame->geometry);
}

- (void)handleEmbeddedPan:(UIPanGestureRecognizer *)pan
{
  CGPoint delta = [pan translationInView:_root];
  if (pan.state == UIGestureRecognizerStateBegan) {
    // UIKit can reset the translation on recognition, even for a pan whose
    // entire displacement was delivered before the first action.
    _embeddedTranslation.x -= delta.x;
    _embeddedTranslation.y -= delta.y;
    facebook::react::Point start{_embeddedStart.x, _embeddedStart.y};
    RCTSkiaInputFrame *frame = _embeddedStartFrame;
    _embeddedStartFrame = nil;
    _embeddedDragging = frame &&
        skia::touch(
            _surface, _host, skia::TouchPhase::Start, start, start, _embeddedStartTime * 1000, true, frame->geometry) ==
            skia::TouchResult::EmbeddedScrollCandidate;
  }
  if (!_embeddedDragging)
    return;
  auto phase = skia::TouchPhase::Move;
  if (pan.state == UIGestureRecognizerStateEnded)
    phase = skia::TouchPhase::End;
  else if (pan.state == UIGestureRecognizerStateCancelled || pan.state == UIGestureRecognizerStateFailed)
    phase = skia::TouchPhase::Cancel;
  facebook::react::Point point{
      _embeddedStart.x + _embeddedTranslation.x + delta.x, _embeddedStart.y + _embeddedTranslation.y + delta.y};
  skia::touch(_surface, _host, phase, point, point, CACurrentMediaTime() * 1000);
  if (phase != skia::TouchPhase::Move)
    _embeddedDragging = NO;
}

- (void)stop
{
  // A replacement scene may already be registered under the same surface ID.
  if (_stopped)
    return;
  _stopped = YES;
  [_publication detach];
  [self cancelActiveInput];
  for (UIGestureRecognizer *recognizer in _root.gestureRecognizers.copy) {
    if (recognizer.delegate == self && [recognizer isKindOfClass:RCTSkiaNativeCancellationRecognizer.class])
      [_root removeGestureRecognizer:recognizer];
  }
  [_root removeGestureRecognizer:_embeddedPan];
  _scrollViewport = nil;
  [_displayLink invalidate];
  _displayLink = nil;
  [_metal removeLayers];
  _metal = nil;
  [gestureScenes removeObject:self];
  if (_host == _surface) {
    NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
    [center removeObserver:self name:UIApplicationDidReceiveMemoryWarningNotification object:nil];
    [center removeObserver:self name:UIApplicationDidEnterBackgroundNotification object:nil];
    for (RCTSkiaScene *child in _contentScenes.allValues)
      [child stop];
    [_contentScenes removeAllObjects];
    skia::detach(_surface);
  }
  if ([_root isKindOfClass:RCTViewComponentView.class] && ((RCTViewComponentView *)_root).skiaScene == self)
    ((RCTViewComponentView *)_root).skiaScene = nil;
  [self endNativeTouches:nil];
  for (CALayer *layer in _nativeLayers.keyEnumerator.allObjects)
    [self restoreNativeLayer:layer];
  _root.accessibilityElements = nil;
  [_elements removeAllObjects];
  for (CALayer *layer in _clippedLayers)
    [self removeSceneClip:layer];
  [_clippedLayers removeAllObjects];
  _latestInputGeometry.reset();
  [_touchFrames removeAllObjects];
  _root = nil;
  [self removeRasterLayers];
}

- (void)removeRasterLayers
{
  for (CALayer *layer in _layers.allValues)
    [layer removeFromSuperlayer];
  [_layers removeAllObjects];
}

- (void)dealloc
{
  [_displayLink invalidate];
}

- (void)invalidate
{
  if (_stopped)
    return;
  if (_surfaceScene) {
    [_surfaceScene invalidate];
    return;
  }
  if (!_root)
    return;
  if (!_displayLink) {
    RCTSkiaDisplayLinkTarget *target = [RCTSkiaDisplayLinkTarget new];
    target.scene = self;
    UIScreen *screen = _root.window.screen ?: UIScreen.mainScreen;
    _displayLink = [screen displayLinkWithTarget:target selector:@selector(displayLinkDidFire:)];
    [_displayLink addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
  }
  _displayLink.paused = NO;
}

- (void)applyNative:(const skia::composition::NativeState &)projection
               view:(UIView *)view
                  z:(NSInteger)z
             center:(CGPoint)center
          setCenter:(BOOL)setCenter
{
  CALayer *layer = view.layer;
  RCTSkiaNativeLayerState *state = [_nativeLayers objectForKey:layer];
  if (!state) {
    state = [RCTSkiaNativeLayerState new];
    [_nativeLayers setObject:state forKey:layer];
  }
  state.transform = projection.transform;
  state.opacity = projection.opacity;
  state.zPosition = projection.zPosition;
  layer.transform = state.projectedTransform = projection.projectedTransform;
  layer.opacity = state.projectedOpacity = projection.projectedOpacity;
  layer.zPosition = z;
  if (setCenter)
    view.center = center;
}

- (void)applyRaster:(const skia::cpu::RasterOperation &)op token:(const skia::FrameHandle &)token
{
  NSNumber *key = @(op.tag);
  RCTSkiaRasterLayer *layer = _layers[key];
  if (!layer)
    _layers[key] = layer = [RCTSkiaRasterLayer layer];
  if (layer.superlayer != op.placement.owner.layer)
    [op.placement.owner.layer addSublayer:layer];
  layer->scene = token;
  layer.contents = (__bridge id)op.image.get();
  layer.rasterBounds = op.rasterBounds;
  layer.rasterRevision = op.revision;
  layer.rasterScale = op.scale;
  CGRect pixels = op.pixels, raster = op.rasterBounds;
  layer.contentsRect = CGRectMake((pixels.origin.x - raster.origin.x) / raster.size.width,
      (pixels.origin.y - raster.origin.y) / raster.size.height,
      pixels.size.width / raster.size.width, pixels.size.height / raster.size.height);
  CGRect points = CGRectApplyAffineTransform(pixels, CGAffineTransformMakeScale(1 / op.scale, 1 / op.scale));
  layer.anchorPoint = CGPointZero;
  layer.bounds = (CGRect){CGPointZero, points.size};
  layer.position = CGPointApplyAffineTransform(points.origin, op.world);
  layer.affineTransform = CGAffineTransformMake(op.world.a, op.world.b, op.world.c, op.world.d, 0, 0);
  layer.zPosition = op.placement.z;
  layer.opacity = op.placement.opacity;
  [self applyClips:op.placement.paths toLayer:layer local:op.placement.clipLocal];
}

- (void)updateAccessibility:(const std::vector<int32_t> &)entries root:(UIView *)root
{
  NSMutableDictionary *visible = [NSMutableDictionary new];
  for (const auto &node : skia::semantics(_surface, _host)) {
    CGRect frame =
        CGRectMake(node.bounds.origin.x, node.bounds.origin.y, node.bounds.size.width, node.bounds.size.height);
    if (!CGRectIntersectsRect(frame, root.bounds))
      continue;
    NSNumber *tag = @(node.tag);
    RCTSkiaAccessibilityElement *element = _elements[tag];
    if (!element)
      element = [[RCTSkiaAccessibilityElement alloc] initWithAccessibilityContainer:root];
    element.surface = _surface;
    element.nodeTag = node.tag;
    element.flags = node.flags;
    element.accessibilityLabel = @(node.label.c_str());
    element.accessibilityHint = @(node.hint.c_str());
    element.accessibilityIdentifier = @(node.identifier.c_str());
    UIAccessibilityTraits traits = RCTUIAccessibilityTraitsFromAccessibilityTraits(node.traits);
    if (node.flags & skia::Text)
      traits |= UIAccessibilityTraitStaticText;
    if (node.flags & skia::Disabled)
      traits |= UIAccessibilityTraitNotEnabled;
    if (node.flags & skia::Selected)
      traits |= UIAccessibilityTraitSelected;
    element.accessibilityTraits = traits;
    element.accessibilityFrameInContainerSpace = frame;
    visible[tag] = element;
  }
  NSMutableArray *ordered = [NSMutableArray new];
  for (size_t i = 1; i < entries.size(); i += skia::frameEntryWords(entries[i + 2])) {
    const int tag = entries[i + 1];
    if (visible[@(tag)])
      [ordered addObject:visible[@(tag)]];
    else if (skia::frameEntryMode(entries[i + 2]) == 2) {
      UIView *view = [_registry findComponentViewWithTag:tag];
      if (view)
        [ordered addObject:view];
    }
  }
  _elements = visible;
  if (![root.accessibilityElements isEqualToArray:ordered])
    root.accessibilityElements = ordered;
}

- (UIAccessibilityElement *)accessibilityElementForTag:(int)tag
{
  UIView *root = _root;
  if (!root)
    return nil;
  // An event can follow a mount before the next display link updates the accessibility container.
  [self updateAccessibility:skia::accessibilityFrame(_surface, _host) root:root];
  UIAccessibilityElement *element = _elements[@(tag)];
  if (!element && _contentScenes.count) {
    RCTSkiaScene *owner = [self sceneForVirtualTag:tag];
    if (owner && owner != self)
      return [owner accessibilityElementForTag:tag];
  }
  return element;
}

- (void)removeSceneClip:(CALayer *)layer
{
  if (![layer.mask isKindOfClass:RCTSkiaClipLayer.class])
    return;
  RCTSkiaClipLayer *clip = (RCTSkiaClipLayer *)layer.mask;
  CALayer *last = clip;
  while (last.mask && last.mask != clip.componentMask)
    last = last.mask;
  last.mask = nil;
  layer.mask = clip.componentMask;
}

- (void)applyClips:(NSArray<UIBezierPath *> *)clips toLayer:(CALayer *)layer local:(CGAffineTransform)local
{
  CGRect b = layer.bounds;
  NSMutableArray<UIBezierPath *> *paths = [NSMutableArray new];
  for (UIBezierPath *clip in clips) {
    UIBezierPath *path = [clip copy];
    [path applyTransform:local];
    // Ancestor clips are convex. The four corners suffice for full containment.
    if ([path containsPoint:CGPointMake(CGRectGetMinX(b), CGRectGetMinY(b))] &&
        [path containsPoint:CGPointMake(CGRectGetMaxX(b), CGRectGetMinY(b))] &&
        [path containsPoint:CGPointMake(CGRectGetMaxX(b), CGRectGetMaxY(b))] &&
        [path containsPoint:CGPointMake(CGRectGetMinX(b), CGRectGetMaxY(b))])
      continue;
    [paths addObject:path];
  }
  if (!paths.count) {
    [self removeSceneClip:layer];
    return;
  }
  [_frameClips addObject:layer];
  RCTSkiaClipLayer *old = (RCTSkiaClipLayer *)layer.mask;
  if ([old isKindOfClass:RCTSkiaClipLayer.class] && CGRectEqualToRect(old.frame, b) && paths.count == old.paths.count) {
    BOOL same = YES;
    for (NSUInteger i = 0; i < paths.count && same; ++i)
      same = CGPathEqualToPath(paths[i].CGPath, old.paths[i].CGPath);
    if (same)
      return;
  }
  [self removeSceneClip:layer];
  RCTSkiaClipLayer *first = [RCTSkiaClipLayer layer];
  first.paths = paths;
  first.componentMask = layer.mask;
  layer.mask = nil;
  CAShapeLayer *mask = first;
  for (UIBezierPath *path in paths) {
    mask.frame = b;
    mask.path = path.CGPath;
    if (path != paths.lastObject) {
      CAShapeLayer *next = [CAShapeLayer layer];
      mask.mask = next;
      mask = next;
    }
  }
  mask.mask = first.componentMask;
  layer.mask = first;
}

// A Fabric mount can move a control before the next display-link callback.
- (void)willMount
{
  ++_mountEpoch;
  [self willUpdateNativeGeometry];
  for (RCTSkiaScene *child in _contentScenes.allValues)
    [child willMount];
}

- (void)didMount
{
  [self updateContentHosts];
  [self didUpdateNativeGeometry];
  for (RCTSkiaScene *child in _contentScenes.allValues)
    [child didUpdateNativeGeometry];
  [self invalidate];
}

- (void)willUpdateNativeGeometry
{
  for (RCTSkiaNativeTouchGeometry *capture in _nativeInput)
    [capture restore];
}

- (void)didUpdateNativeGeometry
{
  for (RCTSkiaNativeTouchGeometry *capture in _nativeInput)
    [capture applyInRoot:_root];
}

- (void)endNativeTouches:(NSSet<UITouch *> *)touches
{
  if (touches == nil)
    [_nativeTouches removeAllObjects];
  else
    for (UITouch *touch in touches) {
      [_observedTouches removeObject:touch];
      [_nativeTouches removeObjectForKey:touch];
      [_touchFrames removeObjectForKey:touch];
    }
  // UIKit delivers control actions after recognizers see the same event.
  for (RCTSkiaNativeTouchGeometry *capture in _nativeInput.copy) {
    if (![[_nativeTouches.objectEnumerator allObjects] containsObject:capture]) {
      [capture restore];
      [_nativeInput removeObject:capture];
    }
  }
}

- (BOOL)suppressesTouch:(UITouch *)touch
{
  if ([_suppressedTouches containsObject:touch])
    return YES;
  if (touch.phase == UITouchPhaseBegan && ![_observedTouches containsObject:touch]) {
    [_observedTouches addObject:touch];
    if (![self frameAtTime:touch.timestamp]) {
      [_suppressedTouches addObject:touch];
      return YES;
    }
  }
  return NO;
}

- (void)quarantineInput
{
  [_publication enterUnknown];
  _latestInputGeometry.reset();
  [_touchFrames removeAllObjects];
  [self cancelActiveInput];
  // UIKit keeps a recognized gesture alive until its last finger lifts. Give
  // touches beginning after recovery an independent cancellation lifecycle.
  if (_nativeCancellation.retired && _root)
    [self installNativeCancellationRecognizer];
}

- (void)cancelActiveInput
{
  NSSet<UITouch *> *touches = [NSSet setWithArray:_observedTouches.allObjects];
  for (UITouch *touch in touches)
    [_suppressedTouches addObject:touch];
  for (UIView *view = _root; view; view = view.superview)
    for (UIGestureRecognizer *recognizer in view.gestureRecognizers)
      if ([recognizer isKindOfClass:RCTSurfaceTouchHandler.class])
        [(RCTSurfaceTouchHandler *)recognizer cancelSceneTouches:touches];
  [_nativeCancellation cancelActiveTouches];
  if (_embeddedDragging) {
    skia::touch(_surface, _host, skia::TouchPhase::Cancel, {}, {}, CACurrentMediaTime() * 1000);
    _embeddedDragging = NO;
  }
}

- (void)observeNativeTouches:(NSSet<UITouch *> *)touches
{
  for (UITouch *touch in touches) {
    for (RCTSkiaNativeTouchGeometry *capture in _nativeInput) {
      if (touch.view == capture.view || [touch.view isDescendantOfView:capture.view]) {
        [_nativeTouches setObject:capture forKey:touch];
        [capture applyInRoot:_root];
        break;
      }
    }
  }
}

- (void)captureView:(UIView *)view target:(const skia::TouchTarget &)target touch:(UITouch *)touch
{
  for (RCTSkiaNativeTouchGeometry *active in _nativeInput)
    if (active.view == view) {
      if (touch)
        [_nativeTouches setObject:active forKey:touch];
      return;
    }
  const auto &m = target.pageToLocal;
  const simd_double3x3 pageToLocal = simd_matrix(
      simd_make_double3(m[0], m[3], m[6]), simd_make_double3(m[1], m[4], m[7]), simd_make_double3(m[2], m[5], m[8]));
  RCTSkiaNativeTouchGeometry *capture = [[RCTSkiaNativeTouchGeometry alloc] initWithView:view
                                                                             localToRoot:simd_inverse(pageToLocal)];
  [_nativeInput addObject:capture];
  if (touch)
    [_nativeTouches setObject:capture forKey:touch];
  [capture applyInRoot:_root];
  // Some hit tests (for example accessibility queries) never start a stream.
  __weak RCTSkiaScene *owner = self;
  dispatch_async(dispatch_get_main_queue(), ^{
    RCTSkiaScene *scene = owner;
    if (scene && ![[scene->_nativeTouches.objectEnumerator allObjects] containsObject:capture]) {
      [capture restore];
      [scene->_nativeInput removeObject:capture];
    }
  });
}

- (RCTSkiaInputFrame *)frameAtTime:(CFTimeInterval)time
{
  RCTSkiaInputFrame *selected = [_publication publishedReceiptAtTime:time].frame;
  return selected && selected->mountEpoch == _mountEpoch &&
      selected->geometry == _latestInputGeometry ? selected : nil;
}

- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event defaultView:(UIView *)view
{
  UITouch *finger = nil;
  for (UITouch *touch in event.allTouches) {
    if (touch.phase == UITouchPhaseBegan && CGPointEqualToPoint([touch locationInView:_root], point)) {
      finger = touch;
      break;
    }
  }
  RCTSkiaInputFrame *frame = finger ? [_touchFrames objectForKey:finger] : nil;
  if (!frame)
    frame = event.timestamp > 0 ? [self frameAtTime:(finger ? finger.timestamp : event.timestamp)]
                                : [self frameAtTime:CACurrentMediaTime()];
  if (!frame)
    return _root;
  const auto target = skia::resolveTouchTarget(_surface, _host, {point.x, point.y}, frame->geometry);
  if (target.kind == skia::TouchTargetKind::Virtual || target.kind == skia::TouchTargetKind::Retired) {
    if (finger)
      [_touchFrames setObject:frame forKey:finger];
    return _root;
  }
  if (target.kind == skia::TouchTargetKind::Embedded) {
    UIView *native = [_registry findComponentViewWithTag:target.tag];
    if ([native isDescendantOfView:_root]) {
      CGPoint local = CGPointMake(target.localPoint.x, target.localPoint.y);
      local.x += native.bounds.origin.x;
      local.y += native.bounds.origin.y;
      UIView *child = [native hitTest:local withEvent:event];
      if (child) {
        if (event.type == UIEventTypeTouches && event.timestamp > 0)
          [self captureView:native target:target touch:finger];
        return child;
      }
    }
  }
  return view;
}

- (BOOL)beginVirtualTouch:(UITouch *)touch pagePoint:(CGPoint)page
{
  RCTSkiaInputFrame *frame = [_touchFrames objectForKey:touch] ?: [self frameAtTime:touch.timestamp];
  [_touchFrames removeObjectForKey:touch];
  if (!frame)
    return NO;
  CGPoint point = [touch locationInView:_root];
  CGPoint screen = [touch locationInView:nil];
  return skia::touch(
             _surface,
             _host,
             skia::TouchPhase::Start,
             {point.x, point.y},
             {screen.x, screen.y},
             touch.timestamp * 1000,
             false,
             frame->geometry,
             {page.x, page.y}) != skia::TouchResult::Ignored;
}

- (void)displaySurface
{
  [self displayFrame];
  for (RCTSkiaScene *child in _contentScenes.allValues)
    [child displayFrame];
}

- (void)displayFrame
{
  _displayLink.paused = YES;
  UIView *root = _root;
  if (!root)
    return;
  // Native pagers can retain an unmounted page between presentations.
  if (_scrollViewport && !root.window) {
    [_metal removeLayers];
    [self removeRasterLayers];
    [self quarantineInput];
    return;
  }
  skia::HitFrameHandle geometry;
  skia::FrameHandle token;
  auto entries = skia::frame(_surface, _host, geometry, token);
  if (!skia::sameFrameScene(_sceneToken, token)) {
    if (_sceneToken)
      [self quarantineInput];
    [_publication changeOwnerEpoch:++_ownerEpoch];
  }
  _sceneToken = token;
  auto fail = [&] {
    [self quarantineInput];
    [_metal discardPrepared];
  };
  if (entries.empty()) {
    fail();
    return;
  }
  NSMutableDictionary *views = [NSMutableDictionary new];
  for (size_t i = 1; i + 2 < entries.size();) {
    int tag = entries[i + 1];
    UIView *view = [_registry findComponentViewWithTag:tag];
    if (view)
      views[@(tag)] = view;
    // Opaque native islands own their subtree. Its views may belong to a
    // different content host and must not participate in this proxy tree.
    i = view && skia::frameEntryMode(entries[i + 2]) == 2 ? static_cast<size_t>(entries[i]) : i + skia::frameEntryWords(entries[i + 2]);
  }
  const uint64_t mountEpoch = _mountEpoch;
  skia::composition::Backend backend;
  backend.current = [self, token, mountEpoch] {
    return mountEpoch == self->_mountEpoch && skia::frameStatus(self->_surface, self->_host, token) == skia::FrameStatus::Current;
  };
  backend.nativeState = [&](UIView *view) -> std::optional<skia::composition::NativeState> {
    RCTSkiaNativeLayerState *state = [_nativeLayers objectForKey:view.layer];
    if (!state)
      return std::nullopt;
    return skia::composition::NativeState{state.transform, state.projectedTransform, state.opacity,
        state.projectedOpacity, state.zPosition};
  };
  CGFloat scale = root.window.screen.scale ?: UIScreen.mainScreen.scale;
  auto plan = skia::composition::FrameDrawPlan::capture(_surface, _host, token, entries, root, views,
      _nativeInput, _scrollViewport ? [_scrollViewport rasterBounds] : root.bounds, scale, backend);
  if (!plan) {
    fail();
    return;
  }
  RCTSkiaInputFrame *frame = [RCTSkiaInputFrame new];
  frame->geometry = geometry;
  frame->mountEpoch = _mountEpoch;
  RCTSkiaInputReceipt *receipt = [_publication prepareFrame:frame];
  // Limit the drawable working set per scene, including transparent gaps.
  auto batches = _metal && root.window ? plan->metalBatches(16, skia::composition::kMetalTargetBudget) : std::nullopt;
  BOOL warmNewLayout = !_needsCPURecovery && batches && !batches->empty() && ![_metal hasMatchingLayers:*batches];
  BOOL metal = !_needsCPURecovery && batches && [_metal prepareFrame:*plan batches:*batches] &&
      [_publication submitMetal:receipt];
  // A skipped drawable can leave a static scene on CPU after budget pressure clears.
  // Give the warmed layer one more display tick, even without a new mount.
  BOOL retryAfterRecovery = _needsCPURecovery && !_retriedMetalRecovery && batches && batches->size() == 1;
  _needsCPURecovery = NO;
  std::unique_ptr<skia::cpu::FramePlan> cpu;
  if (!metal) {
    [_metal discardPrepared];
    skia::cpu::Backend resources;
    resources.cache = [&](int tag) -> std::optional<skia::cpu::CacheRecord> {
      RCTSkiaRasterLayer *layer = _layers[@(tag)];
      CGImageRef image = (__bridge CGImageRef)layer.contents;
      if (!image)
        return std::nullopt;
      return skia::cpu::CacheRecord{layer->scene, layer.rasterRevision, layer.rasterScale, layer.rasterBounds,
          skia::cpu::Image(CGImageRetain(image), CGImageRelease)};
    };
    cpu = skia::cpu::FramePlan::prepareFromIR(*plan, resources);
    if (!cpu) {
      fail();
      return;
    }
  }

  NSMutableSet *live = [NSMutableSet new];
  BOOL geometryRestored = NO;
  auto restore = [&] {
    if (!geometryRestored) {
      [self willUpdateNativeGeometry];
      geometryRestored = YES;
    }
  };
  [CATransaction begin];
  [CATransaction setDisableActions:YES];
  _frameClips = [NSHashTable weakObjectsHashTable];
  auto applyNative = [&](const auto &native, NSArray *paths) {
    [self applyNative:native.state view:native.view z:native.placement.z center:native.center setCenter:native.setCenter];
    if (native.placement.applyClip)
      [self applyClips:paths toLayer:native.view.layer local:native.placement.clipLocal];
  };
  if (metal) {
    if (!plan->isCurrent()) {
      _frameClips = nil;
      [CATransaction commit];
      fail();
      return;
    }
    restore();
    for (const auto &op : plan->operations())
      if (auto native = std::get_if<skia::composition::NativeOperation>(&op))
        applyNative(*native, native->placement.paths.copyPaths());
  } else {
    bool applied = cpu->visit([&](const skia::cpu::Operation &op) {
      restore();
      if (auto native = std::get_if<skia::cpu::NativeOperation>(&op)) {
        applyNative(*native, native->placement.paths);
      } else {
        const auto &raster = std::get<skia::cpu::RasterOperation>(op);
        [self applyRaster:raster token:token];
        [live addObject:@(raster.tag)];
      }
    });
    if (!applied) {
      _frameClips = nil;
      [CATransaction commit];
      fail();
      return;
    }
    restore();
    if (batches)
      [_metal warmLayers:*batches];
    else
      [_metal removeLayers];
  }
  for (NSNumber *tag in _layers.allKeys) {
    if (![live containsObject:tag]) {
      [_layers[tag] removeFromSuperlayer];
      [_layers removeObjectForKey:tag];
    }
  }
  for (CALayer *old in _clippedLayers)
    if (![_frameClips containsObject:old])
      [self removeSceneClip:old];
  _clippedLayers = _frameClips;
  _frameClips = nil;
  [self didUpdateNativeGeometry];
  if (metal) {
    __weak RCTSkiaScene *weakSelf = self;
    void (^feedback)(CFTimeInterval) = ^(CFTimeInterval time) {
      RCTSkiaScene *scene = weakSelf;
      if (!scene || [scene->_publication publicationForReceipt:receipt] != RCTSkiaInputPublicationMetalPending)
        return;
      if (![scene->_publication presentMetal:receipt atTime:time]) {
        [scene quarantineInput];
        scene->_needsCPURecovery = YES;
        [scene invalidate];
      } else {
        scene->_retriedMetalRecovery = NO;
      }
    };
    [_metal presentPrepared:feedback];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{ feedback(0); });
  }
  [CATransaction commit];
  if (!metal) {
    [_publication retireMetalSubmissions];
    [_publication applyCPU:receipt atTime:CACurrentMediaTime()];
  }
  _latestInputGeometry = geometry;
  os_signpost_event_emit(
      renderLog(),
      OS_SIGNPOST_ID_EXCLUSIVE,
      "Present frame",
      "surface=%d backend=%{public}s",
      _surface,
      metal ? "metal" : "cpu");
  [self updateAccessibility:entries root:root];
  if (retryAfterRecovery)
    _retriedMetalRecovery = YES;
  if (warmNewLayout || retryAfterRecovery)
    [self invalidate];
  if (entries.front())
    _displayLink.paused = NO;
}
@end
