/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
#pragma once
#import "RCTSkiaFrameDrawPlan.h"
#include <react/renderer/components/text/SkiaSurface.h>
#include <functional>
#include <memory>
#include <optional>
#include <variant>
#include <vector>

namespace facebook::react::skia::cpu {
// Main-thread, synchronous preparation only. No visible layers or cache writes.
// Cache adapters must supply an owning image (retain borrowed CALayer contents).
using Image = std::shared_ptr<CGImage>;
using NativeState = composition::NativeState;
struct Placement {
  UIView *__strong owner{nil};
  NSInteger z{0};
  float opacity{1};
  NSArray<UIBezierPath *> *__strong paths{nil};
  CGAffineTransform clipLocal{CGAffineTransformIdentity};
  bool applyClip{true};
};
struct RasterOperation {
  Placement placement;
  int tag{}, revision{};
  CGFloat scale{};
  CGRect rasterBounds{}, pixels{};
  CGAffineTransform world{};
  Image image;
};
struct NativeOperation {
  Placement placement;
  UIView *__strong view{nil};
  NativeState state;
  CGPoint center{};
  bool setCenter{false};
};
using Operation = std::variant<NativeOperation, RasterOperation>;
struct CacheRecord {
  FrameHandle scene;
  int revision{};
  CGFloat scale{};
  CGRect bounds{};
  Image image;
};
// Empty functions use production implementations. Overrides are protocol-test
// seams, not evidence that a native scene / GPU backend was exercised.
struct Backend {
  std::function<bool()> current;
  std::function<bool(const FrameHandle &, const FrameHandle &)> sameScene;
  std::function<CGContextRef(size_t, size_t)> bitmap; // returns owned context
  std::function<CGImageRef(CGContextRef)> image; // returns owned image
  std::function<bool(int, int, CGContextRef, CGFloat, CGRect)> raster;
  std::function<std::optional<CacheRecord>(int)> cache;
  std::function<std::optional<NativeState>(UIView *)> nativeState;
};
class FramePlan {
 public:
  static std::unique_ptr<FramePlan> prepare(
      SurfaceId surface, Tag host, FrameHandle token, const std::vector<int32_t> &entries,
      UIView *root, NSDictionary<NSNumber *, UIView *> *nativeViews,
      NSArray<RCTSkiaNativeTouchGeometry *> *captures, CGRect clip, CGFloat scale, Backend backend = {});
  // Reuses captured geometry for e.g. a future Metal-to-CPU fallback. Does not
  // traverse native views, read live bounds, or invoke backend.nativeState.
  static std::unique_ptr<FramePlan> prepareFromIR(const composition::FrameDrawPlan &ir, Backend backend = {});
  // Rechecks Current before the first callback. Visitor must be synchronous,
  // non-failing and must not reenter scene mutation. This is NOT host publication.
  // FrameStatus does not validate native mount/geometry epochs. A future adapter
  // must validate that boundary and restore captures only inside successful apply.
  bool visit(const std::function<void(const Operation &)> &visitor) const;
 private:
  std::vector<Operation> operations_;
  std::function<bool()> current_;
};
} // namespace facebook::react::skia::cpu
