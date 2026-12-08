/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include "SkiaSceneStore.h"
#include <folly/container/small_vector.h>

namespace facebook::react::skia {
inline bool isHorizontal(const HitNode& node) {
  return horizontalScrollAxis(
      static_cast<const ScrollViewProps&>(*node.view.props));
}

inline Point scrollOffset(const HitNode& node) {
  return skia::scrollOffset(node.view, node.offset);
}

inline Float maxOffset(const Node& node) {
  return maxScrollOffset(node.view);
}

// Walk only the mounted ancestors inside this scene host. Embedded hosts
// arbitrate their own gestures at the platform boundary.
template <typename Consume>
void visitScrollChain(Surface& surface, Tag tag, Tag host, Consume consume) {
  while (tag && tag != host) {
    const auto it = surface.nodes.find(tag);
    if (it == surface.nodes.end())
      break;
    auto& node = it->second;
    if (isScroll(node.view) &&
        static_cast<const ScrollViewProps&>(*node.view.props).scrollEnabled &&
        consume(tag, node))
      break;
    tag = node.parent;
  }
}

// Pressability checks page coordinates again on move. Keep the shadow scroll
// state in sync so a small movement after scrolling does not cancel the press.
inline void setScrollOffset(Surface& surface, Node& node, Float offset) {
  if (node.offset == offset)
    return;
  if (node.scrollAffectsNativeLayout)
    surface.needsProjection = true;
  node.offset = offset;
  // Unfiltered scroll patches cached geometry without clearing draw entries.
  ++surface.frameGeneration;
  invalidateFilterLayers(surface, node.view.tag);
  auto state =
      std::static_pointer_cast<const ScrollViewShadowNode::ConcreteState>(
          node.view.state);
  if (!state)
    return;
  auto position = scrollOffset(node);
  state->updateState(
      [position](const ScrollViewState& current)
          -> std::shared_ptr<const ScrollViewState> {
        if (current.contentOffset == position)
          return nullptr;
        auto next = std::make_shared<ScrollViewState>(current);
        next->contentOffset = position;
        return next;
      });
}

inline ScrollEvent scrollMetrics(const Node& node, double milliseconds) {
  ScrollEvent metrics;
  metrics.contentOffset = scrollOffset(node);
  metrics.contentSize = contentSize(node.view);
  metrics.containerSize = node.view.layoutMetrics.frame.size;
  metrics.zoomScale = 1;
  metrics.timestamp = milliseconds / 1000;
  return metrics;
}

// Capture the emitter and metrics while the node is current. Listeners may
// synchronously query or mount the scene, so dispatch only after unlocking.
class ScrollNotifications {
 public:
  using Callback = void (ScrollViewEventEmitter::*)(const ScrollEvent&) const;

  void add(const Node& node, double time, Callback callback) {
    events_.push_back({
        std::static_pointer_cast<const ScrollViewEventEmitter>(node.view.eventEmitter),
        scrollMetrics(node, time),
        callback});
  }

  void dispatch() const {
    for (const auto& event : events_)
      ((*event.emitter).*event.callback)(event.metrics);
  }

 private:
  struct Event {
    std::shared_ptr<const ScrollViewEventEmitter> emitter;
    ScrollEvent metrics;
    Callback callback;
  };
  folly::small_vector<Event, 2> events_;
};

inline void stopMomentum(Surface& surface, ScrollNotifications& notifications) {
  auto it = surface.nodes.find(surface.momentum.tag);
  if (surface.momentum.tag && it != surface.nodes.end()) {
    notifications.add(it->second, surface.momentum.eventTime, &ScrollViewEventEmitter::onMomentumScrollEnd);
  }
  surface.momentum = {};
}

constexpr Float stopSpeed = 0.025f;

inline bool advanceMomentum(Surface& surface, ScrollNotifications& notifications) {
  if (surface.animatedScrollTag) {
    auto it = surface.nodes.find(surface.animatedScrollTag);
    if (it != surface.nodes.end()) {
      auto& node = it->second;
      auto now = FrameClock::now();
      double ms = std::chrono::duration<double, std::milli>(
                      now - surface.lastAnimationFrame)
                      .count();
      surface.lastAnimationFrame = now;
      Float target =
          std::clamp(surface.targetOffset, Float{0}, maxOffset(node));
      auto next =
          node.offset + (target - node.offset) * (1 - std::exp(-ms / 65));
      setScrollOffset(
          surface, node, std::abs(target - next) < .25f ? target : next);
      notifications.add(node, 0, &ScrollViewEventEmitter::onScroll);
      if (node.offset != target)
        return true;
    }
    surface.animatedScrollTag = 0;
  }
  auto& motion = surface.momentum;
  if (!motion.tag)
    return false;
  auto now = FrameClock::now();
  auto elapsed =
      std::chrono::duration<double, std::milli>(now - motion.lastFrame).count();
  if (elapsed <= 0)
    return true;
  motion.lastFrame = now;
  motion.eventTime += elapsed;
  // Keep the release trajectory continuous across ancestors. Every frame
  // consumes exactly one integral of the decaying velocity.
  const double exponent = -motion.decay * elapsed;
  double remaining = -motion.velocity * std::expm1(exponent) / motion.decay;
  motion.velocity *= std::exp(exponent);
  bool roomForNextFrame = false;
  visitScrollChain(surface, motion.tag, motion.host, [&](Tag tag, Node& node) {
    if (isHorizontal(node) != motion.horizontal || !node.view.eventEmitter)
      return false;
    const Float limit = remaining < 0 ? 0 : maxOffset(node);
    const Float available = limit - node.offset;
    if (available == 0)
      return false;
    if (tag != motion.tag) {
      auto& previous = surface.nodes.at(motion.tag);
      notifications.add(previous, motion.eventTime, &ScrollViewEventEmitter::onMomentumScrollEnd);
      motion.tag = tag;
      notifications.add(node, motion.eventTime, &ScrollViewEventEmitter::onMomentumScrollBegin);
    }
    if (std::abs(remaining) < std::abs(available)) {
      setScrollOffset(
          surface, node, node.offset + static_cast<Float>(remaining));
      roomForNextFrame = true;
      remaining = 0;
    } else {
      setScrollOffset(surface, node, limit);
      remaining -= available;
    }
    notifications.add(node, motion.eventTime, &ScrollViewEventEmitter::onScroll);
    return remaining == 0;
  });
  if (std::abs(motion.velocity) <= stopSpeed ||
      (!roomForNextFrame && remaining != 0))
    stopMomentum(surface, notifications);
  return motion.tag != 0;
}

inline void retireScrollTarget(Surface& surface, Tag tag, ScrollNotifications& notifications) {
  std::erase(surface.dragParticipants, tag);
  if (surface.lastConsumer == tag)
    surface.lastConsumer = 0;
  if (surface.animatedScrollTag == tag)
    surface.animatedScrollTag = 0;
  if (surface.momentum.tag == tag)
    stopMomentum(surface, notifications);
}
} // namespace facebook::react::skia
