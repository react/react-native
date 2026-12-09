/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <react/renderer/graphics/Float.h>

namespace facebook::react {

/*
 * How the host platform's scroll view behaves where shared scroll view code
 * needs to know.
 */
struct HostPlatformScrollViewTraits {
  // Deceleration rate used when the `decelerationRate` prop is not set:
  // `ReactScrollView`'s initial rate.
  static constexpr Float defaultDecelerationRate = 0.985f;

  // Whether the host scroll view positions right-to-left content itself.
  // Android's scroll views do, so the shadow node leaves the content view where
  // Yoga placed it.
  static constexpr bool positionsRightToLeftContent = true;
};

} // namespace facebook::react
