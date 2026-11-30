/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "SchedulerDelegate.h"

#include <react/renderer/animationbackend/AnimatedProps.h>
#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/animationbackend/AnimationFrame.h>
#include <react/renderer/animationbackend/BinaryAnimatedProps.h>
#endif
#include <react/renderer/animationbackend/AnimatedPropsSerializer.h>

namespace facebook::react {

void SchedulerDelegate::schedulerShouldSynchronouslyUpdateAnimatedProps(
    const std::unordered_map<Tag, AnimatedProps>& updates) {
  for (const auto& [tag, props] : updates) {
    schedulerShouldSynchronouslyUpdateViewOnUIThread(
        tag, animationbackend::packAnimatedProps(props));
  }
}

#ifdef RN_SERIALIZABLE_STATE
void SchedulerDelegate::schedulerShouldSynchronouslyUpdateAnimatedRecords(
    const AnimationFrame& frame) {
  for (const auto& slot : frame.records.slots) {
    if (slot.size)
      schedulerShouldSynchronouslyUpdateViewOnUIThread(
          slot.tag, decodeBinaryAnimatedProps(frame.records.records(slot)));
  }
  for (const auto& [tag, mutation] : frame.cold) {
    if (mutation.props.rawProps || !mutation.props.props.empty())
      schedulerShouldSynchronouslyUpdateViewOnUIThread(
          tag, animationbackend::packAnimatedProps(mutation.props));
  }
}
#endif
} // namespace facebook::react
