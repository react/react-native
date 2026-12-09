/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/componentregistry/ComponentDescriptorProviderRegistry.h>
#include <react/renderer/components/view/ConcreteViewShadowNode.h>
#include <react/renderer/components/view/ElementComponentDescriptor.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include <react/renderer/core/ConcreteComponentDescriptor.h>
#include <react/renderer/dom/DOM.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>

#include <optional>
#include <string>

namespace facebook::react {
namespace {

// NOLINTNEXTLINE(modernize-avoid-c-arrays)
const char AuthoredComponentName[] = "Authored";

class AuthoredProps final : public ViewProps {
 public:
  using ViewProps::ViewProps;

  std::optional<std::string_view> getTagName() const override {
    return tagName;
  }

  std::optional<std::string> tagName;
};

using AuthoredShadowNode =
    ConcreteViewShadowNode<AuthoredComponentName, AuthoredProps>;

using AuthoredComponentDescriptor =
    ConcreteComponentDescriptor<AuthoredShadowNode>;

ComponentBuilder makeBuilder() {
  ComponentDescriptorProviderRegistry providerRegistry{};
  auto registry = providerRegistry.createComponentDescriptorRegistry(
      ComponentDescriptorParameters{});
  providerRegistry.add(
      concreteComponentDescriptorProvider<ViewComponentDescriptor>());
  providerRegistry.add(
      concreteComponentDescriptorProvider<AuthoredComponentDescriptor>());
  providerRegistry.add(
      concreteComponentDescriptorProvider<ElementComponentDescriptor>());
  return ComponentBuilder{registry};
}

} // namespace

TEST(DOMTagNameTest, reportsTheComponentNameByDefault) {
  auto builder = makeBuilder();
  auto view = builder.build(Element<ViewShadowNode>().tag(1));
  EXPECT_EQ(dom::getTagName(*view), "RN:View");
}

TEST(DOMTagNameTest, reportsTheTagNameThePropsGive) {
  auto builder = makeBuilder();
  auto props = std::make_shared<AuthoredProps>();
  props->tagName = "article";
  auto node = builder.build(Element<AuthoredShadowNode>().tag(2).props(props));
  EXPECT_EQ(dom::getTagName(*node), "article");
}

TEST(DOMTagNameTest, noTagNameKeepsTheComponentName) {
  auto builder = makeBuilder();
  auto node = builder.build(
      Element<AuthoredShadowNode>().tag(3).props(
          std::make_shared<AuthoredProps>()));
  EXPECT_EQ(dom::getTagName(*node), "RN:Authored");
}

TEST(DOMTagNameTest, reportsAnEmptyTagNameThePropsGive) {
  auto builder = makeBuilder();
  auto props = std::make_shared<AuthoredProps>();
  props->tagName = "";
  auto node = builder.build(Element<AuthoredShadowNode>().tag(4).props(props));
  EXPECT_EQ(dom::getTagName(*node), "");
}

TEST(DOMTagNameTest, elementReportsItsNodeName) {
  auto builder = makeBuilder();
  auto props = std::make_shared<ElementProps>();
  props->nodeName = ElementTagName("article");
  auto article =
      builder.build(Element<ElementShadowNode>().tag(5).props(props));
  EXPECT_EQ(dom::getTagName(*article), "article");

  auto unnamed = builder.build(Element<ElementShadowNode>().tag(6));
  EXPECT_EQ(dom::getTagName(*unnamed), "");
}

} // namespace facebook::react
