/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "UIManagerDelegate.h"

#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/animationbackend/AnimatedProps.h>
#include <react/renderer/animationbackend/AnimatedPropsSerializer.h>
#include <react/renderer/animationbackend/AnimationFrame.h>
#include <react/renderer/animationbackend/BinaryAnimatedProps.h>
namespace facebook::react {
void UIManagerDelegate::uiManagerShouldSynchronouslyUpdateAnimatedRecords(
    const AnimationFrame& frame) {
  std::unordered_map<Tag, AnimatedProps> updates;
  for (const auto& slot : frame.records.slots) {
    if (!slot.size)
      continue;
    updates[slot.tag].rawProps = std::make_unique<RawProps>(
        decodeBinaryAnimatedProps(frame.records.records(slot)));
  }
  for (const auto& [tag, mutation] : frame.cold) {
    if (mutation.props.rawProps || !mutation.props.props.empty())
      updates[tag].rawProps = std::make_unique<RawProps>(
          animationbackend::packAnimatedProps(mutation.props));
  }
  if (!updates.empty())
    uiManagerShouldSynchronouslyUpdateAnimatedProps(updates);
}
} // namespace facebook::react
#endif
