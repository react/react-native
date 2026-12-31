/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/UmbrellaGuard.h>

#include <react/renderer/components/view/ConcreteViewShadowNode.h>
#include <react/renderer/components/view/ViewProps.h>

namespace facebook::react {

// NOLINTNEXTLINE(modernize-avoid-c-arrays)
extern const char ViewComponentName[];

using ViewShadowNodeProps = ViewProps;

/*
 * Sets the traits that decide whether a node with these props forms a native
 * view and a stacking context, the rules by which `View` is flattened.
 */
void updateViewTraits(const ViewProps &viewProps, ShadowNodeTraits &traits) noexcept;

/*
 * Base for a component whose props are `ViewProps` or a subclass of it. Like
 * `View`, its nodes form a native view or a stacking context only when their
 * props need one, so a node that only lays out its children is flattened.
 */
template <
    const char *concreteComponentName,
    typename ViewPropsT = ViewProps,
    typename ViewEventEmitterT = ViewEventEmitter>
class AbstractViewShadowNode : public ConcreteViewShadowNode<concreteComponentName, ViewPropsT, ViewEventEmitterT> {
  using BaseShadowNode = ConcreteViewShadowNode<concreteComponentName, ViewPropsT, ViewEventEmitterT>;

 public:
  AbstractViewShadowNode(
      const ShadowNodeFragment &fragment,
      const ShadowNodeFamily::Shared &family,
      ShadowNodeTraits traits)
      : BaseShadowNode(fragment, family, traits)
  {
    updateViewTraits(BaseShadowNode::getConcreteProps(), this->traits_);
  }

  AbstractViewShadowNode(const ShadowNode &sourceShadowNode, const ShadowNodeFragment &fragment)
      : BaseShadowNode(sourceShadowNode, fragment)
  {
    if (fragment.props) {
      updateViewTraits(BaseShadowNode::getConcreteProps(), this->traits_);
    }
  }
};

/*
 * `ShadowNode` for <View> component.
 */
class ViewShadowNode final : public ConcreteViewShadowNode<ViewComponentName, ViewProps, ViewEventEmitter> {
 public:
  ViewShadowNode(const ShadowNodeFragment &fragment, const ShadowNodeFamily::Shared &family, ShadowNodeTraits traits);

  ViewShadowNode(const ShadowNode &sourceShadowNode, const ShadowNodeFragment &fragment);
};

} // namespace facebook::react
