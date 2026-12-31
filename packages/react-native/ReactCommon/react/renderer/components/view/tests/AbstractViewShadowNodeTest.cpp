/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/componentregistry/ComponentDescriptorProviderRegistry.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include <react/renderer/core/ConcreteComponentDescriptor.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>

namespace facebook::react {
namespace {

// NOLINTNEXTLINE(modernize-avoid-c-arrays)
const char BoxComponentName[] = "Box";

class BoxProps final : public ViewProps {
 public:
  using ViewProps::ViewProps;
};

class BoxShadowNode final
    : public AbstractViewShadowNode<BoxComponentName, BoxProps> {
 public:
  using AbstractViewShadowNode::AbstractViewShadowNode;
};

using BoxComponentDescriptor = ConcreteComponentDescriptor<BoxShadowNode>;

ComponentBuilder makeBuilder() {
  ComponentDescriptorProviderRegistry providerRegistry{};
  auto registry = providerRegistry.createComponentDescriptorRegistry(
      ComponentDescriptorParameters{});
  providerRegistry.add(
      concreteComponentDescriptorProvider<ViewComponentDescriptor>());
  providerRegistry.add(
      concreteComponentDescriptorProvider<BoxComponentDescriptor>());
  return ComponentBuilder{registry};
}

} // namespace

TEST(AbstractViewShadowNodeTest, layoutOnlyNodeIsFlattenedLikeView) {
  auto builder = makeBuilder();
  auto box = builder.build(Element<BoxShadowNode>().tag(1));
  auto view = builder.build(Element<ViewShadowNode>().tag(2));

  for (const auto& node :
       {std::static_pointer_cast<const ShadowNode>(box),
        std::static_pointer_cast<const ShadowNode>(view)}) {
    EXPECT_FALSE(node->getTraits().check(ShadowNodeTraits::Trait::FormsView));
    EXPECT_FALSE(
        node->getTraits().check(ShadowNodeTraits::Trait::FormsStackingContext));
  }
}

TEST(AbstractViewShadowNodeTest, propsThatNeedAViewFormOne) {
  auto builder = makeBuilder();
  auto props = std::make_shared<BoxProps>();
  props->backgroundColor = blackColor();
  auto colored = builder.build(Element<BoxShadowNode>().tag(1).props(props));
  EXPECT_TRUE(colored->getTraits().check(ShadowNodeTraits::Trait::FormsView));
  EXPECT_FALSE(colored->getTraits().check(
      ShadowNodeTraits::Trait::FormsStackingContext));

  // A clone recomputes the traits from its new props.
  auto opaqueProps = std::make_shared<BoxProps>(*props);
  opaqueProps->opacity = 0.5;
  auto translucent = colored->clone({.props = opaqueProps});
  EXPECT_TRUE(translucent->getTraits().check(
      ShadowNodeTraits::Trait::FormsStackingContext));
}

} // namespace facebook::react
