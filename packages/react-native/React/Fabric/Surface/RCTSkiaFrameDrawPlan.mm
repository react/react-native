/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
#import "RCTSkiaFrameDrawPlan.h"
#import <React/RCTBorderDrawing.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <type_traits>

namespace facebook::react::skia::composition {
Paths Paths::snapshot(NSArray<UIBezierPath *> *paths) {
  Paths result;
  for (UIBezierPath *path in paths) result.paths_.emplace_back(CGPathCreateCopy(path.CGPath),[](CGPathRef p){ CGPathRelease(p); });
  return result;
}
NSArray<UIBezierPath *> *Paths::copyPaths() const {
  NSMutableArray<UIBezierPath *> *result=[NSMutableArray new];
  for (const auto &path : paths_) [result addObject:[UIBezierPath bezierPathWithCGPath:path.get()]];
  return [result copy];
}
namespace {
bool finiteRect(CGRect r) {
  return std::isfinite(r.origin.x) && std::isfinite(r.origin.y) &&
      std::isfinite(r.size.width) && std::isfinite(r.size.height) &&
      std::isfinite(CGRectGetMaxX(r)) && std::isfinite(CGRectGetMaxY(r));
}
}
std::unique_ptr<FrameDrawPlan> FrameDrawPlan::capture(
    SurfaceId surface, Tag host, FrameHandle token, const std::vector<int32_t> &entries,
    UIView *root, NSDictionary<NSNumber *, UIView *> *nativeViews,
    NSArray<RCTSkiaNativeTouchGeometry *> *captures, CGRect clip, CGFloat scale, Backend backend) {
  // CGRectNull is the valid result of an empty viewport intersection. Accept
  // exactly that sentinel, not arbitrary non-finite or NaN rectangles.
  if (clip.origin.x == CGRectNull.origin.x && clip.origin.y == CGRectNull.origin.y &&
      clip.size.width == CGRectNull.size.width && clip.size.height == CGRectNull.size.height) clip = CGRectZero;
  if (!NSThread.isMainThread || !root || !finiteRect(clip) || !std::isfinite(scale) || scale <= 0 ||
      scale > std::numeric_limits<float>::max() || float(scale) <= 0 || entries.empty()) return nullptr;
  auto plan = std::unique_ptr<FrameDrawPlan>(new FrameDrawPlan);
  plan->current_ = backend.current ? backend.current : std::function<bool()>([=] { return frameStatus(surface, host, token) == FrameStatus::Current; });
  if (!plan->current_()) return nullptr;
  plan->surface_=surface; plan->host_=host; plan->token_=token; plan->scale_=scale;
  plan->rootClip_=clip; plan->rootBounds_=root.bounds;
  if (!finiteRect(plan->rootBounds_)) return nullptr;
  RCTSkiaFrameGeometry *geometry = nil;
  // Construct lazily: a purely raster frame does not require a supported UIKit tree.
  auto ensureGeometry = [&] {
    if (!geometry) geometry = [[RCTSkiaFrameGeometry alloc] initWithRoot:root views:nativeViews.allValues captures:captures];
    return geometry != nil;
  };
  std::function<bool(size_t,size_t,UIView *,CGAffineTransform,CGRect,NSArray *,CGFloat,NSInteger &,size_t)> walk;
  walk = [&](size_t index, size_t end, UIView *owner, CGAffineTransform parent, CGRect currentClip,
             NSArray *paths, CGFloat opacity, NSInteger &order, size_t depth) -> bool {
    if (depth > 512) return false;
    while (index < end) {
      if (end > entries.size() || end-index < 23) return false;
      const int flags = entries[index+2];
      const int mode = frameEntryMode(flags);
      size_t words = frameEntryWords(flags), next = entries[index];
      if (words < 23 || words > end-index || next < index+words || next > end) return false;
      auto get = [&](int n) { float f; int32_t bits = entries[index+n]; std::memcpy(&f,&bits,sizeof(f)); return CGFloat(f); };
      for (size_t n=5; n<words; ++n) if (!std::isfinite(get((int)n))) return false;
      int tag = entries[index+1], revision = entries[index+3];
      CGRect bounds = CGRectMake(0,0,get(5),get(6));
      CGRect paint = mode == RasterWithPaintBounds ? CGRectMake(get(23),get(24),get(25),get(26)) : bounds;
      if (bounds.size.width < 0 || bounds.size.height < 0 || paint.size.width < 0 || paint.size.height < 0) return false;
      auto world = CGAffineTransformConcat(CGAffineTransformMake(get(14),get(17),get(15),get(18),get(16),get(19)),parent);
      CGRect inOwner = CGRectApplyAffineTransform(bounds,world), painted = CGRectApplyAffineTransform(paint,world);
      CGFloat alpha = opacity*get(7), determinant = world.a*world.d-world.b*world.c;
      if (!finiteRect(inOwner) || !finiteRect(painted) || !std::isfinite(alpha) || !std::isfinite(determinant)) return false;
      Placement placement; placement.owner=owner; placement.z=++order; placement.paths=Paths::snapshot(paths);
      UIView *native = nativeViews[@(tag)];
      if (native && native != owner) {
        if (!ensureGeometry()) return false;
        CGPoint position; CATransform3D effective;
        if (![geometry getPosition:&position transform:&effective forView:native]) return false;
        NativeOperation op; op.placement=placement; op.view=native;
        auto previous = backend.nativeState ? backend.nativeState(native) : std::nullopt;
        if (previous) {
          op.state=*previous;
          if (!CATransform3DEqualToTransform(effective,op.state.projectedTransform)) op.state.transform=effective;
          if (native.layer.opacity != op.state.projectedOpacity) op.state.opacity=native.layer.opacity;
        } else {
          op.state.transform=effective; op.state.opacity=native.layer.opacity; op.state.zPosition=native.layer.zPosition;
        }
        op.state.projectedTransform=CATransform3DConcat(op.state.transform,CATransform3DMakeAffineTransform(
            CGAffineTransformMake(parent.a,parent.b,parent.c,parent.d,0,0)));
        op.state.projectedOpacity=op.state.opacity*opacity;
        if (!std::isfinite(op.state.projectedOpacity) || !std::isfinite(op.state.zPosition)) return false;
        op.placement.opacity=op.state.projectedOpacity;
        op.setCenter=native.superview == owner && !CGRectIsEmpty(bounds);
        op.center=CGPointApplyAffineTransform(CGPointMake(CGRectGetMidX(bounds),CGRectGetMidY(bounds)),world);
        op.placement.applyClip=native.superview == owner && fabs(determinant)>1e-10;
        if (op.placement.applyClip) op.placement.clipLocal=CGAffineTransformInvert(world);
        if (![geometry applyTransform:op.state.projectedTransform zPosition:placement.z center:op.setCenter ? &op.center : nullptr forView:native]) return false;
        plan->operations_.emplace_back(NativeBoundary{NativeBoundary::Kind::Enter,native,{}});
        plan->operations_.emplace_back(op);
        if (mode != 2 && next > index+words) {
          // An empty inherited clip is successful culling, not unsupported
          // geometry. Keep walking native projections/order, but do not ask
          // UIKit (or the finite-geometry proxy) to convert CGRectNull.
          CGRect childClip = CGRectNull;
          if (!CGRectIsNull(currentClip) && !CGRectIsEmpty(currentClip)) {
            CGRect converted;
            if (![geometry convertRect:currentClip fromView:owner toView:native result:&converted]) return false;
            childClip = CGRectIntersection(native.bounds,converted);
          }
          NSInteger childOrder=0;
          if (!walk(index+words,next,native,CGAffineTransformIdentity,childClip,@[],1,childOrder,depth+1)) return false;
        }
        plan->operations_.emplace_back(NativeBoundary{NativeBoundary::Kind::Exit,native,{}});
        index=next; continue;
      }
      CGRect visible=CGRectIntersection(currentClip,painted);
      if ((mode==1 || mode==RasterWithPaintBounds) && !CGRectIsEmpty(visible) && alpha>0 && fabs(determinant)>1e-10) {
        DrawOperation op; op.placement=placement; op.placement.opacity=alpha;
        // Content filters share the frame entry's content-clip flag with images
        // and clipped views. Preserve the whole input to those draws and layers.
        op.needsFullReplay = entries[index+4] != 0 || mode == RasterWithPaintBounds || alpha < 1;
        op.tag=tag; op.revision=revision; op.world=world; op.visible=visible; op.paintBounds=paint;
        plan->operations_.emplace_back(std::move(op));
      }
      NSArray *childPaths=paths;
      if (entries[index+4] && next>index+words) {
        const int vertical = (flags & EllipticalCorners) ? static_cast<int>(words) - 4 : 10;
        RCTCornerInsets corners = {
            {get(10), get(vertical)}, {get(11), get(vertical + 1)},
            {get(13), get(vertical + 3)}, {get(12), get(vertical + 2)}};
        CGPathRef path = RCTPathCreateWithRoundedRect(bounds, corners, &world, NO);
        childPaths = [paths arrayByAddingObject:[UIBezierPath bezierPathWithCGPath:path]];
        CGPathRelease(path);
      }
      if (!walk(index+words,next,owner,CGAffineTransformConcat(CGAffineTransformMakeTranslation(-get(8),-get(9)),world),
                entries[index+4] ? CGRectIntersection(currentClip,inOwner) : currentClip,childPaths,alpha,order,depth+1)) return false;
      index=next;
    }
    return true;
  };
  NSInteger order=0;
  if (!walk(1,entries.size(),root,CGAffineTransformIdentity,clip,@[],1,order,0) || !plan->current_()) return nullptr;
  // All native projections are now installed on the detached tree. Resolve
  // Metal owner viewports against that FINAL tree, never live UIKit at resource time.
  // A full-root inverse horizon can be outside the already-validated scroll
  // clip. Record that Metal-only conversion as unavailable, preserving CPU IR.
  auto viewport = [&](UIView *owner) -> std::optional<CGRect> {
    if (owner == root) return plan->rootBounds_;
    CGRect result;
    if (!ensureGeometry() || ![geometry convertRect:plan->rootBounds_ fromView:root toView:owner result:&result])
      return std::nullopt;
    return result;
  };
  for (auto &operation : plan->operations_) {
    bool ok=std::visit([&](auto &op) {
      using T=std::decay_t<decltype(op)>;
      if constexpr (std::is_same_v<T,NativeBoundary>) {
        op.ownerBounds=op.view.bounds;
        op.ownerViewport=viewport(op.view);
        return finiteRect(op.ownerBounds);
      } else {
        op.placement.ownerBounds=op.placement.owner.bounds;
        op.placement.ownerViewport=viewport(op.placement.owner);
        return finiteRect(op.placement.ownerBounds);
      }
    },operation);
    if (!ok) return nullptr;
  }
  if (!plan->current_()) return nullptr;
  return plan;
}
bool FrameDrawPlan::isCurrent() const { return NSThread.isMainThread && current_(); }
bool FrameDrawPlan::hasMetalViewports() const {
  for (const auto &operation : operations_) {
    // Native-only islands delimit batches but allocate no Skia drawable. Only
    // owners actually consumed by draw operations need a Metal viewport.
    if (auto draw=std::get_if<DrawOperation>(&operation))
      if (!draw->placement.ownerViewport) return false;
  }
  return true;
}
bool MetalDrawState::matches(const MetalDrawState &other) const
{
  return tag == other.tag && revision == other.revision && opacity == other.opacity && needsFullReplay == other.needsFullReplay &&
      CGAffineTransformEqualToTransform(world, other.world) && CGRectEqualToRect(visible, other.visible) &&
      CGRectEqualToRect(paintBounds, other.paintBounds);
}

CGRect MetalFrameContents::changedPixels(const MetalFrameContents &next) const
{
  size_t oldEnd = draws.size();
  size_t newEnd = next.draws.size();
  // Inserting or removing a draw shifts the indices of the following draws
  // without changing their relative order. Replay that suffix inside the damage.
  if (oldEnd != newEnd) {
    while (oldEnd && newEnd && draws[oldEnd - 1].matches(next.draws[newEnd - 1])) {
      --oldEnd;
      --newEnd;
    }
  }
  CGRect bounds = CGRectNull;
  for (size_t i = 0; i < std::max(oldEnd, newEnd); ++i) {
    if (i < oldEnd && i < newEnd && draws[i].matches(next.draws[i]))
      continue;
    if (i < oldEnd)
      bounds = CGRectUnion(bounds, CGRectIntersection(frame, draws[i].visible));
    if (i < newEnd)
      bounds = CGRectUnion(bounds, CGRectIntersection(frame, next.draws[i].visible));
  }
  if (CGRectIsNull(bounds))
    return CGRectZero;
  auto inPixels = [&](CGRect rect) {
    return CGRectIntegral(CGRectApplyAffineTransform(
        CGRectOffset(rect, -frame.origin.x, -frame.origin.y), CGAffineTransformMakeScale(scale, scale)));
  };
  CGRect pixels = CGRectInset(inPixels(bounds), -1, -1);
  // Skia may choose a different filter input or intermediate surface when its
  // output clip changes. Keep intersecting layer draws under their original
  // clip. Bound the work for chains of overlapping layers by falling back to
  // the full texture if a second pass still expands the rectangle.
  for (int pass = 0; pass < 2; ++pass) {
    bool expanded = false;
    for (const auto &draw : next.draws) {
      if (!draw.needsFullReplay)
        continue;
      CGRect input = inPixels(CGRectIntersection(frame, draw.visible));
      if (!CGRectIsEmpty(input) && CGRectIntersectsRect(pixels, input) && !CGRectContainsRect(pixels, input)) {
        pixels = CGRectUnion(pixels, input);
        expanded = true;
      }
    }
    if (!expanded)
      return pixels;
  }
  return inPixels(frame);
}

std::optional<MetalFrameContents> FrameDrawPlan::metalContents(const MetalBatch &batch) const
{
  if (!token_ || !batch.independent || batch.draws.size() > 256)
    return std::nullopt;
  MetalFrameContents contents{token_, batch.frame, scale_, {}};
  contents.draws.reserve(batch.draws.size());
  for (size_t index : batch.draws) {
    const auto &draw = std::get<DrawOperation>(operations_[index]);
    if (draw.placement.paths.size())
      return std::nullopt;
    contents.draws.push_back(
        {draw.tag, draw.revision, draw.world, draw.visible, draw.paintBounds, draw.placement.opacity, draw.needsFullReplay});
  }
  return contents;
}

std::optional<std::vector<MetalBatch>> FrameDrawPlan::metalBatches(size_t maxBatches, size_t maxBytes) const
{
  std::vector<MetalBatch> batches;
  bool boundary = true;
  for (size_t index = 0; index < operations_.size(); ++index) {
    const auto *draw = std::get_if<DrawOperation>(&operations_[index]);
    if (!draw) {
      boundary = true;
      continue;
    }
    const auto &placement = draw->placement;
    if (!placement.ownerViewport)
      return std::nullopt;
    CGRect visible = CGRectIntersection(draw->visible, CGRectIntersection(*placement.ownerViewport, placement.ownerBounds));
    if (CGRectIsEmpty(visible))
      continue;
    if (boundary || batches.back().owner != placement.owner) {
      if (batches.size() == maxBatches)
        return std::nullopt;
      batches.push_back({placement.owner, placement.z, visible, {}, {}});
      boundary = false;
    }
    auto &batch = batches.back();
    batch.frame = CGRectUnion(batch.frame, visible);
    batch.draws.push_back(index);
  }
  // Budget the union (including gaps between draws) after outward pixel rounding.
  for (auto &batch : batches) {
    CGRect pixels = CGRectIntegral(CGRectApplyAffineTransform(batch.frame, CGAffineTransformMakeScale(scale_, scale_)));
    if (!finiteRect(pixels) || CGRectIsEmpty(pixels) ||
        pixels.size.width > INT_MAX || pixels.size.height > INT_MAX)
      return std::nullopt;
    size_t width = static_cast<size_t>(pixels.size.width), height = static_cast<size_t>(pixels.size.height);
    if (width > maxBytes / 4 / height)
      return std::nullopt;
    maxBytes -= width * height * 4;
    batch.pixels = pixels.size;
    batch.frame = CGRectApplyAffineTransform(pixels, CGAffineTransformMakeScale(1 / scale_, 1 / scale_));
    if (!finiteRect(batch.frame))
      return std::nullopt;
  }
  if (batches.size() == 1 && batches.front().draws.size() == operations_.size())
    batches.front().independent = true;
  return batches;
}
} // namespace facebook::react::skia::composition
