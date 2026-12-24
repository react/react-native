/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <UIKit/UIKit.h>
#include <atomic>
#include "AppleSwitchShadowNode.h"

namespace facebook::react {

extern const char AppleSwitchComponentName[] = "Switch";

namespace {

// Layout can't ask UIKit for the size: waiting for the main thread here can deadlock.
// RCTSwitchComponentView corrects this size on mount if it is wrong.
Size expectedSwitchSize()
{
#if TARGET_OS_TV
  return {};
#else
  if (@available(iOS 26.0, *)) {
    if (![[NSBundle.mainBundle objectForInfoDictionaryKey:@"UIDesignRequiresCompatibility"] boolValue]) {
      return {.width = 63, .height = 28};
    }
  }
  return {.width = 51, .height = 31};
#endif
}

std::atomic<Size> &initialSwitchSize()
{
  static std::atomic<Size> size{expectedSwitchSize()};
  return size;
}

} // namespace

SwitchState SwitchShadowNode::initialStateData(
    const Props::Shared & /*props*/,
    const ShadowNodeFamily::Shared & /*family*/,
    const ComponentDescriptor & /*componentDescriptor*/)
{
  return {.switchSize = initialSwitchSize().load()};
}

void SwitchShadowNode::setInitialSwitchSize(Size size)
{
  initialSwitchSize().store(size);
}

#pragma mark - LayoutableShadowNode

Size SwitchShadowNode::measureContent(
    const LayoutContext & /*layoutContext*/,
    const LayoutConstraints & /*layoutConstraints*/) const
{
  return getStateData().switchSize;
}

} // namespace facebook::react
