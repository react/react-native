/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "UIManagerDelegate.h"

#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/animationbackend/AnimationMutation.h>
#include <react/renderer/animationbackend/BinaryAnimatedProps.h>
namespace facebook::react {
void UIManagerDelegate::uiManagerShouldSynchronouslyUpdateAnimatedRecords(
    const std::unordered_map<Tag, AnimationRecordMutation>& records) {
  std::unordered_map<Tag, AnimatedProps> updates;
  for (const auto& [tag, mutation] : records) {
    updates[tag].rawProps =
        std::make_unique<RawProps>(decodeBinaryAnimatedProps(mutation.records));
  }
  uiManagerShouldSynchronouslyUpdateAnimatedProps(updates);
}
} // namespace facebook::react
#endif
