/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <react/renderer/graphics/Float.h>

#ifdef RN_SERIALIZABLE_STATE
#include <folly/dynamic.h>
#endif

namespace facebook::react {

/**
 * Fabric ShadowNode state for each recycled <RNVirtualListSlot>.
 *
 * Stores the slot's content-space origin (in logical dp/pt), read by
 * `RNVirtualListSlotShadowNode::configureSlotLayout()` so the ShadowTree has
 * real slot positions for vertical and horizontal lists without JS layout hacks.
 */
class RNVirtualListSlotState final {
 public:
  RNVirtualListSlotState() = default;
  RNVirtualListSlotState(Float offsetX, Float offsetY) : offsetX(offsetX), offsetY(offsetY) {}

  Float offsetX{0.0f};
  Float offsetY{0.0f};

#ifdef RN_SERIALIZABLE_STATE
  RNVirtualListSlotState(const RNVirtualListSlotState & /*previousState*/, folly::dynamic data)
      : offsetX(data.count("offsetX") > 0 ? static_cast<Float>(data["offsetX"].getDouble()) : 0.0f),
        offsetY(data.count("offsetY") > 0 ? static_cast<Float>(data["offsetY"].getDouble()) : 0.0f)
  {
  }

  folly::dynamic getDynamic() const
  {
    return folly::dynamic::object("offsetX", offsetX)("offsetY", offsetY);
  }
#endif
};

} // namespace facebook::react
