/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
#import "RCTSkiaCPUFramePlan.h"
#include <cmath>
#include <cstdlib>
#include <limits>

namespace facebook::react::skia::cpu {
namespace {
bool finiteRect(CGRect r) {
  return std::isfinite(r.origin.x) && std::isfinite(r.origin.y) &&
      std::isfinite(r.size.width) && std::isfinite(r.size.height) &&
      std::isfinite(CGRectGetMaxX(r)) && std::isfinite(CGRectGetMaxY(r));
}
CGRect retained(CGRect visible, CGRect bounds) {
  if (bounds.size.width * bounds.size.height <= 65536 && bounds.size.width <= 2048 && bounds.size.height <= 2048)
    return bounds;
  CGFloat x = MAX(CGRectGetMinX(bounds), floor(CGRectGetMinX(visible) / 128) * 128);
  CGFloat y = MAX(CGRectGetMinY(bounds), floor(CGRectGetMinY(visible) / 128) * 128);
  return CGRectMake(x, y, MIN(CGRectGetMaxX(bounds), ceil(CGRectGetMaxX(visible) / 128) * 128) - x,
                    MIN(CGRectGetMaxY(bounds), ceil(CGRectGetMaxY(visible) / 128) * 128) - y);
}
bool safePixels(CGRect r) {
  const double lo = std::numeric_limits<int>::min(), hi = std::numeric_limits<int>::max();
  // rasterNodeImpl negates its integer left/top before translating the canvas;
  // INT_MIN is representable but cannot be safely negated as an int.
  return finiteRect(r) && r.origin.x > lo && r.origin.x <= hi && r.origin.y > lo && r.origin.y <= hi &&
      r.size.width > 0 && r.size.height > 0 && r.size.width <= hi && r.size.height <= hi &&
      r.size.width <= SIZE_MAX / 4 && r.size.height <= SIZE_MAX / (size_t(r.size.width) * 4);
}
// The bitmap context writes into the same storage the published image owns.
using Provider = std::unique_ptr<CGDataProvider, decltype(&CGDataProviderRelease)>;
constexpr CGBitmapInfo rasterFormat = kCGBitmapByteOrder32Big | uint32_t(kCGImageAlphaPremultipliedLast);

CGContextRef createRasterContext(size_t width, size_t height, Provider &owner) {
  const size_t rowBytes = width * 4;
  const size_t bytes = rowBytes * height; // checked by safePixels
  retainCPURasterBytes(bytes, CPURasterUse::Frame);
  void *data = std::calloc(height, rowBytes);
  if (!data) {
    releaseCPURasterBytes(bytes, CPURasterUse::Frame);
    return nullptr;
  }
  owner.reset(CGDataProviderCreateWithData(nullptr, data, bytes, [](void *, const void *pixels, size_t size) {
    std::free(const_cast<void *>(pixels));
    releaseCPURasterBytes(size, CPURasterUse::Frame);
  }));
  if (!owner) {
    std::free(data);
    releaseCPURasterBytes(bytes, CPURasterUse::Frame);
    return nullptr;
  }
  CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
  if (!rgb) return nullptr;
  CGContextRef context = CGBitmapContextCreate(data, width, height, 8, rowBytes, rgb, rasterFormat);
  CGColorSpaceRelease(rgb);
  return context;
}
Placement adapt(const composition::Placement &source) {
  Placement p; p.owner=source.owner; p.z=source.z; p.opacity=source.opacity;
  p.paths=source.paths.copyPaths(); p.clipLocal=source.clipLocal; p.applyClip=source.applyClip;
  return p;
}
}
std::unique_ptr<FramePlan> FramePlan::prepare(
    SurfaceId surface, Tag host, FrameHandle token, const std::vector<int32_t> &entries,
    UIView *root, NSDictionary<NSNumber *, UIView *> *nativeViews,
    NSArray<RCTSkiaNativeTouchGeometry *> *captures, CGRect clip, CGFloat scale, Backend backend) {
  composition::Backend geometryBackend{backend.current,backend.nativeState};
  auto ir=composition::FrameDrawPlan::capture(surface,host,token,entries,root,nativeViews,captures,clip,scale,geometryBackend);
  return ir ? prepareFromIR(*ir,std::move(backend)) : nullptr;
}
std::unique_ptr<FramePlan> FramePlan::prepareFromIR(const composition::FrameDrawPlan &ir, Backend backend) {
  if (!NSThread.isMainThread || !ir.isCurrent()) return nullptr;
  auto plan=std::unique_ptr<FramePlan>(new FramePlan);
  auto guard=ir.currentGuard();
  plan->current_=[guard,extra=backend.current] { return guard() && (!extra || extra()); };
  if (!plan->current_()) return nullptr;
  auto surface=ir.surface(); auto token=ir.token(); CGFloat scale=ir.scale();
  for (const auto &operation : ir.operations()) {
    if (auto native=std::get_if<composition::NativeOperation>(&operation)) {
      NativeOperation op; op.placement=adapt(native->placement); op.view=native->view;
      op.state=native->state; op.center=native->center; op.setCenter=native->setCenter;
      plan->operations_.emplace_back(std::move(op));
      continue;
    }
    auto draw=std::get_if<composition::DrawOperation>(&operation);
    if (!draw) continue; // Boundaries are retained by IR for the Metal consumer.
    auto placement=adapt(draw->placement); int tag=draw->tag, revision=draw->revision;
    CGRect paint=draw->paintBounds, visible=draw->visible;
    auto world=draw->world; CGFloat alpha=placement.opacity;
        CGRect crop=CGRectIntersection(paint,CGRectApplyAffineTransform(visible,CGAffineTransformInvert(world)));
        if (!finiteRect(crop)) return nullptr;
        CGRect pixels=CGRectIntegral(CGRectApplyAffineTransform(crop,CGAffineTransformMakeScale(scale,scale)));
        if (!CGRectIsEmpty(pixels)) {
          if (!safePixels(pixels)) return nullptr;
          RasterOperation op; op.placement=placement; op.placement.opacity=alpha; op.tag=tag; op.revision=revision;
          op.scale=scale; op.world=world; op.pixels=pixels;
          auto cached=backend.cache ? backend.cache(tag) : std::nullopt;
          bool same=cached && (backend.sameScene ? backend.sameScene(cached->scene,token) : sameFrameScene(cached->scene,token));
          if (same && cached->image && cached->revision==revision && cached->scale==scale && safePixels(cached->bounds) && CGRectContainsRect(cached->bounds,pixels)) {
            op.image=cached->image; op.rasterBounds=cached->bounds;
          } else {
            CGRect full=CGRectIntegral(CGRectApplyAffineTransform(paint,CGAffineTransformMakeScale(scale,scale)));
            if (!finiteRect(full)) return nullptr;
            op.rasterBounds=retained(pixels,full);
            if (!safePixels(op.rasterBounds)) return nullptr;
            size_t width=op.rasterBounds.size.width, height=op.rasterBounds.size.height;
            Provider owner(nullptr, CGDataProviderRelease);
            CGContextRef ctx=nullptr;
            if (backend.bitmap) ctx=backend.bitmap(width,height);
            else if (!backend.image) ctx=createRasterContext(width,height,owner);
            else {
              CGColorSpaceRef rgb=CGColorSpaceCreateDeviceRGB();
              if (rgb) { ctx=CGBitmapContextCreate(nullptr,width,height,8,width*4,rgb,rasterFormat); CGColorSpaceRelease(rgb); }
            }
            if (!ctx) return nullptr;
            bool valid=CGBitmapContextGetData(ctx) && CGBitmapContextGetWidth(ctx)==width && CGBitmapContextGetHeight(ctx)==height &&
                CGBitmapContextGetBytesPerRow(ctx)>=width*4 && CGBitmapContextGetBytesPerRow(ctx)<=SIZE_MAX/height;
            bool ok=valid && (backend.raster ? backend.raster(tag,revision,ctx,scale,op.rasterBounds) :
                rasterNode(surface,tag,revision,CGBitmapContextGetData(ctx),(int)width,(int)height,CGBitmapContextGetBytesPerRow(ctx),scale,
                           (int)op.rasterBounds.origin.x,(int)op.rasterBounds.origin.y,token));
            CGImageRef image = nullptr;
            if (ok && owner) {
              CGContextFlush(ctx);
              image = CGImageCreate(width, height, 8, 32, width * 4, CGBitmapContextGetColorSpace(ctx),
                                    rasterFormat, owner.get(), nullptr, true, kCGRenderingIntentDefault);
            } else if (ok) {
              image = backend.image ? backend.image(ctx) : CGBitmapContextCreateImage(ctx);
            }
            CGContextRelease(ctx);
            if (!image) return nullptr;
            op.image=Image(image,[](CGImageRef value){ CGImageRelease(value); });
          }
          CGPoint origin=CGPointMake(pixels.origin.x/scale,pixels.origin.y/scale);
          op.placement.clipLocal=CGAffineTransformConcat(CGAffineTransformInvert(world),CGAffineTransformMakeTranslation(-origin.x,-origin.y));
          plan->operations_.emplace_back(std::move(op));
        }
  }
  if (!plan->current_()) return nullptr;
  return plan;
}
bool FramePlan::visit(const std::function<void(const Operation &)> &visitor) const {
  if (!NSThread.isMainThread || !visitor || !current_()) return false;
  // Legacy UIKit path consumers may mutate their copies; never mutate retained
  // prepared operations or the immutable IR paths on a later visit/fallback.
  // Prepare ALL mutable adapter copies before the first potentially visible write.
  // Do not interleave path allocation with visitor callbacks.
  auto copies = operations_;
  for (auto &copy : copies) {
    std::visit([](auto &op) {
      NSMutableArray *paths=[NSMutableArray new];
      for (UIBezierPath *path in op.placement.paths) [paths addObject:[path copy]];
      op.placement.paths=[paths copy];
    },copy);
  }
  if (!current_()) return false;
  for (const auto &copy : copies) visitor(copy);
  return true;
}
} // namespace facebook::react::skia::cpu
