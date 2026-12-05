/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/cxxstableapi/PrivateGuard.h>

/*
 * Adapted from react-native-windows under the MIT license.
 */

#pragma once

#include "AnimatedNode.h"

#include <React/RendererCore.h>
#include <react/renderer/animated/internal/primitives.h>
#include <mutex>

namespace facebook::react {
class PropsAnimatedNode final : public AnimatedNode {
 public:
  PropsAnimatedNode(Tag tag, const folly::dynamic &config, NativeAnimatedNodesManager &manager);

  // Only called when `useSharedAnimatedBackend`==true
  void connectToShadowNodeFamily(ShadowNodeFamily::Weak shadowNodeFamily);
  void disconnectFromShadowNodeFamily();
  std::shared_ptr<const ShadowNodeFamily> getShadowNodeFamily() const
  {
    return shadowNodeFamily_.lock();
  }

  void connectToView(Tag viewTag);
  void disconnectFromView(Tag viewTag);
  void restoreDefaultValues();

  Tag connectedViewTag() const
  {
    return connectedViewTag_;
  }

  SurfaceId connectedRootTag() const
  {
    return connectedRootTag_;
  }

  folly::dynamic props()
  {
    std::lock_guard<std::mutex> lock(propsMutex_);
    return props_;
  }

  // Recompute props_ from the connected nodes WITHOUT scheduling a view
  // commit, so getManagedProps() is live at connect with no commit side effect.
  void collectProps();

  void update() override;

  void update(bool forceFabricCommit);

 private:
  // Caller must hold propsMutex_.
  void collectPropsLocked();

  std::mutex propsMutex_;
  folly::dynamic props_;
  bool layoutStyleUpdated_{false};

  Tag connectedViewTag_{animated::undefinedAnimatedNodeIdentifier};
  ShadowNodeFamily::Weak shadowNodeFamily_;

  // Needed for PlatformColor resolver
  SurfaceId connectedRootTag_{animated::undefinedAnimatedNodeIdentifier};
};
} // namespace facebook::react
