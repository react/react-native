/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTSkiaMetalRenderer.h"

#ifdef RCT_SKIA_METAL
#import "RCTSkiaMetalBudget.h"
#import <IOSurface/IOSurfaceRef.h>
#import <Metal/Metal.h>
#import <os/signpost.h>
#import <QuartzCore/CAMetalLayer.h>
#import <TargetConditionals.h>
#import <react/renderer/components/text/SkiaSurface.h>

#include <folly/ScopeGuard.h>
#include <react/renderer/components/text/SkiaRasterCharge.h>
#include <utility>
#include <vector>
// The prebuilt Skia library uses its release ABI in every app configuration.
#define SK_RELEASE 1
#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkMatrix.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/gpu/ganesh/GrBackendSurface.h"
#include "include/gpu/ganesh/GrDirectContext.h"
#include "include/gpu/ganesh/SkSurfaceGanesh.h"
#include "include/gpu/ganesh/mtl/GrMtlBackendContext.h"
#include "include/gpu/ganesh/mtl/GrMtlBackendSurface.h"
#include "include/gpu/ganesh/mtl/GrMtlDirectContext.h"

namespace {
using namespace facebook::react::skia::composition;
SkPath skPath(CGPathRef path)
{
  SkPathBuilder builder;
  CGPathApply(path, &builder, [](void *context, const CGPathElement *element) {
    auto &p = *static_cast<SkPathBuilder *>(context);
    auto *pts = element->points;
    switch (element->type) {
      case kCGPathElementMoveToPoint:
        p.moveTo(pts[0].x, pts[0].y);
        break;
      case kCGPathElementAddLineToPoint:
        p.lineTo(pts[0].x, pts[0].y);
        break;
      case kCGPathElementAddQuadCurveToPoint:
        p.quadTo(pts[0].x, pts[0].y, pts[1].x, pts[1].y);
        break;
      case kCGPathElementAddCurveToPoint:
        p.cubicTo(pts[0].x, pts[0].y, pts[1].x, pts[1].y, pts[2].x, pts[2].y);
        break;
      case kCGPathElementCloseSubpath:
        p.close();
        break;
    }
  });
  return builder.detach();
}

bool drawBatch(const FrameDrawPlan &plan, const MetalBatch &batch, SkCanvas &canvas, bool hasDamageClip)
{
  for (auto index : batch.draws) {
    const auto &draw = std::get<DrawOperation>(plan.operations()[index]);
    SkAutoCanvasRestore restore(&canvas, true);
    auto clip = draw.visible;
    canvas.clipRect(SkRect::MakeXYWH(clip.origin.x, clip.origin.y, clip.size.width, clip.size.height));
    if (hasDamageClip && canvas.isClipEmpty())
      continue;
    for (UIBezierPath *path in draw.placement.paths.copyPaths())
      canvas.clipPath(skPath(path.CGPath), true);
    auto t = draw.world;
    canvas.concat(SkMatrix::MakeAll(t.a, t.c, t.tx, t.b, t.d, t.ty, 0, 0, 1));
    if (draw.placement.opacity < 1)
      canvas.saveLayerAlphaf(nullptr, draw.placement.opacity);
    if (!facebook::react::skia::drawNode(plan.surface(), draw.tag, draw.revision, canvas, plan.token()))
      return false;
  }
  return true;
}
} // namespace

namespace {
struct PreparedDrawable {
  id<CAMetalDrawable> drawable;
  RCTSkiaMetalReservation *reservation;
};
} // namespace

// The frame retains each target through the synchronous blit. Ganesh separately
// retains it until the flush finishes, including when preparation exits early.
@interface RCTSkiaMetalTarget : RCTSkiaMetalReservation {
 @public
  std::optional<MetalFrameContents> contents;
}
@property (nonatomic, strong) id<MTLTexture> texture;
- (GrFlushInfo)flushInfo;
@end

@implementation RCTSkiaMetalTarget
- (GrFlushInfo)flushInfo
{
  [self beginTargetFlush];
  GrFlushInfo info;
  info.fFinishedContext = (__bridge_retained void *)self;
  info.fFinishedProc = [](void *target) { CFRelease(target); };
  return info;
}

@end

// Scene mounting and drawing run on the main queue. Each scene owns its
// composition layers; their GPU resources can share the same command queue.
@interface RCTSkiaMetalRenderer (TargetCache)
- (void)discardRetainedTarget;
@end

@interface RCTSkiaMetalContext : NSObject {
 @public
  NSHashTable<RCTSkiaMetalRenderer *> *renderers;
  id<MTLCommandQueue> queue;
  sk_sp<GrDirectContext> ganesh;
 @private
  size_t _ganeshCacheBytes;
  id _memoryWarningObserver;
  id _backgroundObserver;
}
+ (instancetype)sharedContext;
- (BOOL)ensureContext;
- (void)updateCacheBytes;
@end

@implementation RCTSkiaMetalContext
- (void)updateCacheBytes
{
  size_t bytes = 0;
  ganesh->getResourceCacheUsage(nullptr, &bytes);
  facebook::react::skia::detail::updateGaneshCacheBytes(_ganeshCacheBytes, bytes);
  _ganeshCacheBytes = bytes;
}

- (BOOL)createContextWithDevice:(id<MTLDevice>)device
{
  id<MTLCommandQueue> commandQueue = [device newCommandQueue];
  if (!commandQueue)
    return NO;
  GrMtlBackendContext backend;
  backend.fDevice.retain((__bridge GrMTLHandle)device);
  backend.fQueue.retain((__bridge GrMTLHandle)commandQueue);
  auto context = GrDirectContexts::MakeMetal(backend);
  if (!context)
    return NO;
  ganesh = std::move(context);
  [self updateCacheBytes];
  queue = commandQueue;
  return YES;
}

- (BOOL)ensureContext
{
  if (!ganesh->abandoned())
    return YES;
  // Cached damage histories on every surface describe work from the lost context.
  for (RCTSkiaMetalRenderer *renderer in renderers)
    [renderer discardRetainedTarget];
  return [self createContextWithDevice:queue.device];
}

+ (instancetype)sharedContext
{
  static __weak RCTSkiaMetalContext *shared;
  RCTSkiaMetalContext *result = shared;
  if (result)
    return result;
  result = [self new];
  if (![result createContextWithDevice:MTLCreateSystemDefaultDevice()])
    return nil;
  result->renderers = [NSHashTable weakObjectsHashTable];
  __weak RCTSkiaMetalContext *weakContext = result;
  void (^purge)(NSNotification *) = ^(NSNotification *) {
    RCTSkiaMetalContext *context = weakContext;
    if (context) {
      for (RCTSkiaMetalRenderer *renderer in context->renderers)
        [renderer discardRetainedTarget];
      context->ganesh->checkAsyncWorkCompletion();
      context->ganesh->freeGpuResources();
      [context updateCacheBytes];
    }
  };
  NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
  result->_memoryWarningObserver = [center addObserverForName:UIApplicationDidReceiveMemoryWarningNotification
                                                       object:nil
                                                        queue:NSOperationQueue.mainQueue
                                                   usingBlock:purge];
  result->_backgroundObserver = [center addObserverForName:UIApplicationDidEnterBackgroundNotification
                                                    object:nil
                                                     queue:NSOperationQueue.mainQueue
                                                usingBlock:purge];
  shared = result;
  return result;
}

- (void)dealloc
{
  NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
  if (_memoryWarningObserver)
    [center removeObserver:_memoryWarningObserver];
  if (_backgroundObserver)
    [center removeObserver:_backgroundObserver];
  ganesh.reset();
  facebook::react::skia::detail::updateGaneshCacheBytes(_ganeshCacheBytes, 0);
}
@end

#endif

@implementation RCTSkiaMetalRenderer {
#ifdef RCT_SKIA_METAL
  RCTSkiaMetalContext *_backend;
  RCTSkiaMetalSurfaceBudget *_surfaceBudget;
  NSMutableArray<CAMetalLayer *> *_layers;
  uint64_t _presentationGeneration;
  BOOL _firstDrawableSkipped;
  RCTSkiaMetalTarget *_retainedTarget;
  uint64_t _cacheGeneration;
  CFTimeInterval _idleDeadline;
  BOOL _expiryScheduled;
  std::vector<PreparedDrawable> _prepared;
  id<MTLCommandBuffer> _presentation;
#endif
}

+ (instancetype)renderer
{
  return [self rendererSharingSurfaceWith:nil];
}

+ (instancetype)rendererSharingSurfaceWith:(RCTSkiaMetalRenderer *)parent
{
#ifdef RCT_SKIA_METAL
  RCTSkiaMetalContext *backend = [RCTSkiaMetalContext sharedContext];
  if (!backend)
    return nil;
  RCTSkiaMetalRenderer *renderer = [self new];
  renderer->_backend = backend;
  [backend->renderers addObject:renderer];
  renderer->_surfaceBudget = parent ? parent->_surfaceBudget : [RCTSkiaMetalSurfaceBudget new];
  renderer->_layers = [NSMutableArray new];
  return renderer;
#else
  return nil;
#endif
}

- (BOOL)hasMatchingLayers:(const std::vector<facebook::react::skia::composition::MetalBatch> &)batches
{
#ifdef RCT_SKIA_METAL
  if (batches.empty() || batches.size() != _layers.count)
    return NO;
  for (size_t index = 0; index < batches.size(); ++index) {
    const auto &batch = batches[index];
    CAMetalLayer *layer = _layers[index];
    if (layer.superlayer != batch.owner.layer || layer.zPosition != batch.z ||
        layer.presentsWithTransaction == batch.independent ||
        !CGRectEqualToRect(layer.frame, batch.frame) || !CGSizeEqualToSize(layer.drawableSize, batch.pixels))
      return NO;
  }
  return YES;
#else
  return NO;
#endif
}

- (void)warmLayers:(const std::vector<facebook::react::skia::composition::MetalBatch> &)batches
{
#ifdef RCT_SKIA_METAL
  // Recreating an empty layer after its first drawable was skipped can repeat
  // the same startup failure on every CPU recovery frame.
  if (_firstDrawableSkipped && [self hasMatchingLayers:batches])
    return;
  [self removeLayers];
  for (const auto &batch : batches) {
    CAMetalLayer *layer = [CAMetalLayer layer];
    layer.device = _backend->queue.device;
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    layer.framebufferOnly = NO;
    layer.opaque = NO;
    layer.presentsWithTransaction = !batch.independent;
    layer.frame = batch.frame;
    layer.zPosition = batch.z;
    layer.drawableSize = batch.pixels;
    [batch.owner.layer addSublayer:layer];
    [_layers addObject:layer];
  }
#endif
}

#ifdef RCT_SKIA_METAL
// Transfer the existing charge only after the blit completed. Eviction can
// leave another owner holding the texture until its flush or frame retires.
- (void)setRetainedTarget:(RCTSkiaMetalTarget *)target
{
  facebook::react::skia::replaceCachedMetalTargetBytes(_retainedTarget.bytes, target.bytes);
  _retainedTarget = target;
}

- (void)dealloc
{
  if (_retainedTarget)
    facebook::react::skia::replaceCachedMetalTargetBytes(_retainedTarget.bytes, 0);
}

- (void)discardRetainedTarget
{
  ++_cacheGeneration;
  if (_retainedTarget)
    [self setRetainedTarget:nil];
}

// Schedule one main-queue check per active renderer. Reuse extends its deadline.
// Releasing the target also wakes shared raster-budget waiters.
- (void)scheduleTargetExpiry
{
  if (_expiryScheduled || !_retainedTarget)
    return;
  CFTimeInterval remaining = _idleDeadline - CACurrentMediaTime();
  if (remaining <= 0) {
    [self discardRetainedTarget];
    return;
  }
  _expiryScheduled = YES;
  __weak RCTSkiaMetalRenderer *weakSelf = self;
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(remaining * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
    RCTSkiaMetalRenderer *renderer = weakSelf;
    if (renderer) {
      renderer->_expiryScheduled = NO;
      [renderer scheduleTargetExpiry];
    }
  });
}

- (BOOL)canFitAfterReclamation:(size_t)bytes keepingCachedBytes:(size_t)cachedBytes
{
  auto reclaimed = facebook::react::skia::rasterWorkingSet();
  if (bytes <= reclaimed.availableBytes())
    return YES;
  reclaimed.cachedMetalTargetBytes = cachedBytes;
  const auto purgeable = _backend->ganesh->getResourceCachePurgeableBytes();
  reclaimed.ganeshCacheBytes -= std::min<uint64_t>(purgeable, reclaimed.ganeshCacheBytes);
  return bytes <= reclaimed.availableBytes();
}

- (BOOL)canReleaseSurfaceShare
{
  size_t cachedBytes = 0;
  for (RCTSkiaMetalRenderer *renderer in _backend->renderers) {
    if (renderer->_surfaceBudget == _surfaceBudget)
      cachedBytes += renderer->_retainedTarget.bytes;
  }
  return [_surfaceBudget holdsOnlyBytes:cachedBytes];
}

- (BOOL)makeRoomForBytes:(size_t)bytes
{
  using facebook::react::skia::availableRasterBytes;
  auto fits = [&] { return bytes <= [_surfaceBudget surfaceRoom] && bytes <= availableRasterBytes(); };
  if (fits())
    return YES;
  if (![self canFitAfterReclamation:bytes keepingCachedBytes:_retainedTarget.bytes])
    return NO;
  if (bytes > [_surfaceBudget surfaceRoom]) {
    // A peer can increase our share only by releasing its entire surface charge.
    for (RCTSkiaMetalRenderer *renderer in _backend->renderers) {
      if (renderer == self || !renderer->_retainedTarget)
        continue;
      if (renderer->_surfaceBudget != _surfaceBudget && ![renderer canReleaseSurfaceShare])
        continue;
      [renderer discardRetainedTarget];
      if (bytes <= [_surfaceBudget surfaceRoom])
        break;
    }
    if (bytes > [_surfaceBudget surfaceRoom])
      return NO;
    if (bytes <= availableRasterBytes())
      return YES;
  }
  for (RCTSkiaMetalRenderer *renderer in _backend->renderers) {
    if (renderer == self || !renderer->_retainedTarget)
      continue;
    [renderer discardRetainedTarget];
    if (fits())
      return YES;
  }

  if (bytes > [_surfaceBudget surfaceRoom])
    return NO;
  size_t room = availableRasterBytes();
  if (bytes <= room)
    return YES;
  const auto purgeable = _backend->ganesh->getResourceCachePurgeableBytes();
  if (bytes - room > purgeable)
    return NO;
  // At zero headroom required allocations may already exceed the soft limit.
  _backend->ganesh->purgeUnlockedResources(room ? bytes - room : purgeable, true);
  [_backend updateCacheBytes];
  return fits();
}
#endif

- (BOOL)prepareFrame:(const facebook::react::skia::composition::FrameDrawPlan &)plan
             batches:(const std::vector<facebook::react::skia::composition::MetalBatch> &)batches
{
#ifdef RCT_SKIA_METAL
  [self discardPrepared];
  if (!plan.isCurrent() || ![self hasMatchingLayers:batches] || ![_backend ensureContext])
    return NO;
  const uint64_t generation = _cacheGeneration;
  _backend->ganesh->checkAsyncWorkCompletion();
  [_backend updateCacheBytes];
  if (batches.size() > 1) {
    // All drawables and their private BGRA targets coexist until the final blit.
    // Only single-layer frames can reuse an already charged staging texture.
    size_t payload = 0;
    for (const auto &batch : batches) {
      const double bytes = batch.pixels.width * batch.pixels.height * 8;
      if (!(bytes > 0 && bytes <= kMetalTargetBudget - payload))
        return NO;
      payload += static_cast<size_t>(bytes);
    }
    if (![self canFitAfterReclamation:payload keepingCachedBytes:0])
      return NO;
  }
  std::vector<PreparedDrawable> drawables;
  drawables.reserve(batches.size());
  for (size_t index = 0; index < batches.size(); ++index) {
    const auto &batch = batches[index];
    if (![self makeRoomForBytes:batch.pixels.width * batch.pixels.height * 4])
      return NO;
    CAMetalLayer *layer = _layers[index];
    id<CAMetalDrawable> drawable = [layer nextDrawable];
    if (!drawable || drawable.texture.width != batch.pixels.width || drawable.texture.height != batch.pixels.height)
      return NO;
    id<MTLTexture> texture = drawable.texture;
    size_t bytes = texture.allocatedSize;
    // A layer-backed texture can report zero even though its IOSurface has storage.
    if (!bytes && texture.iosurface)
      bytes = IOSurfaceGetAllocSize(texture.iosurface);
    if (![self makeRoomForBytes:bytes])
      return NO;
    RCTSkiaMetalReservation *reservation = [[RCTSkiaMetalReservation alloc] initWithBytes:bytes budget:_surfaceBudget];
    if (!reservation)
      return NO;
    drawables.push_back({drawable, reservation});
  }

  // Keep Skia work away from the display buffers until every batch is ready.
  __attribute__((objc_precise_lifetime)) NSMutableArray<RCTSkiaMetalTarget *> *targets = [NSMutableArray new];
  // Only keep a bounded private staging texture for a single independent layer.
  const BOOL cacheable = batches.size() == 1 && batches.front().independent &&
      batches.front().pixels.width * batches.front().pixels.height <= 1024 * 1024;
  for (size_t index = 0; index < batches.size(); ++index) {
    const auto &batch = batches[index];
    // Reconcile after this batch's wrapped surfaces leave scope, including on early return.
    auto reconcile = folly::makeGuard([backend = _backend] { [backend updateCacheBytes]; });
    id<CAMetalDrawable> drawable = drawables[index].drawable;
    GrMtlTextureInfo info;
    RCTSkiaMetalTarget *allocation = _retainedTarget;
    if (_retainedTarget)
      [self setRetainedTarget:nil];
    if (!cacheable || allocation.texture.width != drawable.texture.width ||
        allocation.texture.height != drawable.texture.height)
      allocation = nil;
    if (!allocation) {
      MTLTextureDescriptor *descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
          width:drawable.texture.width height:drawable.texture.height mipmapped:NO];
      descriptor.storageMode = MTLStorageModePrivate;
      descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
      id<MTLDevice> device = _backend->queue.device;
      size_t heapBytes = [device heapTextureSizeAndAlignWithDescriptor:descriptor].size;
      size_t estimate = heapBytes ?: descriptor.width * descriptor.height * 4;
      if (![self makeRoomForBytes:estimate])
        return NO;
      allocation = [[RCTSkiaMetalTarget alloc] initWithBytes:estimate budget:_surfaceBudget];
      if (!allocation)
        return NO;
      allocation.texture = [device newTextureWithDescriptor:descriptor];
      if (!allocation.texture)
        return NO;
      // Standalone textures can cost more than their Metal heap estimate.
      size_t actual = allocation.texture.allocatedSize ?: heapBytes;
      if (!actual)
        return NO;
      if (actual > estimate && ![self makeRoomForBytes:actual - estimate])
        return NO;
      if (![allocation resizeToBytes:actual])
        return NO;
    }
    [targets addObject:allocation];
    info.fTexture.retain((__bridge GrMTLHandle)allocation.texture);
    auto target = GrBackendRenderTargets::MakeMtl(
        static_cast<int>(drawable.texture.width), static_cast<int>(drawable.texture.height), info);
    auto gpu = SkSurfaces::WrapBackendRenderTarget(_backend->ganesh.get(), target, kTopLeft_GrSurfaceOrigin,
        kBGRA_8888_SkColorType, SkColorSpace::MakeSRGB(), nullptr);
    if (!gpu)
      return NO;
    auto &canvas = *gpu->getCanvas();
    bool hasDamageClip = false;
    if (cacheable) {
      auto next = plan.metalContents(batch);
      const auto &previous = allocation->contents;
      if (previous && next && previous->scale == next->scale && CGRectEqualToRect(previous->frame, next->frame) &&
          facebook::react::skia::sameFrameScene(previous->token, next->token)) {
        CGRect pixels = previous->changedPixels(*next);
        hasDamageClip = true;
        canvas.clipRect(SkRect::MakeXYWH(pixels.origin.x, pixels.origin.y, pixels.size.width, pixels.size.height));
      }
      // On any subsequent failure this allocation never returns to the cache.
      allocation->contents = std::move(next);
    }
    canvas.clear(SK_ColorTRANSPARENT);
    canvas.scale(plan.scale(), plan.scale());
    canvas.translate(-batch.frame.origin.x, -batch.frame.origin.y);
    bool complete = drawBatch(plan, batch, canvas, hasDamageClip);
    auto flush = _backend->ganesh->flush(gpu.get(), [allocation flushInfo]);
    bool submitted = _backend->ganesh->submit();
    if (!complete || !flush.fSuccess || !submitted)
      return NO;
  }
  // Check the actual copies. Completing these commands does not provide the
  // execution result of Ganesh's separate submissions or a presentation time.
  id<MTLCommandBuffer> copies = [_backend->queue commandBuffer];
  id<MTLBlitCommandEncoder> encoder = [copies blitCommandEncoder];
  if (!encoder)
    return NO;
  for (NSUInteger index = 0; index < targets.count; ++index)
    [encoder copyFromTexture:targets[index].texture toTexture:drawables[index].drawable.texture];
  [encoder endEncoding];
  [copies commit];
  static os_log_t timingLog = os_log_create("org.reactnative.fabric", "Skia");
  os_signpost_id_t interval = os_signpost_id_generate(timingLog);
  os_signpost_interval_begin(timingLog, interval, "Metal copy wait");
  [copies waitUntilCompleted];
  os_signpost_interval_end(timingLog, interval, "Metal copy wait");
  _backend->ganesh->checkAsyncWorkCompletion();
  [_backend updateCacheBytes];
  if (copies.status != MTLCommandBufferStatusCompleted || !plan.isCurrent())
    return NO;
  if (batches.front().independent) {
    _presentation = [_backend->queue commandBuffer];
    if (!_presentation)
      return NO;
  }
  if (cacheable && generation == _cacheGeneration) {
    [targets.firstObject reuseCompletedTarget];
    [self setRetainedTarget:targets.firstObject];
    _idleDeadline = CACurrentMediaTime() + 0.5;
    [self scheduleTargetExpiry];
  }
  _prepared = std::move(drawables);
  return YES;
#else
  return NO;
#endif
}

- (void)presentPrepared:(void (^)(CFTimeInterval))presented
{
#ifdef RCT_SKIA_METAL
  auto drawables = std::exchange(_prepared, {});
#if !TARGET_OS_SIMULATOR
  const uint64_t generation = ++_presentationGeneration;
  const BOOL firstSingleDrawable = drawables.size() == 1 && drawables.front().drawable.drawableID == 0;
  _firstDrawableSkipped = NO;
  __weak RCTSkiaMetalRenderer *weakSelf = self;
  __block NSUInteger remaining = drawables.size();
  __block CFTimeInterval earliest = DBL_MAX;
  __block CFTimeInterval latest = 0;
  for (const auto &item : drawables) {
    RCTSkiaMetalReservation *reservation = item.reservation;
    [reservation beginPresentation];
    [item.drawable addPresentedHandler:^(id<MTLDrawable> completed) {
      [reservation relinquish];
      CFTimeInterval time = completed.presentedTime;
      dispatch_async(dispatch_get_main_queue(), ^{
        if (firstSingleDrawable && time == 0) {
          RCTSkiaMetalRenderer *renderer = weakSelf;
          if (renderer && renderer->_presentationGeneration == generation)
            renderer->_firstDrawableSkipped = YES;
        }
        earliest = MIN(earliest, time);
        latest = MAX(latest, time);
        if (--remaining == 0)
          presented(earliest > 0 && earliest == latest ? latest : 0);
      });
    }];
  }
#endif
  if (_presentation) {
#if TARGET_OS_SIMULATOR
    RCTSkiaMetalReservation *reservation = drawables.front().reservation;
    [reservation beginPresentation];
    [_presentation addCompletedHandler:^(id<MTLCommandBuffer>) { [reservation relinquish]; }];
#endif
    [_presentation presentDrawable:drawables.front().drawable];
    [_presentation commit];
    _presentation = nil;
  } else {
    for (const auto &item : drawables)
      [item.drawable present];
  }
#if TARGET_OS_SIMULATOR
  presented(0);
#endif
#endif
}

- (void)discardPrepared
{
#ifdef RCT_SKIA_METAL
  _prepared.clear();
  _presentation = nil;
#endif
}

- (void)removeLayers
{
#ifdef RCT_SKIA_METAL
  [self discardRetainedTarget];
  ++_presentationGeneration;
  _firstDrawableSkipped = NO;
  for (CAMetalLayer *layer in _layers)
    [layer removeFromSuperlayer];
  [_layers removeAllObjects];
  [self discardPrepared];
#endif
}

@end
