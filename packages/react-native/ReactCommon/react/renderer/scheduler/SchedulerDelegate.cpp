/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "SchedulerDelegate.h"

#include <react/renderer/animationbackend/AnimatedProps.h>
#include <react/renderer/animationbackend/AnimatedPropsSerializer.h>
#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/animationbackend/AnimationMutation.h>
#include <react/renderer/animationbackend/BinaryAnimatedProps.h>
#endif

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
    const std::unordered_map<Tag, AnimationRecordMutation>& records) {
  for (const auto& [tag, mutation] : records) {
    schedulerShouldSynchronouslyUpdateViewOnUIThread(
        tag, decodeBinaryAnimatedProps(mutation.records));
  }
}
#endif

} // namespace facebook::react
