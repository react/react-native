/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "UIManagerAnimationBackend.h"
#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/animationbackend/AnimationFrame.h>
namespace facebook::react {
CallbackId UIManagerAnimationBackend::startAnimationFrame(
    const FrameCallback& callback) {
  return start([callback](AnimationTimestamp timestamp) {
    AnimationFrame frame;
    callback(timestamp, frame);
    return frame.takeMutations();
  });
}
void UIManagerAnimationBackend::pushAnimationFrame(
    const FrameCallback& callback) {
  pushAnimationMutations([callback](AnimationTimestamp timestamp) {
    AnimationFrame frame;
    callback(timestamp, frame);
    return frame.takeMutations();
  });
}
} // namespace facebook::react
#endif
