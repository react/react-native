/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
#pragma once
#import "RCTSkiaFrameGeometry.h"
#include <react/renderer/components/text/SkiaSurface.h>
#include <functional>
#include <memory>
#include <optional>
#include <variant>
#include <vector>

namespace facebook::react::skia::composition {
// Immutable owning CGPath snapshots. UIKit adapters receive fresh mutable copies.
class Paths {
 public:
  static Paths snapshot(NSArray<UIBezierPath *> *paths);
  NSArray<UIBezierPath *> *copyPaths() const;
  size_t size() const { return paths_.size(); }
 private:
  std::vector<std::shared_ptr<const CGPath>> paths_;
};
struct NativeState {
  CATransform3D transform{CATransform3DIdentity}, projectedTransform{CATransform3DIdentity};
  float opacity{1}, projectedOpacity{1};
  CGFloat zPosition{0};
};
struct Placement {
  UIView *__strong owner{nil};
  NSInteger z{0};
  float opacity{1};
  Paths paths;
  CGAffineTransform clipLocal{CGAffineTransformIdentity};
  bool applyClip{true};
  // Final planned proxy conversion of root.bounds, NOT the scroll viewport clip.
  // Unavailable may be Metal-only (e.g. inverse horizon outside a safe scroll
  // clip). Metal MUST reject unavailable on an actual DrawOperation owner,
  // never expand to whole-node raster; native-only metadata needs no drawable;
  // CPU may still prepare this IR using its already-validated visible clips.
  std::optional<CGRect> ownerViewport;
  CGRect ownerBounds{}; // snapshot for Metal viewport intersection, no live read
};
struct NativeOperation {
  Placement placement;
  UIView *__strong view{nil};
  NativeState state;
  CGPoint center{};
  bool setCenter{false};
};
struct DrawOperation {
  Placement placement;
  int tag{}, revision{};
  CGAffineTransform world{};
  bool needsFullReplay{};
  CGRect visible{}, paintBounds{}; // owner space visible; node-local paint bounds
};
struct NativeBoundary {
  enum class Kind { Enter, Exit };
  Kind kind;
  UIView *__strong view{nil};
  // Same explicit Metal-unavailable contract as Placement::ownerViewport.
  std::optional<CGRect> ownerViewport;
  CGRect ownerBounds{}; // snapshot for Metal viewport intersection, no live read
};
using Operation = std::variant<NativeOperation, DrawOperation, NativeBoundary>;
inline constexpr size_t kMetalTargetBudget = RasterWorkingSet::budgetBytes;

// Indices refer to operations in the source FrameDrawPlan.
struct MetalBatch {
  UIView *__strong owner;
  NSInteger z;
  CGRect frame;
  CGSize pixels;
  std::vector<size_t> draws;
  bool independent{false};
};
// An ordered snapshot of the draws that produced a private staging texture.
struct MetalDrawState {
  int tag, revision;
  CGAffineTransform world;
  CGRect visible, paintBounds;
  float opacity;
  bool needsFullReplay{};
  bool matches(const MetalDrawState &other) const;
};
struct MetalFrameContents {
  FrameHandle token;
  CGRect frame;
  CGFloat scale;
  std::vector<MetalDrawState> draws;
  // Both snapshots describe the same scene, texture frame and scale.
  CGRect changedPixels(const MetalFrameContents &next) const;
};
struct Backend {
  std::function<bool()> current;
  std::function<std::optional<NativeState>(UIView *)> nativeState;
};
// Main-thread synchronous iOS composition IR, not an immutable content recording
// or native mount receipt. No raster resources, visible writes, or capture restore.
class FrameDrawPlan {
 public:
  static std::unique_ptr<FrameDrawPlan> capture(
      SurfaceId surface, Tag host, FrameHandle token, const std::vector<int32_t> &entries,
      UIView *root, NSDictionary<NSNumber *, UIView *> *nativeViews,
      NSArray<RCTSkiaNativeTouchGeometry *> *captures, CGRect clip, CGFloat scale, Backend backend = {});
  bool isCurrent() const;
  // Necessary (not sufficient) gate for actual DrawOperation owner viewports;
  // native boundaries/projections without draws do not allocate drawables. False allows
  // complete CPU preparation from this same IR; it is not a host publish result.
  bool hasMetalViewports() const;
  std::optional<std::vector<MetalBatch>> metalBatches(size_t maxBatches, size_t maxBytes) const;
  std::optional<MetalFrameContents> metalContents(const MetalBatch &batch) const;
  // Copy retains render identity without retaining mutable native geometry.
  std::function<bool()> currentGuard() const { return current_; }
  const std::vector<Operation> &operations() const { return operations_; }
  SurfaceId surface() const { return surface_; }
  Tag host() const { return host_; }
  const FrameHandle &token() const { return token_; }
  CGFloat scale() const { return scale_; }
  CGRect rootBounds() const { return rootBounds_; }
  CGRect rootClip() const { return rootClip_; }
 private:
  FrameDrawPlan() = default;
  std::vector<Operation> operations_;
  std::function<bool()> current_;
  SurfaceId surface_{};
  Tag host_{};
  FrameHandle token_;
  CGFloat scale_{};
  CGRect rootBounds_{}, rootClip_{};
};
} // namespace facebook::react::skia::composition
