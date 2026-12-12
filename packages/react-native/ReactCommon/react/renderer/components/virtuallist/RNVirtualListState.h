/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <react/renderer/graphics/Point.h>

#ifdef RN_SERIALIZABLE_STATE
#include <folly/dynamic.h>
#endif

namespace facebook::react {

/**
 * Fabric ShadowNode state for <RNVirtualList>.
 *
 * Tracks the list's scroll content offset (in logical dp/pt) so Fabric layout
 * queries (`measure`, `measureInWindow`, `getBoundingClientRect`,
 * `IntersectionObserver`, and C++ hit testing) resolve slots at their real
 * on-screen coordinates via `getContentOriginOffset()`.
 */
class RNVirtualListState final {
 public:
  RNVirtualListState() = default;
  explicit RNVirtualListState(Point contentOffset) : contentOffset(contentOffset) {}

  Point contentOffset{0.0f, 0.0f};

#ifdef RN_SERIALIZABLE_STATE
  RNVirtualListState(const RNVirtualListState & /*previousState*/, folly::dynamic data)
      : contentOffset(
            {data.count("contentOffsetLeft") > 0 ? static_cast<Float>(data["contentOffsetLeft"].getDouble()) : 0.0f,
             data.count("contentOffsetTop") > 0 ? static_cast<Float>(data["contentOffsetTop"].getDouble()) : 0.0f})
  {
  }

  folly::dynamic getDynamic() const
  {
    return folly::dynamic::object("contentOffsetLeft", contentOffset.x)("contentOffsetTop", contentOffset.y);
  }
#endif
};

} // namespace facebook::react
