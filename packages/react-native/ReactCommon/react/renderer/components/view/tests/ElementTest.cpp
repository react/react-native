/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/componentregistry/ComponentDescriptorProviderRegistry.h>
#include <react/renderer/components/view/ElementComponentDescriptor.h>
#include <react/renderer/core/PropsMacros.h>
#include <react/renderer/core/propsConversions.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>
#include <react/test_utils/PropsIteratorSetterParity.h>

#include <cstdint>

namespace facebook::react {

using folly::dynamic;

namespace {

// NOLINTNEXTLINE(modernize-avoid-c-arrays)
const char CardComponentName[] = "Card";

// A component built on `element` that adds a prop of its own
class CardProps final : public ElementProps {
 public:
  CardProps() = default;
  CardProps(
      const PropsParserContext& context,
      const CardProps& sourceProps,
      const RawProps& rawProps)
      : ElementProps(context, sourceProps, rawProps),
        level(
            convertRawProp(context, rawProps, "level", sourceProps.level, {})) {
  }

  void setProp(
      const PropsParserContext& context,
      RawPropsPropNameHash hash,
      const char* propName,
      const RawValue& value) {
    ElementProps::setProp(context, hash, propName, value);

    static auto defaults = CardProps{};

    switch (hash) { RAW_SET_PROP_SWITCH_CASE_BASIC(level); }
  }

  int level{0};
};

// The descriptor uses the iterator setter, when enabled, only for props that
// satisfy this
static_assert(HasIteratorSetterCtor<CardProps>);

using CardShadowNode = AbstractViewShadowNode<CardComponentName, CardProps>;

using CardComponentDescriptor = ConcreteComponentDescriptor<CardShadowNode>;

ComponentBuilder makeBuilder() {
  ComponentDescriptorProviderRegistry providerRegistry{};
  auto registry = providerRegistry.createComponentDescriptorRegistry(
      ComponentDescriptorParameters{});
  providerRegistry.add(
      concreteComponentDescriptorProvider<ElementComponentDescriptor>());
  providerRegistry.add(
      concreteComponentDescriptorProvider<CardComponentDescriptor>());
  return ComponentBuilder{registry};
}

} // namespace

TEST(ElementTest, parsesNodeNameWithBothPropsParsers) {
  const auto parity = buildIteratorSetterParity<ElementProps>(
      dynamic::object("nodeName", "article")("opacity", 0.5));

  EXPECT_ITERATOR_SETTER_PARITY(parity, nodeName);
  EXPECT_ITERATOR_SETTER_PARITY(parity, opacity);
}

TEST(ElementTest, updateWithoutNodeNameKeepsIt) {
  const auto source =
      buildClassicAndIteratorProps(
          ElementProps{}, dynamic::object("nodeName", "section"))
          .first;
  const auto [classic, iterator] =
      buildClassicAndIteratorProps(source, dynamic::object("opacity", 0.5));

  EXPECT_EQ(classic.nodeName.view(), "section");
  EXPECT_EQ(iterator.nodeName.view(), "section");
}

TEST(ElementTest, removingNodeNameClearsIt) {
  const auto source =
      buildClassicAndIteratorProps(
          ElementProps{}, dynamic::object("nodeName", "section"))
          .first;
  const auto [classic, iterator] = buildClassicAndIteratorProps(
      source, dynamic::object("nodeName", nullptr));

  EXPECT_EQ(classic.nodeName.view(), "");
  EXPECT_EQ(iterator.nodeName.view(), "");
}

TEST(ElementTest, internsEqualNames) {
  EXPECT_EQ(ElementTagName("aside"), ElementTagName(std::string("aside")));
  EXPECT_NE(ElementTagName("aside"), ElementTagName("header"));
  EXPECT_EQ(ElementTagName(""), ElementTagName());
}

#if !defined(_MSC_VER) && !RN_DEBUG_STRING_CONVERTIBLE && \
    UINTPTR_MAX == UINT64_MAX
// The tag fits in the padding at the end of `ViewProps` on 64-bit targets under
// the Itanium C++ ABI, in builds without debug strings
TEST(ElementTest, propsAreTheSizeOfViewProps) {
  EXPECT_EQ(sizeof(ElementProps), sizeof(ViewProps));
}
#endif

TEST(ElementTest, layoutOnlyElementIsFlattened) {
  auto builder = makeBuilder();
  auto props = std::make_shared<ElementProps>();
  props->nodeName = ElementTagName("div");
  auto element =
      builder.build(Element<ElementShadowNode>().tag(1).props(props));

  EXPECT_FALSE(element->getTraits().check(ShadowNodeTraits::Trait::FormsView));
  EXPECT_FALSE(element->getTraits().check(
      ShadowNodeTraits::Trait::FormsStackingContext));
}

TEST(ElementTest, derivedComponentParsesItsPropsAndNodeName) {
  const auto parity = buildIteratorSetterParity<CardProps>(
      dynamic::object("nodeName", "aside")("level", 2)("opacity", 0.5));

  EXPECT_ITERATOR_SETTER_PARITY(parity, nodeName);
  EXPECT_ITERATOR_SETTER_PARITY(parity, level);
  EXPECT_ITERATOR_SETTER_PARITY(parity, opacity);
  EXPECT_EQ(parity.classic.level, 2);
}

TEST(ElementTest, derivedComponentReportsItsNodeName) {
  const auto [classic, iterator] = buildClassicAndIteratorProps(
      CardProps{}, dynamic::object("nodeName", "aside")("level", 2));

  EXPECT_EQ(static_cast<const Props&>(classic).getTagName(), "aside");
  EXPECT_EQ(static_cast<const Props&>(iterator).getTagName(), "aside");
  // Returns an empty name, not `std::nullopt`, when `nodeName` is unset
  EXPECT_EQ(static_cast<const Props&>(CardProps{}).getTagName(), "");
}

TEST(ElementTest, layoutOnlyDerivedComponentIsFlattened) {
  auto builder = makeBuilder();
  auto props = std::make_shared<CardProps>();
  props->nodeName = ElementTagName("aside");
  props->level = 2;
  auto card = builder.build(Element<CardShadowNode>().tag(2).props(props));

  EXPECT_FALSE(card->getTraits().check(ShadowNodeTraits::Trait::FormsView));
  EXPECT_FALSE(
      card->getTraits().check(ShadowNodeTraits::Trait::FormsStackingContext));
}

} // namespace facebook::react
