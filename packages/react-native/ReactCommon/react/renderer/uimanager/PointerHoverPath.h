/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <memory>
#include <ranges>
#include <utility>
#include "PointerEventTypes.h"

namespace facebook::react {

// Ordered boundaries carried with the original platform event. Empty lists
// mean no boundary change unless deriveBoundariesOnJS delegates to the
// capture-aware JS path.
struct NativePointerHover {
  std::weak_ptr<const ShadowNodeFamily> target;
  detail::PointerFamilyPath leaving;
  detail::PointerFamilyPath entering;
  bool deriveBoundariesOnJS{false};
};

template <typename PreviousPath, typename CurrentPath, typename GetFamily>
auto diffPointerHoverPaths(const PreviousPath &previous, const CurrentPath &current, GetFamily getFamily)
{
  // Starting from the root node, iterate through both event paths, comparing
  // the nodes' families until a difference is found, and then break out of
  // the loop. This leaves the iterators at the point where the paths diverge.
  // The rest of the previous path represents the removed views, and the rest
  // of the current path represents the added views.
  //
  // NOTE: This assumes that React Native nodes don't get reparented. If
  // reparenting causes extra leave/enter events, revisit the diffing algorithm.
  auto previousIt = std::ranges::begin(previous);
  auto currentIt = std::ranges::begin(current);
  const auto previousEnd = std::ranges::end(previous);
  const auto currentEnd = std::ranges::end(current);
  while (previousIt != previousEnd && currentIt != currentEnd) {
    if (getFamily(*previousIt) != getFamily(*currentIt)) {
      break;
    }
    ++previousIt;
    ++currentIt;
  }
  return std::pair{std::ranges::subrange{previousIt, previousEnd}, std::ranges::subrange{currentIt, currentEnd}};
}

} // namespace facebook::react
