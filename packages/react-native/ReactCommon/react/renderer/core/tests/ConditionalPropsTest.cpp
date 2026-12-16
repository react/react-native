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
#include <react/renderer/core/ConditionalProps.h>

#include "TestComponent.h"

namespace facebook::react {

namespace {

const MediaFeatures kLight{.colorScheme = ColorScheme::Light};
const MediaFeatures kDark{.colorScheme = ColorScheme::Dark};

class ConditionalStyleFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  ConditionalStyleFlags(bool conditionalStyleValues, bool iteratorSetter)
      : conditionalStyleValues_(conditionalStyleValues),
        iteratorSetter_(iteratorSetter) {}

  bool enableConditionalStyleValues() override {
    return conditionalStyleValues_;
  }

  bool enableCppPropsIteratorSetter() override {
    return iteratorSetter_;
  }

 private:
  bool conditionalStyleValues_;
  bool iteratorSetter_;
};

std::shared_ptr<const ContextContainer> makeContextContainer(
    const std::shared_ptr<MediaFeaturesStore>& store) {
  auto container = std::make_shared<const ContextContainer>();
  container->insert(kMediaFeaturesStoreKey, store);
  return container;
}

std::shared_ptr<const ViewProps> asViewProps(const Props::Shared& props) {
  return std::static_pointer_cast<const ViewProps>(props);
}

} // namespace

class ConditionalPropsTest : public ::testing::Test {
 protected:
  ConditionalPropsTest() {
    setFlags(true, true);
  }

  ~ConditionalPropsTest() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }

  static void setFlags(bool conditionalStyleValues, bool iteratorSetter) {
    ReactNativeFeatureFlags::dangerouslyReset();
    ReactNativeFeatureFlags::override(
        std::make_unique<ConditionalStyleFlags>(
            conditionalStyleValues, iteratorSetter));
  }

  template <typename DescriptorT = ViewComponentDescriptor>
  DescriptorT makeDescriptor() const {
    return DescriptorT(
        ComponentDescriptorParameters{
            .eventDispatcher = {},
            .contextContainer = container_,
            .flavor = nullptr});
  }

  Props::Shared clone(const Props::Shared& props, const char* json) const {
    return descriptor_.cloneProps(
        context_, props, RawProps(folly::parseJson(json)));
  }

  std::shared_ptr<MediaFeaturesStore> store_ =
      std::make_shared<MediaFeaturesStore>();
  std::shared_ptr<const ContextContainer> container_ =
      makeContextContainer(store_);
  ViewComponentDescriptor descriptor_ = makeDescriptor();
  PropsParserContext context_{SurfaceId{1}, *container_};
};

TEST_F(ConditionalPropsTest, resolvesForTheMediaFeaturesInTheStore) {
  const char* json = R"json({
    "zIndex": 10,
    "$conditional": {
      "opacity": {
        "default": 1.0,
        "@media (prefers-color-scheme: dark)": 0.25
      }
    }
  })json";

  auto light = asViewProps(clone(nullptr, json));
  EXPECT_EQ(light->zIndex, 10);
  EXPECT_FLOAT_EQ(light->opacity, 1.0f);
  ASSERT_NE(light->resolvedConditionalValues, nullptr);
  EXPECT_EQ(light->resolvedConditionalValues->resolvedFor, kLight);

  store_->set(kDark);
  auto dark = asViewProps(clone(nullptr, json));
  EXPECT_FLOAT_EQ(dark->opacity, 0.25f);
  EXPECT_EQ(dark->resolvedConditionalValues->resolvedFor, kDark);
}

TEST_F(ConditionalPropsTest, deduplicatesConditionsAndHandlesEdgeCases) {
  // `zIndex` has no valid condition (its default is applied as a plain
  // value), `shadowOpacity` is not an object and `shadowRadius` has no
  // `default` (both reset to null), and `borderTopColor` shares the dark
  // condition with `opacity`.
  auto props = asViewProps(clone(nullptr, R"json({
    "$conditional": {
      "opacity": {
        "default": 0.75,
        "@media (prefers-color-scheme: dark)": 0.5
      },
      "shadowRadius": {
        "@media (prefers-color-scheme: dark)": 8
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
  })json"));

  ASSERT_NE(props->resolvedConditionalValues, nullptr);
  const auto& values = *props->resolvedConditionalValues->values;
  EXPECT_EQ(values.conditions.size(), 1u);
  EXPECT_TRUE(values.containsProp("opacity"));
  EXPECT_TRUE(values.containsProp("borderTopColor"));
  EXPECT_FALSE(values.containsProp("zIndex"));
  EXPECT_FALSE(values.containsProp("shadowOpacity"));
  EXPECT_FALSE(values.containsProp("shadowRadius"));
  EXPECT_FLOAT_EQ(props->opacity, 0.75f);
  EXPECT_EQ(props->zIndex, 4);
}

TEST_F(ConditionalPropsTest, anUnrelatedUpdateSharesTheResolvedValues) {
  auto props = clone(nullptr, R"json({
    "$conditional": {
      "opacity": {"default": 1.0, "@media (prefers-color-scheme: dark)": 0.25}
    }
  })json");
  auto updated = asViewProps(clone(props, R"({"zIndex": 20})"));

  EXPECT_EQ(updated->zIndex, 20);
  EXPECT_FLOAT_EQ(updated->opacity, 1.0f);
  EXPECT_EQ(
      updated->resolvedConditionalValues, props->resolvedConditionalValues);
}

TEST_F(ConditionalPropsTest, aPlainValueRemovesTheConditionalValue) {
  auto props = clone(nullptr, R"json({
    "$conditional": {
      "opacity": {"default": 1.0, "@media (prefers-color-scheme: dark)": 0.5},
      "zIndex": {"default": 1, "@media (prefers-color-scheme: light)": 3}
    }
  })json");
  auto initial = asViewProps(props);
  EXPECT_EQ(initial->resolvedConditionalValues->values->conditions.size(), 2u);
  EXPECT_EQ(initial->zIndex, 3);

  // The `light` condition of `zIndex` is not used anymore.
  auto first = clone(props, R"({"zIndex": 7})");
  auto firstProps = asViewProps(first);
  ASSERT_NE(firstProps->resolvedConditionalValues, nullptr);
  const auto& values = *firstProps->resolvedConditionalValues->values;
  ASSERT_EQ(values.conditions.size(), 1u);
  EXPECT_EQ(values.conditions[0].colorScheme, ColorScheme::Dark);
  EXPECT_TRUE(values.containsProp("opacity"));
  EXPECT_FALSE(values.containsProp("zIndex"));
  EXPECT_EQ(firstProps->zIndex, 7);

  // The last conditional value is removed: no resolved values are left.
  auto second = asViewProps(clone(first, R"({"opacity": 0.75})"));
  EXPECT_EQ(second->resolvedConditionalValues, nullptr);
  EXPECT_FLOAT_EQ(second->opacity, 0.75f);
}

TEST_F(ConditionalPropsTest, mergesNewValuesWhenTheSourceIsOutdated) {
  auto props = clone(nullptr, R"json({
    "$conditional": {
      "opacity": {"default": 1.0, "@media (prefers-color-scheme: dark)": 0.4}
    }
  })json");
  EXPECT_FLOAT_EQ(asViewProps(props)->opacity, 1.0f);

  store_->set(kDark);
  auto updated = asViewProps(clone(props, R"json({
    "$conditional": {
      "zIndex": {"default": 1, "@media(prefers-color-scheme: dark)": 9}
    }
  })json"));

  // The kept `opacity` is resolved again for the new media features.
  EXPECT_FLOAT_EQ(updated->opacity, 0.4f);
  EXPECT_EQ(updated->zIndex, 9);
  EXPECT_TRUE(
      updated->resolvedConditionalValues->values->containsProp("opacity"));
  EXPECT_EQ(updated->resolvedConditionalValues->resolvedFor, kDark);
}

TEST_F(ConditionalPropsTest, aNullConditionalPropResetsAllConditionalProps) {
  store_->set(kDark);
  auto props = clone(nullptr, R"json({
    "$conditional": {
      "opacity": {"default": 1.0, "@media (prefers-color-scheme: dark)": 0.25},
      "zIndex": {"default": 1, "@media(prefers-color-scheme: dark)": 9}
    }
  })json");
  EXPECT_FLOAT_EQ(asViewProps(props)->opacity, 0.25f);
  EXPECT_EQ(asViewProps(props)->zIndex, 9);

  // `zIndex` gets a plain value in the same payload; `opacity` is reset.
  auto cleared =
      asViewProps(clone(props, R"({"$conditional": null, "zIndex": 4})"));
  EXPECT_EQ(cleared->resolvedConditionalValues, nullptr);
  EXPECT_FLOAT_EQ(cleared->opacity, 1.0f);
  EXPECT_EQ(cleared->zIndex, 4);
}

TEST_F(ConditionalPropsTest, theLastMatchingConditionInJSOrderWins) {
  store_->set(kDark);
  auto runtime = facebook::hermes::makeHermesRuntime();
  auto payload = runtime->evaluateJavaScript(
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
      "test.js");

  auto props = asViewProps(
      descriptor_.cloneProps(context_, nullptr, RawProps(*runtime, payload)));
  EXPECT_EQ(props->zIndex, 7);
  EXPECT_FLOAT_EQ(props->shadowOffset.width, 3.0f);
  EXPECT_FLOAT_EQ(props->opacity, 0.6f);
  ASSERT_NE(props->resolvedConditionalValues, nullptr);
}

TEST_F(ConditionalPropsTest, aRefreshPatchHasOnlyTheChangedValues) {
  auto props = clone(nullptr, R"json({
    "$conditional": {
      "opacity": {"default": 1.0, "@media (prefers-color-scheme: dark)": 0.5},
      "borderTopColor": {"default": null, "@media(prefers-color-scheme: dark)": 2},
      "zIndex": {"default": 1, "@media (prefers-color-scheme: light)": 3}
    }
  })json");
  const auto& resolved = *props->resolvedConditionalValues;

  ResolvedConditionalValues nextResolved{};
  auto patch = prepareConditionalValuesRefresh(resolved, kDark, nextResolved);
  ASSERT_TRUE(patch.has_value());
  EXPECT_EQ(*patch, folly::parseJson(R"json({
    "opacity": 0.5,
    "borderTopColor": 2,
    "zIndex": 1
  })json"));
  EXPECT_EQ(nextResolved.values, resolved.values);
  EXPECT_EQ(nextResolved.resolvedFor, kDark);

  // No change for the same media features, or without the feature flag.
  ResolvedConditionalValues unused{};
  EXPECT_FALSE(
      prepareConditionalValuesRefresh(resolved, kLight, unused).has_value());
  setFlags(false, true);
  EXPECT_FALSE(
      prepareConditionalValuesRefresh(resolved, kDark, unused).has_value());
}

TEST_F(ConditionalPropsTest, clonesThePropsForNewMediaFeatures) {
  auto props = clone(nullptr, R"json({
    "zIndex": 10,
    "borderColor": 1,
    "$conditional": {
      "opacity": {"default": 1.0, "@media (prefers-color-scheme: dark)": 0.25},
      "borderTopColor": {"default": null, "@media(prefers-color-scheme: dark)": 2}
    }
  })json");

  // The props are already resolved for these media features.
  EXPECT_EQ(
      descriptor_.clonePropsWithMediaFeatures(context_, props, kLight),
      nullptr);

  auto dark = asViewProps(
      descriptor_.clonePropsWithMediaFeatures(context_, props, kDark));
  ASSERT_NE(dark, nullptr);
  EXPECT_EQ(dark->zIndex, 10);
  EXPECT_FLOAT_EQ(dark->opacity, 0.25f);
  EXPECT_TRUE(dark->borderColors.all.has_value());
  EXPECT_TRUE(dark->borderColors.top.has_value());
  EXPECT_EQ(dark->resolvedConditionalValues->resolvedFor, kDark);
  EXPECT_EQ(
      dark->resolvedConditionalValues->values,
      props->resolvedConditionalValues->values);
  EXPECT_EQ(
      descriptor_.clonePropsWithMediaFeatures(context_, dark, kDark), nullptr);

  // Back to light: the default `null` removes the top border color again.
  auto light = asViewProps(
      descriptor_.clonePropsWithMediaFeatures(context_, dark, kLight));
  ASSERT_NE(light, nullptr);
  EXPECT_FLOAT_EQ(light->opacity, 1.0f);
  EXPECT_TRUE(light->borderColors.all.has_value());
  EXPECT_FALSE(light->borderColors.top.has_value());

  // After a plain `opacity`, only `borderTopColor` changes.
  auto plainOpacity = clone(light, R"({"opacity": 0.75})");
  auto darkAgain = asViewProps(
      descriptor_.clonePropsWithMediaFeatures(context_, plainOpacity, kDark));
  ASSERT_NE(darkAgain, nullptr);
  EXPECT_FLOAT_EQ(darkAgain->opacity, 0.75f);
  EXPECT_TRUE(darkAgain->borderColors.top.has_value());
}

TEST_F(ConditionalPropsTest, doesNotClonePropsWithoutConditionalValues) {
  EXPECT_EQ(
      descriptor_.clonePropsWithMediaFeatures(context_, nullptr, kDark),
      nullptr);
  auto plain = clone(nullptr, R"({"opacity": 0.5})");
  EXPECT_EQ(
      descriptor_.clonePropsWithMediaFeatures(context_, plain, kDark), nullptr);

  auto cleared = clone(
      clone(nullptr, R"json({
        "$conditional": {
          "opacity": {"default": 1.0, "@media (prefers-color-scheme: dark)": 0.25}
        }
      })json"),
      R"({"$conditional": null})");
  EXPECT_EQ(
      descriptor_.clonePropsWithMediaFeatures(context_, cleared, kDark),
      nullptr);
}

TEST_F(ConditionalPropsTest, aRefreshKeepsTheJSOrder) {
  auto runtime = facebook::hermes::makeHermesRuntime();
  auto payload = runtime->evaluateJavaScript(
      std::make_shared<jsi::StringBuffer>(R"(({
        $conditional: {
          opacity: {
            default: 1.0,
            '@media (prefers-color-scheme: dark)': 0.2,
            '@media(prefers-color-scheme: dark)': 0.6
          }
        }
      }))"),
      "test.js");
  auto props =
      descriptor_.cloneProps(context_, nullptr, RawProps(*runtime, payload));
  EXPECT_FLOAT_EQ(asViewProps(props)->opacity, 1.0f);

  auto dark = asViewProps(
      descriptor_.clonePropsWithMediaFeatures(context_, props, kDark));
  ASSERT_NE(dark, nullptr);
  EXPECT_FLOAT_EQ(dark->opacity, 0.6f);
}

TEST_F(ConditionalPropsTest, usesTheStoreOfTheDescriptor) {
  store_->set(kDark);
  // `ShadowNode::clone` passes an empty container when it applies the
  // `setNativeProps` props again.
  ContextContainer emptyContainer;
  PropsParserContext emptyContext{SurfaceId{1}, emptyContainer};

  auto props = asViewProps(descriptor_.cloneProps(
      emptyContext, nullptr, RawProps(folly::parseJson(R"json({
        "$conditional": {
          "opacity": {"default": 1.0, "@media (prefers-color-scheme: dark)": 0.25}
        }
      })json"))));
  EXPECT_FLOAT_EQ(props->opacity, 0.25f);
}

TEST_F(ConditionalPropsTest, ignoresTheConditionalPropWithoutTheFeatureFlag) {
  setFlags(false, true);
  store_->set(kDark);
  auto props = asViewProps(clone(nullptr, R"json({
    "zIndex": 3,
    "$conditional": {
      "opacity": {"default": 0.5, "@media (prefers-color-scheme: dark)": 0.2}
    }
  })json"));
  EXPECT_EQ(props->zIndex, 3);
  EXPECT_FLOAT_EQ(props->opacity, 1.0f);
  EXPECT_EQ(props->resolvedConditionalValues, nullptr);
}

TEST_F(
    ConditionalPropsTest,
    ignoresTheConditionalPropWithoutTheIteratorSetter) {
  setFlags(true, false);
  store_->set(kDark);
  auto props = asViewProps(clone(nullptr, R"json({
    "zIndex": 3,
    "$conditional": {
      "opacity": {"default": 0.5, "@media (prefers-color-scheme: dark)": 0.2}
    }
  })json"));
  EXPECT_EQ(props->zIndex, 3);
  EXPECT_FLOAT_EQ(props->opacity, 1.0f);
  EXPECT_EQ(props->resolvedConditionalValues, nullptr);
}

TEST_F(ConditionalPropsTest, ignoresTheConditionalPropOnTheClassicPath) {
  // `TestProps` does not declare its own `setProp`, so it always uses the
  // classic path, as codegen components do.
  static_assert(!HasIteratorSetterCtor<TestProps>);
  store_->set(kDark);
  auto descriptor = makeDescriptor<TestComponentDescriptor>();
  auto props = std::static_pointer_cast<const TestProps>(descriptor.cloneProps(
      context_, nullptr, RawProps(folly::parseJson(R"json({
        "$conditional": {
          "opacity": {"default": 0.5, "@media (prefers-color-scheme: dark)": 0.2}
        }
      })json"))));
  EXPECT_FLOAT_EQ(props->opacity, 1.0f);
  EXPECT_EQ(props->resolvedConditionalValues, nullptr);
}

TEST_F(ConditionalPropsTest, patchesTheAndroidRawProps) {
  auto rawProps = folly::parseJson(R"json({
    "zIndex": 1,
    "$conditional": {"opacity": {"default": 1.0}}
  })json");
  applyConditionalPatchesToDynamicProps(
      rawProps, {{"opacity", 0.25}, {"borderTopColor", nullptr}});

  EXPECT_EQ(rawProps, folly::parseJson(R"json({
    "zIndex": 1,
    "opacity": 0.25,
    "borderTopColor": null
  })json"));
}

} // namespace facebook::react
