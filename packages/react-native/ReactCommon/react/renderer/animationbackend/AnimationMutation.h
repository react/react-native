/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/RendererCore.h>
#include <memory>
#include <set>
#include <vector>
#include "AnimatedProps.h"

namespace facebook::react {

struct AnimationMutation {
  Tag tag;
  std::shared_ptr<const ShadowNodeFamily> family;
  AnimatedProps props;
  bool hasLayoutUpdates{false};
};

struct AnimationRecordMutation {
  Tag tag;
  std::shared_ptr<const ShadowNodeFamily> family;
  std::vector<int32_t> records;
  bool hasLayoutUpdates{false};
};

struct AnimationMutations {
  std::vector<AnimationMutation> batch;
  std::set<SurfaceId> asyncFlushSurfaces;
  std::vector<AnimationRecordMutation> records;
};

} // namespace facebook::react
