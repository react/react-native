/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include "../../SkiaRenderRecord.h"
#include "../../SkiaSurface.h"
#include "SkiaHitTest.h"
#include "SkiaImageResource.h"
#include "SkiaMountProjection.h"
#include "include/core/SkImageFilter.h"
#include <chrono>
#include <unordered_set>

namespace facebook::react::skia {
struct ImageSubscription {
  CancelImage cancel;
  ~ImageSubscription() {
    if (cancel)
      cancel();
  }
};

struct Surface;
struct Node : HitNode {
  Tag parent{};
  // Logical children whose subtree contains an embedded component, in mount
  // order.
  std::vector<Tag> geometryChildren;
  bool retainsGeometryHost{};
  bool scrollAffectsNativeLayout{};
  sk_sp<SkImageFilter> contentFilter;
  DecodedImageHandle image;
  std::shared_ptr<ImageBlurCache> imageBlur;
  uint64_t request{};
  std::shared_ptr<ImageSubscription> subscription;
  uint32_t revision{};
  detail::RenderRecord renderRecord;
  bool recordedWithFilter{};

  bool hasFilterLayer() const {
    return contentFilter && geometryChildren.empty() && !requiresNativeHost && !portal;
  }

  void invalidatePaint(uint32_t nextRevision) {
    revision = nextRevision;
    renderRecord.reset();
  }
  bool requiresNativeHost{};
  std::optional<float> animatedOpacity;
};
using FrameClock = std::chrono::steady_clock;
struct Momentum {
  Tag tag{};
  Tag host{};
  bool horizontal{};
  Float velocity{}; // layout units per millisecond
  Float decay{}; // exponential decay coefficient per millisecond
  FrameClock::time_point lastFrame{};
  double eventTime{};
};
struct CachedFrame {
  std::vector<int32_t> entries;
  std::vector<size_t> scrollEntries;
  FrameHandle render;
};

// React's responder needs a terminal event even if mounting removes the
// target before the platform delivers the physical touch end.
struct PendingTouchCancel {
  SharedTouchEventEmitter emitter;
  Touch point{};

  void dispatch() const {
    if (emitter) {
      TouchEvent event{};
      event.changedTouches.insert(point);
      emitter->onTouchCancel(event);
    }
  }
};

struct MeasuredParagraph {
  std::weak_ptr<Surface> owner;
  AttributedString text;
  ParagraphAttributes attributes;
  Float width;
  LayoutDirection direction;
  Float density;
  uint64_t fonts;
  TextMeasurement measurement;
  Float baseline;
  std::optional<LinesMeasurements> lines;
  std::shared_ptr<PreparedParagraph> prepared;
};

struct QueuedImagePreparation;

struct Surface {
  std::shared_ptr<const MeasuredParagraph> lastMeasurement;
  // Registry lifetime may end while a draw prepares immutable pixels off-lock.
  std::atomic<bool> attached{true};
  bool needsImagePreparationRetry{}; // Protected by imagePreparationMutex.
  uint32_t rasterRevision{};
  uint64_t frameGeneration{};
  uint64_t fonts{fontGeneration()};
  uint64_t latestNativeTicket() const {
    return latestNativeTicket_;
  }
  uint64_t issueNativeTicket() {
    static std::atomic<uint64_t> nextTicket{1};
    const auto ticket = nextTicket.fetch_add(1, std::memory_order_relaxed);
    pendingNativeMounts_.insert(ticket);
    latestNativeTicket_ = ticket;
    return ticket;
  }
  bool acknowledgeNativeTicket(uint64_t ticket) {
    return pendingNativeMounts_.erase(ticket) && pendingNativeMounts_.empty();
  }
  FrameStatus frameStatus(const RecordedFrame& token) const;
  void flushPlatformProjection(Tag root, ShadowViewMutationList& platformMutations);
  void invalidateFrames() {
    ++frameGeneration;
    frames.clear();
  }
  size_t filterCount{};
  std::unordered_map<Tag, CachedFrame> frames;
  std::unordered_map<Tag, std::shared_ptr<RecordedHitFrame>> recordedHits;
  uint64_t nextIncarnation{};
  PlatformTree platformTree;
  bool needsProjection{true};
  Surface(std::function<void()> notify, LoadImage load)
      : invalidate(std::move(notify)), loadImage(std::move(load)) {}
  std::mutex mutex;
  ScheduleImagePreparation scheduleImagePreparation;
  std::weak_ptr<QueuedImagePreparation> scheduledPreparation; // Protected by the scene mutex.
  std::function<void()> imagePreparationObserver;
  std::function<void(uint32_t)> replayObserver;
  std::unordered_map<Tag, Node> nodes;
  Hit active;
  std::optional<Tag> activeHost;
  PendingTouchCancel pendingTouchCancel;
  Point start{};
  bool dragHorizontal{};
  std::vector<Tag> dragParticipants;
  Tag lastConsumer{};
  bool dragging{};
  bool suppressPress{};
  double lastMoveTime{};
  Point lastMove{};
  Float dragVelocity{};
  Momentum momentum;
  Tag animatedScrollTag{};
  Float targetOffset{};
  FrameClock::time_point lastAnimationFrame{};
  std::function<void()> invalidate;
  LoadImage loadImage;

 private:
  uint64_t latestNativeTicket_{};
  std::unordered_set<uint64_t> pendingNativeMounts_;
};

struct RecordedHitFrame {
  std::weak_ptr<Surface> surface;
  Tag host;
  std::shared_ptr<HitTree> nodes;
  HitFrameGeometry geometry;
};

struct RecordedFrame {
  std::weak_ptr<Surface> surface;
  SurfaceId surfaceId;
  Tag host;
  uint64_t hostIncarnation;
  uint64_t generation;
  uint64_t nativeTicket;
  // The hit snapshot indexes every draw entry plus the host. A render token
  // must not prolong the lifetime of the snapshot's paragraphs and props.
  std::weak_ptr<const HitTree> nodes;
};

// A filtered layer includes the local pixels and placement of its descendants.
inline void invalidateFilterLayers(Surface& surface, Tag tag) {
  if (!surface.filterCount)
    return;
  while (tag) {
    auto it = surface.nodes.find(tag);
    if (it == surface.nodes.end())
      return;
    auto& node = it->second;
    // A native island splits the layer. Its descendants paint separately
    // until projection removes the last island.
    if (node.hasFilterLayer()) {
      node.invalidatePaint(++surface.rasterRevision);
      surface.invalidateFrames();
    }
    tag = node.parent;
  }
}

inline void Surface::flushPlatformProjection(Tag root, ShadowViewMutationList& platformMutations) {
  if (!needsProjection)
    return;
  PlatformTree next;
  ShadowView rootView;
  rootView.tag = root;
  rootView.surfaceId = root;
  next.mounted.views.emplace(root, rootView);
  next.mounted.order.push_back(root);
  if (platformTree.mounted.order.empty())
    platformTree = next;
  projectNativeChildren(nodes, root, next, [&](Node& node, bool wasFiltered) {
    if (wasFiltered != node.hasFilterLayer()) {
      node.invalidatePaint(++rasterRevision);
      invalidateFrames();
    }
  });
  detail::diffMountTrees(platformTree.mounted, next.mounted, platformMutations);
  platformTree = std::move(next);
  needsProjection = false;
}

// Caller holds the captured scene mutex; no registry lock or animation work.
inline FrameStatus Surface::frameStatus(const RecordedFrame& token) const {
  if (!attached.load(std::memory_order_acquire))
    return FrameStatus::Retired;
  auto host = nodes.find(token.host);
  if (host == nodes.end() ||
      host->second.incarnation != token.hostIncarnation)
    return FrameStatus::Retired;
  if (fonts != fontGeneration() || frameGeneration != token.generation ||
      latestNativeTicket_ != token.nativeTicket)
    return FrameStatus::Stale;
  return pendingNativeMounts_.empty() ? FrameStatus::Current : FrameStatus::AwaitingNativeMount;
}
} // namespace facebook::react::skia
