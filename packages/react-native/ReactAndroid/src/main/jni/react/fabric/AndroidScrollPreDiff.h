/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include <react/renderer/core/ReactPrimitives.h>
#include <react/renderer/mounting/ShadowViewMutation.h>
#include <atomic>

namespace facebook::react {

class FabricMountingManager;

void noteAndroidSurfaceScrollActivity(SurfaceId surfaceId);

struct AndroidScrollPreDiffAccess {
  static void prepackMountBatch(
      FabricMountingManager &mountingManager,
      SurfaceId surfaceId,
      int revisionNumber,
      const ShadowViewMutation::List &mutations,
      const std::atomic<bool> *cancelToken);
};

} // namespace facebook::react
