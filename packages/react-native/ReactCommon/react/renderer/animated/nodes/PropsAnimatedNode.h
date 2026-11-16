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

#include <react/renderer/animated/internal/BinaryAnimatedNodeProps.h>
#include "AnimatedNode.h"

#include <React/RendererCore.h>
#include <react/renderer/animated/internal/primitives.h>
#include <mutex>
#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/animationbackend/BinaryAnimatedProps.h>
#endif

namespace facebook::react {
class PropsAnimatedNode final : public AnimatedNode {
 public:
  PropsAnimatedNode(Tag tag, const folly::dynamic &config, NativeAnimatedNodesManager &manager);

  // Only called when `useSharedAnimatedBackend`==true
  void connectToShadowNodeFamily(ShadowNodeFamily::Weak shadowNodeFamily);
  void disconnectFromShadowNodeFamily();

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
#ifdef RN_SERIALIZABLE_STATE
    if (!records_.empty())
      return decodeBinaryAnimatedProps(records_);
#endif
    return props_;
  }

  // Recompute props_ from the connected nodes WITHOUT scheduling a view
  // commit, so getManagedProps() is live at connect with no commit side effect.
  void collectProps();

  void update() override;

  void update(bool forceFabricCommit);

 private:
#ifdef RN_SERIALIZABLE_STATE
  std::vector<BinaryAnimatedPropNode> binaryPropNodes_;
  std::vector<int32_t> records_;
#endif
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
