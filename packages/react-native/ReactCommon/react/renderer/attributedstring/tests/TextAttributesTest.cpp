/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <memory>
#include <utility>
#include <vector>

#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/attributedstring/TextAttributes.h>

namespace facebook::react {

class TextAttributesTest : public ::testing::TestWithParam<bool> {
 protected:
  void SetUp() override {
    ReactNativeFeatureFlags::dangerouslyReset();
    ReactNativeFeatureFlags::override(std::make_unique<Flags>(GetParam()));
  }

  void TearDown() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }

 private:
  class Flags : public ReactNativeFeatureFlagsDefaults {
   public:
    explicit Flags(bool enabled) : enabled_(enabled) {}

    bool enableAliasedTextRoleInheritance() override {
      return enabled_;
    }

   private:
    bool enabled_;
  };
};

TEST_P(TextAttributesTest, explicitAccessibilityRoleReplacesInheritedRole) {
  auto attributes = TextAttributes{};
  attributes.role = Role::Heading;
  auto fragment = TextAttributes{};
  fragment.accessibilityRole = AccessibilityRole::Link;
  attributes.apply(fragment);

  if (GetParam()) {
    EXPECT_FALSE(attributes.role.has_value());
  } else {
    EXPECT_EQ(attributes.role, Role::Heading);
  }
  EXPECT_EQ(attributes.accessibilityRole, AccessibilityRole::Link);
}

TEST_P(TextAttributesTest, explicitRoleReplacesInheritedAccessibilityRole) {
  auto attributes = TextAttributes{};
  attributes.accessibilityRole = AccessibilityRole::Link;
  auto fragment = TextAttributes{};
  fragment.role = Role::Heading;
  attributes.apply(fragment);

  EXPECT_EQ(attributes.role, Role::Heading);
  if (GetParam()) {
    EXPECT_FALSE(attributes.accessibilityRole.has_value());
  } else {
    EXPECT_EQ(attributes.accessibilityRole, AccessibilityRole::Link);
  }
}

TEST_P(TextAttributesTest, unspecifiedRolesInheritBothAliases) {
  auto attributes = TextAttributes{};
  attributes.role = Role::Heading;
  attributes.accessibilityRole = AccessibilityRole::Link;
  auto fragment = TextAttributes{};
  fragment.fontSize = 18;
  attributes.apply(fragment);

  EXPECT_EQ(attributes.role, Role::Heading);
  EXPECT_EQ(attributes.accessibilityRole, AccessibilityRole::Link);
  EXPECT_EQ(attributes.fontSize, 18);
}

TEST_P(TextAttributesTest, explicitAliasesReplaceBothInheritedValues) {
  auto attributes = TextAttributes{};
  attributes.role = Role::Heading;
  attributes.accessibilityRole = AccessibilityRole::Link;
  auto fragment = TextAttributes{};
  fragment.role = Role::Button;
  fragment.accessibilityRole = AccessibilityRole::Button;
  attributes.apply(fragment);

  EXPECT_EQ(attributes.role, Role::Button);
  EXPECT_EQ(attributes.accessibilityRole, AccessibilityRole::Button);
}

INSTANTIATE_TEST_SUITE_P(
    AliasedRoleInheritance,
    TextAttributesTest,
    ::testing::Bool());

namespace {

template <typename T, typename V>
void expectFieldAffectsEquality(
    const char* fieldName,
    T TextAttributes::* field,
    V&& value) {
  SCOPED_TRACE(fieldName);
  TextAttributes baseline;
  TextAttributes changed;
  changed.*field = std::forward<V>(value);

  EXPECT_FALSE(baseline == changed);
}

} // namespace

// A field added to TextAttributes belongs in operator== and in this list.
TEST(TextAttributesEqualityTest, everyFieldAffectsEquality) {
#define EXPECT_FIELD_AFFECTS_EQUALITY(field, value) \
  expectFieldAffectsEquality(#field, &TextAttributes::field, value)

  // Color
  EXPECT_FIELD_AFFECTS_EQUALITY(foregroundColor, blackColor());
  EXPECT_FIELD_AFFECTS_EQUALITY(backgroundColor, blackColor());
  EXPECT_FIELD_AFFECTS_EQUALITY(opacity, 0.5);

  // Font
  EXPECT_FIELD_AFFECTS_EQUALITY(fontFamily, "Menlo");
  EXPECT_FIELD_AFFECTS_EQUALITY(fontSize, 14);
  EXPECT_FIELD_AFFECTS_EQUALITY(fontSizeMultiplier, 2);
  EXPECT_FIELD_AFFECTS_EQUALITY(maxFontSizeMultiplier, 2);
  EXPECT_FIELD_AFFECTS_EQUALITY(letterSpacing, 1);
  EXPECT_FIELD_AFFECTS_EQUALITY(fontVariant, FontVariant::SmallCaps);
  EXPECT_FIELD_AFFECTS_EQUALITY(fontVariationSettings, "'wght' 400");
  EXPECT_FIELD_AFFECTS_EQUALITY(fontWeight, FontWeight::Bold);
  EXPECT_FIELD_AFFECTS_EQUALITY(fontStyle, FontStyle::Italic);
  EXPECT_FIELD_AFFECTS_EQUALITY(allowFontScaling, false);
  EXPECT_FIELD_AFFECTS_EQUALITY(dynamicTypeRamp, DynamicTypeRamp::Body);
  EXPECT_FIELD_AFFECTS_EQUALITY(textTransform, TextTransform::Uppercase);

  // Paragraph Styles
  EXPECT_FIELD_AFFECTS_EQUALITY(lineHeight, 20);
  EXPECT_FIELD_AFFECTS_EQUALITY(alignment, TextAlignment::Center);
  EXPECT_FIELD_AFFECTS_EQUALITY(
      baseWritingDirection, WritingDirection::RightToLeft);
  EXPECT_FIELD_AFFECTS_EQUALITY(lineBreakStrategy, LineBreakStrategy::Standard);
  EXPECT_FIELD_AFFECTS_EQUALITY(lineBreakMode, LineBreakMode::Tail);

  // Decoration
  EXPECT_FIELD_AFFECTS_EQUALITY(textDecorationColor, blackColor());
  EXPECT_FIELD_AFFECTS_EQUALITY(
      textDecorationLineType, TextDecorationLineType::Underline);
  EXPECT_FIELD_AFFECTS_EQUALITY(
      textDecorationStyle, TextDecorationStyle::Dashed);

  // Shadow
  EXPECT_FIELD_AFFECTS_EQUALITY(
      textShadowOffset, (Size{.width = 1, .height = 2}));
  EXPECT_FIELD_AFFECTS_EQUALITY(textShadowRadius, 1);
  EXPECT_FIELD_AFFECTS_EQUALITY(textShadowColor, blackColor());

  // Special
  EXPECT_FIELD_AFFECTS_EQUALITY(isHighlighted, false);
  EXPECT_FIELD_AFFECTS_EQUALITY(isPressable, false);
  EXPECT_FIELD_AFFECTS_EQUALITY(layoutDirection, LayoutDirection::RightToLeft);
  EXPECT_FIELD_AFFECTS_EQUALITY(accessibilityRole, AccessibilityRole::Button);
  EXPECT_FIELD_AFFECTS_EQUALITY(role, Role::Button);

  // Text Effects
  EXPECT_FIELD_AFFECTS_EQUALITY(
      textEffects, (std::vector<TextEffectInfo>{{.name = "effect"}}));

#undef EXPECT_FIELD_AFFECTS_EQUALITY
}

} // namespace facebook::react
