/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/RendererCore.h>
#include <react/renderer/mounting/ShadowViewMutation.h>
#include <atomic>

namespace facebook::react {

/*
 * Calculates a list of view mutations which describes how the old
 * `ShadowTree` can be transformed to the new one.
 * The list of mutations might be and might not be optimal.
 */
ShadowViewMutation::List calculateShadowViewMutations(
    const ShadowNode &oldRootShadowNode,
    const ShadowNode &newRootShadowNode);

/*
 * Same as above, with an optional cooperative cancellation token checked during
 * traversal. If the token becomes `true`, traversal aborts early and the
 * returned list is incomplete and must be discarded by the caller.
 */
ShadowViewMutation::List calculateShadowViewMutations(
    const ShadowNode &oldRootShadowNode,
    const ShadowNode &newRootShadowNode,
    const std::atomic<bool> *cancellationToken);

} // namespace facebook::react
