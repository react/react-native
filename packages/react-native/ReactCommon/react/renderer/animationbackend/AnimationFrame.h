/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#ifdef RN_SERIALIZABLE_STATE
#include <unordered_map>
#include "AnimatedRecordStore.h"
#include "AnimationMutation.h"

namespace facebook::react {
struct AnimationFrame {
  AnimatedRecordStore records;
  std::unordered_map<Tag, AnimationMutation> cold;
  std::set<SurfaceId> asyncFlushSurfaces;
  std::vector<int32_t> scratch;

  void write(
      Tag tag,
      const std::shared_ptr<const ShadowNodeFamily> &family,
      std::span<const int32_t> values,
      bool hasLayoutUpdates = false);
  void add(AnimationMutations mutations);
  AnimationMutations takeMutations();
  void reset();
  void release();
  bool empty() const;
};
} // namespace facebook::react
#endif
