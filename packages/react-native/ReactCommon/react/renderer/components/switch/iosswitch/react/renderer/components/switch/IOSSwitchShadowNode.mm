/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTUtils.h>
#import <UIKit/UIKit.h>
#include "AppleSwitchShadowNode.h"

namespace facebook::react {

extern const char AppleSwitchComponentName[] = "Switch";

// Resolve UIKit's size before commit. Layout and cloning can run with Fabric locks held.
static Size getIntrinsicSize()
{
  CGSize uiSwitchSize = RCTSwitchSize();
  // Apple has some error when returning the width of the component and it doesn't
  // account for the borders.
  return {.width = uiSwitchSize.width + 2, .height = uiSwitchSize.height};
}

SwitchShadowNode::SwitchShadowNode(
    const ShadowNodeFragment &fragment,
    const ShadowNodeFamily::Shared &family,
    ShadowNodeTraits traits)
    : ConcreteViewShadowNode(fragment, family, traits), intrinsicSize_(getIntrinsicSize())
{
}

SwitchShadowNode::SwitchShadowNode(const ShadowNode &sourceShadowNode, const ShadowNodeFragment &fragment)
    : ConcreteViewShadowNode(sourceShadowNode, fragment),
      intrinsicSize_(static_cast<const SwitchShadowNode &>(sourceShadowNode).intrinsicSize_)
{
}

#pragma mark - LayoutableShadowNode

Size SwitchShadowNode::measureContent(
    const LayoutContext & /*layoutContext*/,
    const LayoutConstraints & /*layoutConstraints*/) const
{
  return intrinsicSize_;
}

} // namespace facebook::react
