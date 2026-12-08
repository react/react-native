/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include "SkiaScrollInput.h"

namespace facebook::react::skia {
inline Hit hitInHost(
    Surface& surface,
    Tag host,
    Point point,
    std::vector<int32_t>* path = nullptr,
    float density = 1,
    const HitFrameHandle& selected = {}) {
  const auto latest = surface.recordedHits.find(host);
  if (!selected && latest == surface.recordedHits.end())
    return hitInTree(surface.nodes, host, point, path, density);
  const auto& frame = selected ? *selected : *latest->second;
  auto& tree = *frame.nodes;
  if (selected &&
      (frame.host != host || frame.surface.lock().get() != &surface ||
       !surface.nodes.count(host) ||
       tree.at(host).incarnation != surface.nodes.at(host).incarnation)) {
    Hit retired;
    retired.retired = true;
    return retired;
  }
  auto hit = hitInTree(tree, host, point, path, density, &frame.geometry);
  if (!hit.tag)
    return hit;
  // A recorded node can disappear or its tag can be reused before the next
  // draw. Consume that stale hit without searching for a different target
  // underneath.
  const Tag owner = hit.owner ? hit.owner : hit.tag;
  auto sameNode = [&](Tag tag) {
    auto live = surface.nodes.find(tag);
    return live != surface.nodes.end() &&
        live->second.incarnation == tree.at(tag).incarnation;
  };
  bool valid = sameNode(owner) && (!hit.scrollTag || sameNode(hit.scrollTag));
  if (valid && hit.owner &&
      surface.nodes.at(owner).view.state != tree.at(owner).view.state) {
    const auto& state = surface.nodes.at(owner).view.state;
    valid = false;
    if (state) {
      const auto& fragments =
          static_cast<const ParagraphShadowNode::ConcreteState&>(*state)
              .getData()
              .attributedString.getFragments();
      for (const auto& fragment : fragments) {
        const auto& span = fragment.parentShadowView;
        if (span.tag == hit.tag && span.eventEmitter == hit.emitter) {
          valid = true;
          break;
        }
      }
    }
  }
  if (valid)
    return hit;
  if (path)
    path->clear();
  Hit retired;
  retired.retired = true;
  return retired;
}

inline TouchResult dispatchTouch(
    Surface& surface,
    Tag host,
    TouchPhase phase,
    Point page,
    Point screen,
    double milliseconds,
    bool observeEmbeddedScroll,
    const HitFrameHandle& hitFrame,
    Point eventPage) {
  ScrollNotifications notifications;
  Hit hit;
  Touch point{};
  struct DragEvent {
    std::shared_ptr<const ScrollViewEventEmitter> emitter;
    ScrollEvent metrics;
    bool first;
  };
  std::vector<DragEvent> events;
  bool began = false;
  bool dragging = false;
  bool scrolled = false;
  bool suppressPress = false;
  std::shared_ptr<const ScrollViewEventEmitter> flingEmitter;
  ScrollEvent flingMetrics;
  {
    std::lock_guard lock(surface.mutex);
    if (!surface.attached.load(std::memory_order_acquire))
      return TouchResult::Ignored;
    if (surface.activeHost && surface.activeHost != host)
      return TouchResult::Ignored;
    if (phase != TouchPhase::Start && !surface.activeHost)
      return TouchResult::Ignored;
    if (phase == TouchPhase::Start) {
      surface.activeHost.reset();
      surface.pendingTouchCancel = {};
      surface.animatedScrollTag = 0;
      if (surface.nodes.find(host) == surface.nodes.end()) {
        surface.active = {};
        return TouchResult::Ignored;
      }
      surface.active = hitInHost(surface, host, page, nullptr, 1, hitFrame);
      if (surface.active.embedded && !observeEmbeddedScroll)
        surface.active.scrollTag = 0;
      surface.suppressPress = false;
      if (surface.momentum.tag) {
        visitScrollChain(
            surface, surface.active.scrollTag, host, [&](Tag tag, Node&) {
              surface.suppressPress = tag == surface.momentum.tag;
              return surface.suppressPress;
            });
        stopMomentum(surface, notifications);
      }
      // Only an accepted start owns the surface's gesture stream.
      if (surface.active.emitter || surface.active.retired ||
          (surface.active.embedded && surface.active.scrollTag) || surface.suppressPress)
        surface.activeHost = host;
      surface.lastMoveTime = milliseconds;
      surface.lastMove = page;
      surface.dragVelocity = 0;
      surface.start = page;
      surface.dragging = false;
      surface.dragParticipants.clear();
      surface.lastConsumer = 0;
    }
    suppressPress = surface.suppressPress;
    hit = surface.active;
    if (hit.scrollTag) {
      auto elapsed = milliseconds - surface.lastMoveTime;
      if (phase == TouchPhase::Move) {
        auto delta =
            (surface.dragging ? surface.lastMove : surface.start) - page;
        const bool horizontal = surface.dragging
            ? surface.dragHorizontal
            : std::abs(delta.x) > std::abs(delta.y);
        Float remaining = horizontal ? delta.x : delta.y;
        if (surface.dragging ||
            (std::abs(remaining) > 6 &&
             std::abs(delta.x) != std::abs(delta.y))) {
          auto distance = remaining;
          visitScrollChain(
              surface, hit.scrollTag, host, [&](Tag tag, Node& node) {
                if (horizontal != isHorizontal(node))
                  return false;
                auto previous = node.offset;
                auto next =
                    std::clamp(previous + remaining, Float{0}, maxOffset(node));
                if (next == previous)
                  return false;
                setScrollOffset(surface, node, next);
                remaining -= next - previous;
                auto& participants = surface.dragParticipants;
                const bool first =
                    std::find(participants.begin(), participants.end(), tag) ==
                    participants.end();
                if (first)
                  participants.push_back(tag);
                if (auto emitter =
                        std::dynamic_pointer_cast<const ScrollViewEventEmitter>(
                            node.view.eventEmitter))
                  events.push_back(
                      {emitter, scrollMetrics(node, milliseconds), first});
                surface.lastConsumer = tag;
                scrolled = true;
                return remaining == 0;
              });
          began = !surface.dragging && scrolled;
          surface.dragging |= began;
          surface.dragHorizontal = horizontal;
          if (surface.dragging) {
            if (elapsed > 0) {
              Float weight =
                  surface.dragVelocity == 0 ? 1 : -std::expm1(-elapsed / 32);
              Float speed = distance / elapsed;
              surface.dragVelocity += weight *
                  (std::clamp(speed, Float{-8}, Float{8}) -
                   surface.dragVelocity);
            }
            surface.lastMoveTime = milliseconds;
            surface.lastMove = page;
          }
        }
      }
      dragging = surface.dragging;
      if (dragging &&
          (phase == TouchPhase::End || phase == TouchPhase::Cancel)) {
        for (auto tag : surface.dragParticipants) {
          const auto& node = surface.nodes.at(tag);
          auto emitter =
              std::dynamic_pointer_cast<const ScrollViewEventEmitter>(
                  node.view.eventEmitter);
          if (!emitter)
            continue;
          events.push_back({emitter, scrollMetrics(node, milliseconds), false});
        }
        if (phase == TouchPhase::End && elapsed >= 0 && elapsed < 100) {
          const auto speed = surface.dragVelocity *
              static_cast<Float>(std::exp(-elapsed / 50));
          if (std::abs(speed) > stopSpeed) {
            visitScrollChain(
                surface,
                surface.lastConsumer,
                host,
                [&](Tag tag, Node& node) {
                  if (isHorizontal(node) != surface.dragHorizontal ||
                      (speed < 0 ? node.offset <= 0
                                 : node.offset >= maxOffset(node)))
                    return false;
                  const auto rate =
                      static_cast<const ScrollViewProps&>(*node.view.props)
                          .decelerationRate;
                  if (!(rate > 0))
                    return true;
                  flingEmitter =
                      std::dynamic_pointer_cast<const ScrollViewEventEmitter>(
                          node.view.eventEmitter);
                  if (!flingEmitter)
                    return false;
                  surface.momentum = {
                      tag,
                      host,
                      surface.dragHorizontal,
                      speed,
                      -std::log(std::min<Float>(rate, 0.9995)),
                      FrameClock::now(),
                      milliseconds};
                  flingMetrics = scrollMetrics(node, milliseconds);
                  return true;
                });
          }
        }
      }
    }
    if (hit.emitter) {
      point.pagePoint = eventPage;
      point.screenPoint = screen;
      const auto local =
          hit.pageToLocal.mapPoint(SkPoint::Make(page.x, page.y));
      point.offsetPoint = {local.x(), local.y()};
      point.target = hit.tag;
      point.timestamp = milliseconds / 1000;
    }
    if (hit.emitter && !suppressPress && !dragging &&
        (phase == TouchPhase::Start || phase == TouchPhase::Move)) {
      surface.pendingTouchCancel = {hit.emitter, point};
    } else {
      surface.pendingTouchCancel = {};
    }
    if (phase == TouchPhase::End || phase == TouchPhase::Cancel) {
      surface.activeHost.reset();
      surface.active = {};
      surface.dragging = false;
    }
  }
  notifications.dispatch();
  if (dragging) {
    for (const auto& event : events) {
      if (event.first)
        event.emitter->onScrollBeginDrag(event.metrics);
      if (phase == TouchPhase::Move)
        event.emitter->onScroll(event.metrics);
      else
        event.emitter->onScrollEndDrag(ScrollEndDragEvent(event.metrics));
    }
    if (flingEmitter) {
      flingEmitter->onMomentumScrollBegin(flingMetrics);
      scrolled = true;
    }
    if (scrolled)
      surface.invalidate();
    if (!began)
      return scrolled ? TouchResult::Scrolled : TouchResult::Handled;
    phase = TouchPhase::Cancel;
  }
  if (hit.embedded && hit.scrollTag) {
    if (began)
      return TouchResult::Scrolled;
    if (phase == TouchPhase::Start)
      return TouchResult::EmbeddedScrollCandidate;
    return TouchResult::Ignored;
  }
  if (hit.retired)
    return TouchResult::Handled;
  if (suppressPress)
    return scrolled ? TouchResult::Scrolled : TouchResult::Handled;
  if (!hit.emitter)
    return TouchResult::Ignored;
  TouchEvent event{};
  event.changedTouches.insert(point);
  if (phase == TouchPhase::Start || phase == TouchPhase::Move) {
    event.touches.insert(point);
    event.targetTouches.insert(point);
  }
  switch (phase) {
    case TouchPhase::Start:
      hit.emitter->onTouchStart(event);
      break;
    case TouchPhase::Move:
      hit.emitter->onTouchMove(event);
      break;
    case TouchPhase::End:
      hit.emitter->onTouchEnd(event);
      break;
    case TouchPhase::Cancel:
      hit.emitter->onTouchCancel(event);
      break;
  }
  return scrolled ? TouchResult::Scrolled : TouchResult::Handled;
}
} // namespace facebook::react::skia
