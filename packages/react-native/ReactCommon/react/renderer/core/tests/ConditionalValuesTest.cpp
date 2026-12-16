/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>

#include <folly/json.h>
#include <hermes/hermes.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/core/ConditionalValues.h>
#include <react/renderer/core/Props.h>

namespace facebook::react {

namespace {

const MediaFeatures kLight{.colorScheme = ColorScheme::Light};
const MediaFeatures kDark{.colorScheme = ColorScheme::Dark};

class ConditionalStyleFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  explicit ConditionalStyleFlags(
      bool conditionalStyleValues,
      bool cppPropsIteratorSetter = true)
      : conditionalStyleValues_(conditionalStyleValues),
        cppPropsIteratorSetter_(cppPropsIteratorSetter) {}

  bool enableConditionalStyleValues() override {
    return conditionalStyleValues_;
  }

  bool enableCppPropsIteratorSetter() override {
    return cppPropsIteratorSetter_;
  }

 private:
  bool conditionalStyleValues_;
  bool cppPropsIteratorSetter_;
};

std::shared_ptr<ContextContainer> makeContextContainer(
    MediaFeatures initialFeatures = kLight) {
  auto container = std::make_shared<ContextContainer>();
  auto store = std::make_shared<MediaFeaturesStore>();
  store->set(initialFeatures);
  container->insert(kMediaFeaturesStoreKey, store);
  return container;
}

void setStoreFeatures(
    const ContextContainer& container,
    MediaFeatures features) {
  auto store = container.find<std::shared_ptr<MediaFeaturesStore>>(
      kMediaFeaturesStoreKey);
  ASSERT_TRUE(store.has_value());
  (*store)->set(features);
}

} // namespace

class ConditionalValuesTest : public ::testing::Test {
 protected:
  void SetUp() override {
    setFlags(true, true);
  }

  void TearDown() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }

  static void setFlags(bool conditionalEnabled, bool iteratorSetterEnabled) {
    ReactNativeFeatureFlags::dangerouslyReset();
    ReactNativeFeatureFlags::override(
        std::make_unique<ConditionalStyleFlags>(
            conditionalEnabled, iteratorSetterEnabled));
  }

  static ComponentDescriptorParameters makeDescriptorParams(
      const std::shared_ptr<const ContextContainer>& container) {
    return ComponentDescriptorParameters{
        .eventDispatcher = {},
        .contextContainer = container,
        .flavor = nullptr,
    };
  }
};

TEST_F(ConditionalValuesTest, parseMediaConditionValidAndInvalidQueries) {
  auto light = parseMediaCondition("@media (prefers-color-scheme: light)");
  ASSERT_TRUE(light.has_value());
  EXPECT_EQ(
      light->features, static_cast<MediaFeatureSet>(MediaFeature::ColorScheme));
  EXPECT_EQ(light->colorScheme, ColorScheme::Light);
  EXPECT_TRUE(light->matches(kLight));
  EXPECT_FALSE(light->matches(kDark));

  auto dark = parseMediaCondition("@media (prefers-color-scheme: dark)");
  ASSERT_TRUE(dark.has_value());
  EXPECT_EQ(dark->colorScheme, ColorScheme::Dark);
  EXPECT_TRUE(dark->matches(kDark));
  EXPECT_FALSE(dark->matches(kLight));

  // Unspaced `@media(...)`, case insensitivity, and extra whitespace.
  auto unspacedDark = parseMediaCondition("@media(prefers-color-scheme: dark)");
  ASSERT_TRUE(unspacedDark.has_value());
  EXPECT_EQ(unspacedDark->colorScheme, ColorScheme::Dark);

  auto mixedCase =
      parseMediaCondition("  @MEDIA ( PREFERS-COLOR-SCHEME : LIGHT )  ");
  ASSERT_TRUE(mixedCase.has_value());
  EXPECT_EQ(mixedCase->colorScheme, ColorScheme::Light);

  auto unspacedUpper = parseMediaCondition("@MEDIA(PREFERS-COLOR-SCHEME:DARK)");
  ASSERT_TRUE(unspacedUpper.has_value());
  EXPECT_EQ(unspacedUpper->colorScheme, ColorScheme::Dark);

  // Invalid or unsupported queries.
  EXPECT_FALSE(parseMediaCondition("").has_value());
  EXPECT_FALSE(parseMediaCondition("default").has_value());
  EXPECT_FALSE(parseMediaCondition("(prefers-color-scheme: dark)").has_value());
  EXPECT_FALSE(
      parseMediaCondition("media (prefers-color-scheme: dark)").has_value());
  EXPECT_FALSE(
      parseMediaCondition("@ media (prefers-color-scheme: dark)").has_value());
  EXPECT_FALSE(parseMediaCondition("@supports (prefers-color-scheme: dark)")
                   .has_value());
  EXPECT_FALSE(
      parseMediaCondition("@media (prefers-color-scheme: auto)").has_value());
  EXPECT_FALSE(
      parseMediaCondition("@media (orientation: landscape)").has_value());
  EXPECT_FALSE(parseMediaCondition(
                   "@media (prefers-color-scheme: dark) and (min-width: 600px)")
                   .has_value());
  EXPECT_FALSE(parseMediaCondition("@media (prefers-color-scheme: dark foo)")
                   .has_value());
  EXPECT_FALSE(
      parseMediaCondition("@media (prefers-color-scheme: dark").has_value());
  EXPECT_FALSE(
      parseMediaCondition("@media [prefers-color-scheme: dark]").has_value());
}

TEST_F(ConditionalValuesTest, deduplicatesConditionsAndHandlesEdgeCases) {
  auto container = makeContextContainer(kLight);
  ViewComponentDescriptor descriptor(makeDescriptorParams(container));
  PropsParserContext context{SurfaceId{1}, *container};

  // `opacity` omits default (defaults to null), `zIndex` has no valid
  // conditions (resolves immediately without storing), `shadowOpacity` is
  // invalid (resolves to null), and `borderTopColor` shares the dark predicate
  // with `opacity`.
  auto props =
      descriptor.cloneProps(context, nullptr, RawProps(folly::parseJson(R"json({
        "$conditional": {
          "opacity": {
            "@media (prefers-color-scheme: dark)": 0.5
          },
          "borderTopColor": {
            "default": null,
            "@media(prefers-color-scheme: dark)": 2
          },
          "zIndex": {
            "default": 4,
            "@media (orientation: landscape)": 9
          },
          "shadowOpacity": "not-an-object"
        }
      })json")));
  auto viewProps = std::static_pointer_cast<const ViewProps>(props);
  ASSERT_NE(viewProps->conditionalPropsState, nullptr);
  ASSERT_NE(viewProps->conditionalPropsState->values, nullptr);

  // Dark predicate is deduplicated across `opacity` and `borderTopColor`.
  EXPECT_EQ(viewProps->conditionalPropsState->values->conditions.size(), 1u);
  EXPECT_TRUE(
      viewProps->conditionalPropsState->values->containsProp("opacity"));
  EXPECT_TRUE(
      viewProps->conditionalPropsState->values->containsProp("borderTopColor"));
  EXPECT_FALSE(
      viewProps->conditionalPropsState->values->containsProp("zIndex"));
  EXPECT_FALSE(
      viewProps->conditionalPropsState->values->containsProp("shadowOpacity"));
  EXPECT_FLOAT_EQ(viewProps->opacity, 1.0f);
  EXPECT_EQ(viewProps->zIndex, 4);

  // Refresh to Dark applies both `opacity` and `borderTopColor`.
  ConditionalPropsState nextState{};
  auto patch = prepareConditionalValuesRefresh(
      *viewProps->conditionalPropsState, kDark, nextState);
  ASSERT_TRUE(patch.has_value());
  EXPECT_EQ(nextState.values, viewProps->conditionalPropsState->values);
  EXPECT_EQ(nextState.resolvedFor, kDark);
  EXPECT_EQ(patch->size(), 2u);
  EXPECT_DOUBLE_EQ((*patch)["opacity"].asDouble(), 0.5);
  EXPECT_EQ((*patch)["borderTopColor"].asInt(), 2);

  // Refresh to same scheme or with flag off -> nullopt (skip clone).
  ConditionalPropsState unusedState{};
  EXPECT_FALSE(prepareConditionalValuesRefresh(
                   *viewProps->conditionalPropsState, kLight, unusedState)
                   .has_value());
  setFlags(false, true);
  EXPECT_FALSE(prepareConditionalValuesRefresh(
                   *viewProps->conditionalPropsState, kDark, unusedState)
                   .has_value());
}

TEST_F(ConditionalValuesTest, plainReplacementPrunesUnusedConditions) {
  auto container = makeContextContainer(kLight);
  ViewComponentDescriptor descriptor(makeDescriptorParams(container));
  PropsParserContext context{SurfaceId{1}, *container};

  auto props =
      descriptor.cloneProps(context, nullptr, RawProps(folly::parseJson(R"json({
        "$conditional": {
          "opacity": {
            "default": 1.0,
            "@media (prefers-color-scheme: dark)": 0.5
          },
          "zIndex": {
            "default": 1,
            "@media (prefers-color-scheme: light)": 3
          }
        }
      })json")));
  auto initialViewProps = std::static_pointer_cast<const ViewProps>(props);
  ASSERT_NE(initialViewProps->conditionalPropsState, nullptr);
  EXPECT_EQ(
      initialViewProps->conditionalPropsState->values->conditions.size(), 2u);
  EXPECT_EQ(initialViewProps->zIndex, 3);

  // Replace `zIndex` with a plain value: its `light` condition is pruned.
  auto afterFirstReplace = descriptor.cloneProps(
      context, props, RawProps(folly::parseJson(R"({"zIndex": 7})")));
  auto firstViewProps =
      std::static_pointer_cast<const ViewProps>(afterFirstReplace);
  ASSERT_NE(firstViewProps->conditionalPropsState, nullptr);
  EXPECT_EQ(
      firstViewProps->conditionalPropsState->values->conditions.size(), 1u);
  EXPECT_EQ(
      firstViewProps->conditionalPropsState->values->conditions[0].colorScheme,
      ColorScheme::Dark);
  EXPECT_TRUE(
      firstViewProps->conditionalPropsState->values->containsProp("opacity"));
  EXPECT_FALSE(
      firstViewProps->conditionalPropsState->values->containsProp("zIndex"));
  EXPECT_EQ(firstViewProps->zIndex, 7);

  // Replace the last conditional prop: state becomes null.
  auto afterSecondReplace = descriptor.cloneProps(
      context,
      afterFirstReplace,
      RawProps(folly::parseJson(R"({"opacity": 0.8})")));
  auto secondViewProps =
      std::static_pointer_cast<const ViewProps>(afterSecondReplace);
  EXPECT_EQ(secondViewProps->conditionalPropsState, nullptr);
  EXPECT_FLOAT_EQ(secondViewProps->opacity, 0.8f);
}

TEST_F(ConditionalValuesTest, clonesAndRefreshesViewProps) {
  auto container = makeContextContainer(kLight);
  ViewComponentDescriptor descriptor(makeDescriptorParams(container));
  PropsParserContext context{SurfaceId{1}, *container};

  auto initialRawProps = RawProps(folly::parseJson(R"json({
    "zIndex": 10,
    "borderColor": 1,
    "$conditional": {
      "opacity": {
        "default": 1.0,
        "@media (prefers-color-scheme: dark)": 0.25
      },
      "borderTopColor": {
        "default": null,
        "@media(prefers-color-scheme: dark)": 2
      }
    }
  })json"));

  auto props =
      descriptor.cloneProps(context, nullptr, std::move(initialRawProps));
  auto viewProps = std::static_pointer_cast<const ViewProps>(props);
  ASSERT_NE(viewProps->conditionalPropsState, nullptr);
  EXPECT_EQ(viewProps->zIndex, 10);
  EXPECT_FLOAT_EQ(viewProps->opacity, 1.0f);
  EXPECT_TRUE(viewProps->borderColors.all.has_value());
  EXPECT_FALSE(viewProps->borderColors.top.has_value());

  // Unrelated plain update preserves the exact shared ConditionalPropsState.
  auto updatedProps = descriptor.cloneProps(
      context, props, RawProps(folly::parseJson(R"({"zIndex": 20})")));
  auto updatedViewProps =
      std::static_pointer_cast<const ViewProps>(updatedProps);
  EXPECT_EQ(updatedViewProps->zIndex, 20);
  EXPECT_FLOAT_EQ(updatedViewProps->opacity, 1.0f);
  EXPECT_EQ(
      updatedViewProps->conditionalPropsState,
      viewProps->conditionalPropsState);

  // Refresh to same scheme -> nullptr (skip clone).
  EXPECT_EQ(
      descriptor.clonePropsWithMediaFeatures(context, updatedProps, kLight),
      nullptr);

  // Refresh to Dark -> lazily applies changed conditional entries.
  auto darkProps =
      descriptor.clonePropsWithMediaFeatures(context, updatedProps, kDark);
  ASSERT_NE(darkProps, nullptr);
  auto darkViewProps = std::static_pointer_cast<const ViewProps>(darkProps);
  EXPECT_EQ(darkViewProps->zIndex, 20);
  EXPECT_FLOAT_EQ(darkViewProps->opacity, 0.25f);
  EXPECT_TRUE(darkViewProps->borderColors.all.has_value());
  EXPECT_TRUE(darkViewProps->borderColors.top.has_value());
  EXPECT_EQ(
      darkViewProps->conditionalPropsState->values,
      updatedViewProps->conditionalPropsState->values);

  // Refresh to Dark again -> nullptr (skip clone).
  EXPECT_EQ(
      descriptor.clonePropsWithMediaFeatures(context, darkProps, kDark),
      nullptr);

  // Refresh back to Light -> restores defaults including null borderTopColor.
  auto backToLightProps =
      descriptor.clonePropsWithMediaFeatures(context, darkProps, kLight);
  ASSERT_NE(backToLightProps, nullptr);
  auto backToLightViewProps =
      std::static_pointer_cast<const ViewProps>(backToLightProps);
  EXPECT_FLOAT_EQ(backToLightViewProps->opacity, 1.0f);
  EXPECT_TRUE(backToLightViewProps->borderColors.all.has_value());
  EXPECT_FALSE(backToLightViewProps->borderColors.top.has_value());

  // Plain update replaces `opacity` condition while keeping `borderTopColor`.
  auto replacedProps = descriptor.cloneProps(
      context,
      backToLightProps,
      RawProps(folly::parseJson(R"({"opacity": 0.75})")));
  auto replacedViewProps =
      std::static_pointer_cast<const ViewProps>(replacedProps);
  EXPECT_FLOAT_EQ(replacedViewProps->opacity, 0.75f);
  ASSERT_NE(replacedViewProps->conditionalPropsState, nullptr);
  EXPECT_FALSE(replacedViewProps->conditionalPropsState->values->containsProp(
      "opacity"));
  EXPECT_TRUE(replacedViewProps->conditionalPropsState->values->containsProp(
      "borderTopColor"));

  // Switching to Dark now updates `borderTopColor` without touching plain
  // `opacity`.
  auto darkAfterReplace =
      descriptor.clonePropsWithMediaFeatures(context, replacedProps, kDark);
  ASSERT_NE(darkAfterReplace, nullptr);
  auto darkAfterReplaceView =
      std::static_pointer_cast<const ViewProps>(darkAfterReplace);
  EXPECT_FLOAT_EQ(darkAfterReplaceView->opacity, 0.75f);
  EXPECT_TRUE(darkAfterReplaceView->borderColors.top.has_value());
}

TEST_F(ConditionalValuesTest, mergesNewConditionalWhenSourceIsOutdated) {
  auto container = makeContextContainer(kLight);
  ViewComponentDescriptor descriptor(makeDescriptorParams(container));
  PropsParserContext context{SurfaceId{1}, *container};

  auto props =
      descriptor.cloneProps(context, nullptr, RawProps(folly::parseJson(R"json({
        "$conditional": {
          "opacity": {
            "default": 1.0,
            "@media (prefers-color-scheme: dark)": 0.4
          }
        }
      })json")));

  setStoreFeatures(*container, kDark);

  auto updated =
      descriptor.cloneProps(context, props, RawProps(folly::parseJson(R"json({
        "$conditional": {
          "zIndex": {
            "default": 1,
            "@media(prefers-color-scheme: dark)": 9
          }
        }
      })json")));
  auto viewProps = std::static_pointer_cast<const ViewProps>(updated);
  EXPECT_FLOAT_EQ(viewProps->opacity, 0.4f);
  EXPECT_EQ(viewProps->zIndex, 9);
  ASSERT_NE(viewProps->conditionalPropsState, nullptr);
  EXPECT_EQ(viewProps->conditionalPropsState->resolvedFor, kDark);
}

TEST_F(
    ConditionalValuesTest,
    resolvesJsiPayloadsPreservingConditionDeclarationOrder) {
  auto runtime = facebook::hermes::makeHermesRuntime();
  auto container = makeContextContainer(kDark);
  ViewComponentDescriptor descriptor(makeDescriptorParams(container));
  PropsParserContext context{SurfaceId{1}, *container};

  auto jsObject = runtime
                      ->evaluateJavaScript(
                          std::make_shared<jsi::StringBuffer>(R"(({
                            zIndex: 7,
                            shadowOffset: {width: 3, height: 4},
                            $conditional: {
                              opacity: {
                                default: 1.0,
                                '@media (prefers-color-scheme: dark)': 0.2,
                                '@media(prefers-color-scheme: dark)': 0.6,
                                '@media (orientation: landscape)': 0.9
                              }
                            }
                          }))"),
                          "test.js")
                      .asObject(*runtime);

  auto props = descriptor.cloneProps(
      context, nullptr, RawProps(*runtime, jsi::Value(*runtime, jsObject)));
  auto viewProps = std::static_pointer_cast<const ViewProps>(props);
  EXPECT_EQ(viewProps->zIndex, 7);
  EXPECT_FLOAT_EQ(viewProps->shadowOffset.width, 3.0f);
  EXPECT_FLOAT_EQ(viewProps->shadowOffset.height, 4.0f);
  // Last matching dark condition in JS insertion order wins.
  EXPECT_FLOAT_EQ(viewProps->opacity, 0.6f);
  ASSERT_NE(viewProps->conditionalPropsState, nullptr);

  auto lightProps =
      descriptor.clonePropsWithMediaFeatures(context, props, kLight);
  ASSERT_NE(lightProps, nullptr);
  auto lightViewProps = std::static_pointer_cast<const ViewProps>(lightProps);
  EXPECT_FLOAT_EQ(lightViewProps->opacity, 1.0f);
  EXPECT_FLOAT_EQ(lightViewProps->shadowOffset.width, 3.0f);
}

TEST_F(ConditionalValuesTest, featureFlagOffIgnoresConditionalPayload) {
  setFlags(false, true);
  auto container = makeContextContainer(kDark);
  ViewComponentDescriptor descriptor(makeDescriptorParams(container));
  PropsParserContext context{SurfaceId{1}, *container};

  auto props =
      descriptor.cloneProps(context, nullptr, RawProps(folly::parseJson(R"json({
        "zIndex": 3,
        "$conditional": {
          "opacity": {
            "default": 1.0,
            "@media (prefers-color-scheme: dark)": 0.2
          }
        }
      })json")));
  auto viewProps = std::static_pointer_cast<const ViewProps>(props);
  EXPECT_EQ(viewProps->zIndex, 3);
  EXPECT_FLOAT_EQ(viewProps->opacity, 1.0f);
  EXPECT_EQ(viewProps->conditionalPropsState, nullptr);
}

TEST_F(ConditionalValuesTest, iteratorSetterOffIgnoresConditionalPayload) {
  setFlags(true, false);
  auto container = makeContextContainer(kDark);
  ViewComponentDescriptor descriptor(makeDescriptorParams(container));
  PropsParserContext context{SurfaceId{1}, *container};

  auto props =
      descriptor.cloneProps(context, nullptr, RawProps(folly::parseJson(R"json({
        "zIndex": 3,
        "$conditional": {
          "opacity": {
            "default": 1.0,
            "@media (prefers-color-scheme: dark)": 0.2
          }
        }
      })json")));
  auto viewProps = std::static_pointer_cast<const ViewProps>(props);
  EXPECT_EQ(viewProps->zIndex, 3);
  EXPECT_FLOAT_EQ(viewProps->opacity, 1.0f);
  EXPECT_EQ(viewProps->conditionalPropsState, nullptr);
}

TEST_F(
    ConditionalValuesTest,
    clearingConditionalObjectWithNullResetsAllConditionalProps) {
  auto container = makeContextContainer(kDark);
  ViewComponentDescriptor descriptor(makeDescriptorParams(container));
  PropsParserContext context{SurfaceId{1}, *container};

  auto props =
      descriptor.cloneProps(context, nullptr, RawProps(folly::parseJson(R"json({
        "$conditional": {
          "opacity": {
            "default": 1.0,
            "@media (prefers-color-scheme: dark)": 0.25
          },
          "zIndex": {
            "default": 1,
            "@media(prefers-color-scheme: dark)": 9
          }
        }
      })json")));
  auto initialViewProps = std::static_pointer_cast<const ViewProps>(props);
  EXPECT_FLOAT_EQ(initialViewProps->opacity, 0.25f);
  EXPECT_EQ(initialViewProps->zIndex, 9);
  ASSERT_NE(initialViewProps->conditionalPropsState, nullptr);

  // Clear `$conditional` with null while overriding `zIndex` with a plain
  // value.
  auto cleared = descriptor.cloneProps(
      context,
      props,
      RawProps(folly::parseJson(R"({"$conditional": null, "zIndex": 4})")));
  auto clearedViewProps = std::static_pointer_cast<const ViewProps>(cleared);
  EXPECT_EQ(clearedViewProps->conditionalPropsState, nullptr);
  EXPECT_FLOAT_EQ(clearedViewProps->opacity, 1.0f);
  EXPECT_EQ(clearedViewProps->zIndex, 4);

  // Subsequent media feature changes must not re-apply cleared conditions.
  EXPECT_EQ(
      descriptor.clonePropsWithMediaFeatures(context, cleared, kLight),
      nullptr);
}

} // namespace facebook::react
