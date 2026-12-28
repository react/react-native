/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/RendererCore.h>

#include <react/renderer/uimanager/PointerEventTypes.h>
#include <functional>
#include <memory>
#include <unordered_map>

namespace facebook::react {

class UIManager;

// Confined to the main thread. Capture-sensitive events defer to the JS
// processor until both processors can reset the pointer's hover state.
class MainThreadPointerEventsProcessor final {
 public:
  explicit MainThreadPointerEventsProcessor(std::shared_ptr<const UIManager> uiManager);

  // Tests provide a mounted snapshot and drive the processor on their own thread.
  explicit MainThreadPointerEventsProcessor(
      std::function<std::shared_ptr<const ShadowNode>(SurfaceId)> getMountedRootForTesting);

  EventDispatcher::NativeEventDerivation interceptPointerEvent(RawEvent &event);

 private:
  std::shared_ptr<const ShadowNode> getMountedRoot(SurfaceId surfaceId) const;

  std::shared_ptr<const UIManager> uiManager_;
  std::function<std::shared_ptr<const ShadowNode>(SurfaceId)> getMountedRootForTesting_;

  enum class HoverOwner { Native, Pressed, JavaScript };
  struct PointerState {
    HoverOwner owner{HoverOwner::Native};
    detail::PointerFamilyPath path;
  };
  std::unordered_map<PointerIdentifier, PointerState> pointers_;
};

} // namespace facebook::react
