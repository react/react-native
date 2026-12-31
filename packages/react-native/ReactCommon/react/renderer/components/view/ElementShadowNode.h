/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/UmbrellaGuard.h>

#include <react/renderer/components/view/ElementProps.h>
#include <react/renderer/components/view/ViewShadowNode.h>

namespace facebook::react {

// NOLINTNEXTLINE(modernize-avoid-c-arrays)
extern const char ElementComponentName[];

/*
 * `ShadowNode` for the `element` component, a `View` that reports the tag
 * name it was authored with. One component backs every tag that renders as a
 * box, so a library of intrinsic elements needs no component per tag.
 */
class ElementShadowNode final : public AbstractViewShadowNode<ElementComponentName, ElementProps> {
 public:
  using AbstractViewShadowNode::AbstractViewShadowNode;
};

} // namespace facebook::react
