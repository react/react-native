/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>

#include <react/renderer/core/ConditionalValues.h>

namespace facebook::react {

namespace {

const MediaFeatures kLight{.colorScheme = ColorScheme::Light};
const MediaFeatures kDark{.colorScheme = ColorScheme::Dark};
constexpr auto kColorScheme =
    static_cast<MediaFeatureSet>(MediaFeature::ColorScheme);
const MediaCondition kDarkCondition{
    .features = kColorScheme,
    .colorScheme = ColorScheme::Dark};
const MediaCondition kLightCondition{
    .features = kColorScheme,
    .colorScheme = ColorScheme::Light};

// `opacity`: default 1, dark 0.5. `zIndex`: default 1, light 2, dark 3.
ConditionalValues makeValues() {
  ConditionalValues values;
  values.dependencies = kColorScheme;
  values.conditions = {kDarkCondition, kLightCondition};
  values.entries = {
      {.propName = "opacity", .conditionIndex = 0, .rawValue = 1},
      {.propName = "opacity", .conditionIndex = 1, .rawValue = 0.5},
      {.propName = "zIndex", .conditionIndex = 0, .rawValue = 1},
      {.propName = "zIndex", .conditionIndex = 2, .rawValue = 2},
      {.propName = "zIndex", .conditionIndex = 1, .rawValue = 3},
  };
  return values;
}

} // namespace

TEST(ConditionalValuesTest, parsesPrefersColorScheme) {
  auto light = parseMediaCondition("@media (prefers-color-scheme: light)");
  ASSERT_TRUE(light.has_value());
  EXPECT_EQ(*light, kLightCondition);
  EXPECT_TRUE(light->matches(kLight));
  EXPECT_FALSE(light->matches(kDark));

  auto dark = parseMediaCondition("@media (prefers-color-scheme: dark)");
  ASSERT_TRUE(dark.has_value());
  EXPECT_EQ(*dark, kDarkCondition);
  EXPECT_TRUE(dark->matches(kDark));
  EXPECT_FALSE(dark->matches(kLight));
}

TEST(ConditionalValuesTest, parsesWithoutSpacesAndInAnyCase) {
  EXPECT_EQ(
      parseMediaCondition("@media(prefers-color-scheme: dark)"),
      kDarkCondition);
  EXPECT_EQ(
      parseMediaCondition("  @MEDIA ( PREFERS-COLOR-SCHEME : LIGHT )  "),
      kLightCondition);
  EXPECT_EQ(
      parseMediaCondition("@MEDIA(PREFERS-COLOR-SCHEME:DARK)"), kDarkCondition);
}

TEST(ConditionalValuesTest, rejectsUnsupportedQueries) {
  for (const auto* query : {
           "",
           "default",
           "(prefers-color-scheme: dark)",
           "media (prefers-color-scheme: dark)",
           "@ media (prefers-color-scheme: dark)",
           "@supports (prefers-color-scheme: dark)",
           "@media",
           "@media ()",
           "@media (prefers-color-scheme)",
           "@media (prefers-color-scheme: auto)",
           "@media (prefers-color-scheme: 'dark')",
           "@media (orientation: landscape)",
           "@media (prefers-color-scheme: dark) and (min-width: 600px)",
           "@media (prefers-color-scheme: dark foo)",
           "@media (prefers-color-scheme: dark",
           "@media [prefers-color-scheme: dark]",
       }) {
    EXPECT_FALSE(parseMediaCondition(query).has_value()) << query;
  }
}

TEST(ConditionalValuesTest, aConditionWithoutFeaturesNeverMatches) {
  EXPECT_FALSE(MediaCondition{}.matches(kLight));
  EXPECT_FALSE(MediaCondition{}.matches(kDark));
}

TEST(ConditionalValuesTest, evaluateSetsTheDefaultAndTheMatchingBits) {
  auto values = makeValues();
  // Bit 0: default. Bit 1: dark. Bit 2: light.
  EXPECT_EQ(values.evaluate(kDark), 0b011u);
  EXPECT_EQ(values.evaluate(kLight), 0b101u);
  EXPECT_EQ(ConditionalValues{}.evaluate(kDark), 0b1u);
}

TEST(ConditionalValuesTest, theLastMatchingEntryWins) {
  auto values = makeValues();
  auto dark = values.evaluate(kDark);
  auto light = values.evaluate(kLight);

  // `opacity`: entries [0, 2).
  EXPECT_EQ(values.selectWinner(0, 2, dark), 1u);
  EXPECT_EQ(values.selectWinner(0, 2, light), 0u);

  // `zIndex`: entries [2, 5). The dark entry is declared last.
  EXPECT_EQ(values.selectWinner(2, 5, dark), 4u);
  EXPECT_EQ(values.selectWinner(2, 5, light), 3u);

  // Only the default bit: the default wins.
  EXPECT_EQ(values.selectWinner(2, 5, 0b1u), 2u);
}

TEST(ConditionalValuesTest, containsProp) {
  auto values = makeValues();
  EXPECT_TRUE(values.containsProp("opacity"));
  EXPECT_TRUE(values.containsProp("zIndex"));
  EXPECT_FALSE(values.containsProp("width"));
}

TEST(ConditionalValuesTest, isOutdatedOnlyForTheFeaturesThatTheValuesRead) {
  auto values = std::make_shared<const ConditionalValues>(makeValues());
  ResolvedConditionalValues resolved{
      .values = values,
      .resolvedFor = kLight,
      .activeMask = values->evaluate(kLight)};
  EXPECT_TRUE(resolved.isOutdatedFor(kDark));
  EXPECT_FALSE(resolved.isOutdatedFor(kLight));

  auto noDependencies = std::make_shared<const ConditionalValues>();
  ResolvedConditionalValues independent{
      .values = noDependencies, .resolvedFor = kLight};
  EXPECT_FALSE(independent.isOutdatedFor(kDark));

  EXPECT_FALSE(ResolvedConditionalValues{}.isOutdatedFor(kDark));
}

} // namespace facebook::react
