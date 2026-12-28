/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "MainThreadPointerEventsProcessor.h"

#include "PointerHoverPath.h"

#include <react/renderer/components/view/PointerEvent.h>
#include <react/renderer/uimanager/UIManager.h>
#include <mutex>

#ifdef __APPLE__
#include <pthread.h>
#endif

namespace facebook::react {

MainThreadPointerEventsProcessor::MainThreadPointerEventsProcessor(
    std::shared_ptr<const UIManager> uiManager)
    : uiManager_(std::move(uiManager)) {}

MainThreadPointerEventsProcessor::MainThreadPointerEventsProcessor(
    std::function<std::shared_ptr<const ShadowNode>(SurfaceId)>
        getMountedRootForTesting)
    : getMountedRootForTesting_(std::move(getMountedRootForTesting)) {}

std::shared_ptr<const ShadowNode>
MainThreadPointerEventsProcessor::getMountedRoot(SurfaceId surfaceId) const {
  if (getMountedRootForTesting_) {
    return getMountedRootForTesting_(surfaceId);
  }
  std::shared_ptr<const ShadowNode> root;
  uiManager_->getShadowTreeRegistry().visit(
      surfaceId, [&](const ShadowTree& shadowTree) {
        root = shadowTree.getMountingCoordinator()
                   ->getBaseRevision()
                   .rootShadowNode;
      });
  return root;
}

EventDispatcher::NativeEventDerivation
MainThreadPointerEventsProcessor::interceptPointerEvent(RawEvent& rawEvent) {
  if (!getMountedRootForTesting_) {
#ifdef __APPLE__
    if (!pthread_main_np()) {
      return {};
    }
#else
    return {};
#endif
  }

  if (!rawEvent.eventPayload ||
      rawEvent.eventPayload->getType() != EventPayloadType::PointerEvent) {
    return {};
  }
  const auto& pointer =
      static_cast<const PointerEvent&>(*rawEvent.eventPayload);
  if (pointer.pointerType != "mouse" && pointer.pointerType != "pen") {
    return {};
  }

  using OriginalEventPolicy = EventDispatcher::OriginalEventPolicy;
  const bool didExitSurface = rawEvent.type == "topPointerLeave";
  const bool isMove = rawEvent.type == "topPointerMove";
  const bool isUp = rawEvent.type == "topPointerUp";
  const bool isCancel = rawEvent.type == "topPointerCancel";
  const bool isDown = rawEvent.type == "topPointerDown";
  if (!didExitSurface && !isMove && !isUp && !isCancel && !isDown) {
    return {};
  }

  auto attachHover = [&](std::shared_ptr<const NativePointerHover> hover) {
    auto queuedPointer = std::make_shared<PointerEvent>(pointer);
    queuedPointer->nativeHover = std::move(hover);
    rawEvent.eventPayload = std::move(queuedPointer);
  };

  auto attachJSBoundaries = [&] {
    static const auto jsHover =
        std::make_shared<const NativePointerHover>(NativePointerHover{
            .target = {},
            .leaving = {},
            .entering = {},
            .deriveBoundariesOnJS = true});
    attachHover(jsHover);
  };

  const bool isTargetlessEnd =
      (isUp || isCancel) && pointer.isTargetlessPointerEnd;
  if (isTargetlessEnd) {
    rawEvent.eventTarget.reset();
    rawEvent.shadowNodeFamily.reset();
  }

  auto& state = pointers_[pointer.pointerId];
  if (isDown) {
    state = {.owner = HoverOwner::Pressed, .path = {}};
    attachJSBoundaries();
    return {};
  }
  if (isMove && pointer.buttons != 0) {
    state = {.owner = HoverOwner::Pressed, .path = {}};
  }
  if (isUp || isCancel || state.owner != HoverOwner::Native) {
    const bool wasReleased = state.owner != HoverOwner::Pressed;
    if (isCancel || (isTargetlessEnd && pointer.buttons == 0) ||
        (didExitSurface && wasReleased)) {
      pointers_.erase(pointer.pointerId);
    } else if (isUp) {
      state = {
          .owner = pointer.buttons == 0 ? HoverOwner::JavaScript
                                        : HoverOwner::Pressed,
          .path = {}};
    }
    // A capture-sensitive move must not replace an older move ahead of a
    // down/up on a different target.
    rawEvent.isUnique = false;
    attachJSBoundaries();
    if (didExitSurface || isUp || isCancel) {
      // JS must see the reset even if the raw notification was handled or the
      // event target has since unmounted.
      return {
          .events = {},
          .originalEventPolicy = didExitSurface || isTargetlessEnd
              ? OriginalEventPolicy::JSOnly
              : OriginalEventPolicy::NativeAndJS};
    }
    return {};
  }

  auto hover = std::make_shared<NativePointerHover>();
  detail::PointerFamilyPath newPath;
  if (!didExitSurface) {
    auto family = rawEvent.shadowNodeFamily.lock();
    auto mountedRoot =
        family ? getMountedRoot(family->getSurfaceId()) : nullptr;
    const auto ancestors = mountedRoot ? family->getAncestors(*mountedRoot)
                                       : ShadowNodeFamily::AncestorList{};
    if (!mountedRoot ||
        (ancestors.empty() && &mountedRoot->getFamily() != family.get())) {
      // JS may advance its own hover history on this event. Do not resume from
      // stale native history before a reset.
      state = {.owner = HoverOwner::JavaScript, .path = {}};
      rawEvent.isUnique = false;
      attachJSBoundaries();
      return {};
    }
    newPath.reserve(ancestors.size());
    for (const auto& ancestor : ancestors) {
      if (&ancestor.first.get() != mountedRoot.get()) {
        newPath.push_back(ancestor.first.get().getFamilyShared());
      }
    }
    // The synthetic surface root has no React instance or native subscriber.
    if (&mountedRoot->getFamily() != family.get()) {
      hover->target = family;
      newPath.push_back(family);
    }
  }

  auto [leaving, entering] = diffPointerHoverPaths(
      state.path, newPath, [](const auto& family) { return family.lock(); });
  const bool pathChanged = !leaving.empty() || !entering.empty();
  EventDispatcher::NativeEventDerivation result{};
  if (didExitSurface) {
    result.originalEventPolicy = OriginalEventPolicy::JSOnly;
  } else if (pathChanged) {
    // JS needs the boundary even if a native listener handles the raw move.
    result.originalEventPolicy = OriginalEventPolicy::NativeAndJS;
  }
  if (pathChanged) {
    rawEvent.isUnique = false;
    // An emitter's EventTarget can be cleared during an unmount on another
    // thread.
    std::scoped_lock lock(EventEmitter::DispatchMutex());
    auto append = [&](const char* type,
                      const std::weak_ptr<const ShadowNodeFamily>& weakFamily,
                      auto& boundaries) {
      if (auto family = weakFamily.lock()) {
        const auto& target = family->getEventEmitter()->getEventTarget();
        if (target) {
          result.events.emplace_back(
              type,
              rawEvent.eventPayload,
              target,
              family,
              RawEvent::Category::Discrete,
              false,
              rawEvent.eventStartTimeStamp);
        }
        boundaries.push_back(weakFamily);
      }
    };
    for (const auto& family : leaving | std::views::reverse) {
      append("topPointerLeave", family, hover->leaving);
    }
    for (const auto& family : entering) {
      append("topPointerEnter", family, hover->entering);
    }
  }
  if (didExitSurface) {
    pointers_.erase(pointer.pointerId);
  } else {
    state.path = std::move(newPath);
  }
  attachHover(std::move(hover));
  return result;
}

} // namespace facebook::react
