/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDynamicProvider.h>
#include <react/featureflags/ReactNativeFeatureFlagsOverridesOSSCanary.h>
#include <react/featureflags/ReactNativeFeatureFlagsOverridesOSSExperimental.h>
#include <react/featureflags/ReactNativeFeatureFlagsOverridesOSSStable.h>

namespace facebook::react {

class ReactNativeFeatureFlagsDynamicProviderTest : public testing::Test {
 protected:
  void TearDown() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }
};

TEST_F(ReactNativeFeatureFlagsDynamicProviderTest, providesDefaults) {
  auto values = folly::dynamic::object();

  ReactNativeFeatureFlags::override(
      std::make_unique<ReactNativeFeatureFlagsDynamicProvider>(
          std::move(values)));

  EXPECT_EQ(ReactNativeFeatureFlags::commonTestFlag(), false);
}

TEST_F(ReactNativeFeatureFlagsDynamicProviderTest, providesDynamicOverrides) {
  folly::dynamic values = folly::dynamic::object();

  values["commonTestFlag"] = true;

  ReactNativeFeatureFlags::override(
      std::make_unique<ReactNativeFeatureFlagsDynamicProvider>(values));

  EXPECT_EQ(ReactNativeFeatureFlags::commonTestFlag(), true);
}

TEST_F(
    ReactNativeFeatureFlagsDynamicProviderTest,
    acceptsWholeNumbersForNumberFlags) {
  folly::dynamic values = folly::dynamic::object();

  values["preparedTextCacheSize"] = 2000;
  values["virtualViewPrerenderRatio"] = 2.5;

  ReactNativeFeatureFlags::override(
      std::make_unique<ReactNativeFeatureFlagsDynamicProvider>(values));

  EXPECT_EQ(ReactNativeFeatureFlags::preparedTextCacheSize(), 2000.0);
  EXPECT_EQ(ReactNativeFeatureFlags::virtualViewPrerenderRatio(), 2.5);
}

TEST_F(ReactNativeFeatureFlagsDynamicProviderTest, fallsBackToBaseProvider) {
  class BaseFeatureFlags : public ReactNativeFeatureFlagsDefaults {
   public:
    bool commonTestFlag() override {
      return true;
    }

    bool cdpInteractionMetricsEnabled() override {
      return true;
    }
  };

  folly::dynamic values = folly::dynamic::object();

  values["commonTestFlag"] = false;

  ReactNativeFeatureFlags::override(
      std::make_unique<ReactNativeFeatureFlagsDynamicProvider>(
          values, std::make_unique<BaseFeatureFlags>()));

  EXPECT_EQ(ReactNativeFeatureFlags::commonTestFlag(), false);
  EXPECT_EQ(ReactNativeFeatureFlags::cdpInteractionMetricsEnabled(), true);
}

TEST_F(
    ReactNativeFeatureFlagsDynamicProviderTest,
    takesPrecedenceOverReleaseLevelProviders) {
  folly::dynamic values = folly::dynamic::object();

  values["enableResizeObserverByDefault"] = false;
  values["commonTestFlag"] = true;

  ReactNativeFeatureFlagsDynamicProvider stable(
      values, std::make_unique<ReactNativeFeatureFlagsOverridesOSSStable>());
  ReactNativeFeatureFlagsDynamicProvider canary(
      values, std::make_unique<ReactNativeFeatureFlagsOverridesOSSCanary>());
  ReactNativeFeatureFlagsDynamicProvider experimental(
      values,
      std::make_unique<ReactNativeFeatureFlagsOverridesOSSExperimental>());

  EXPECT_EQ(
      ReactNativeFeatureFlagsOverridesOSSCanary()
          .enableResizeObserverByDefault(),
      true);

  EXPECT_EQ(stable.enableResizeObserverByDefault(), false);
  EXPECT_EQ(canary.enableResizeObserverByDefault(), false);
  EXPECT_EQ(experimental.enableResizeObserverByDefault(), false);

  EXPECT_EQ(stable.commonTestFlag(), true);
  EXPECT_EQ(canary.commonTestFlag(), true);
  EXPECT_EQ(experimental.commonTestFlag(), true);

  EXPECT_EQ(stable.enableIntersectionObserverByDefault(), false);
  EXPECT_EQ(canary.enableIntersectionObserverByDefault(), true);
  EXPECT_EQ(experimental.enableIntersectionObserverByDefault(), true);
}

TEST_F(ReactNativeFeatureFlagsDynamicProviderTest, reportsUnknownFlagNames) {
  folly::dynamic values = folly::dynamic::object();

  values["commonTestFlag"] = true;
  values["removedFlag"] = true;

  ReactNativeFeatureFlagsDynamicProvider provider(values);

  EXPECT_EQ(
      provider.getUnknownFlagNames(), std::vector<std::string>{"removedFlag"});
}

TEST_F(ReactNativeFeatureFlagsDynamicProviderTest, reportsMistypedFlagNames) {
  folly::dynamic values = folly::dynamic::object();

  values["commonTestFlag"] = "true";
  values["cdpInteractionMetricsEnabled"] = true;
  values["preparedTextCacheSize"] = 2000;
  values["virtualViewPrerenderRatio"] = nullptr;
  values["removedFlag"] = 12;

  ReactNativeFeatureFlagsDynamicProvider provider(values);

  EXPECT_EQ(
      provider.getMistypedFlagNames(),
      std::vector<std::string>{"commonTestFlag"});
}

TEST_F(
    ReactNativeFeatureFlagsDynamicProviderTest,
    providesJsOnlyFlagOverrides) {
  folly::dynamic values = folly::dynamic::object();

  values["commonTestFlag"] = true;
  values["jsOnlyTestFlag"] = true;

  ReactNativeFeatureFlags::override(
      std::make_unique<ReactNativeFeatureFlagsDynamicProvider>(values));

  EXPECT_EQ(
      ReactNativeFeatureFlags::jsOnlyFlagOverrides(),
      (ReactNativeFeatureFlagsJsOnlyOverrides{{"jsOnlyTestFlag", true}}));
}

TEST_F(
    ReactNativeFeatureFlagsDynamicProviderTest,
    layersJsOnlyFlagOverridesOverBaseProvider) {
  class BaseProvider : public ReactNativeFeatureFlagsDefaults {
   public:
    ReactNativeFeatureFlagsJsOnlyOverrides jsOnlyFlagOverrides() override {
      return {{"jsOnlyTestFlag", true}, {"flagFromBaseProvider", 2.0}};
    }
  };

  folly::dynamic values = folly::dynamic::object();

  values["jsOnlyTestFlag"] = false;

  ReactNativeFeatureFlagsDynamicProvider provider(
      values, std::make_unique<BaseProvider>());

  EXPECT_EQ(
      provider.jsOnlyFlagOverrides(),
      (ReactNativeFeatureFlagsJsOnlyOverrides{
          {"jsOnlyTestFlag", false}, {"flagFromBaseProvider", 2.0}}));
}

TEST_F(
    ReactNativeFeatureFlagsDynamicProviderTest,
    validatesJsOnlyFlagNamesAndTypes) {
  folly::dynamic values = folly::dynamic::object();

  values["jsOnlyTestFlag"] = "true";
  values["removedFlag"] = true;

  ReactNativeFeatureFlagsDynamicProvider provider(values);

  EXPECT_EQ(
      provider.getUnknownFlagNames(), std::vector<std::string>{"removedFlag"});
  EXPECT_EQ(
      provider.getMistypedFlagNames(),
      std::vector<std::string>{"jsOnlyTestFlag"});
}

TEST_F(
    ReactNativeFeatureFlagsDynamicProviderTest,
    throwsWithIncorrectFlagTypes) {
  folly::dynamic values = folly::dynamic::object();

  values["commonTestFlag"] = 12;

  ReactNativeFeatureFlags::override(
      std::make_unique<ReactNativeFeatureFlagsDynamicProvider>(values));

  try {
    ReactNativeFeatureFlags::commonTestFlag();
    FAIL()
        << "Expected ReactNativeFeatureFlags::commonTestFlag() to throw an exception";
  } catch (const std::runtime_error& e) {
    EXPECT_STREQ(
        "TypeError: expected dynamic type 'boolean', but had type 'int64'",
        e.what());
  }
}

TEST_F(ReactNativeFeatureFlagsDynamicProviderTest, throwsWithNonObjectValues) {
  folly::dynamic values = folly::dynamic("string");

  try {
    auto provider =
        std::make_unique<ReactNativeFeatureFlagsDynamicProvider>(values);
    FAIL()
        << "Expected ReactNativeFeatureFlagsDynamicProvider constructor to throw an exception";
  } catch (const std::invalid_argument& e) {
    EXPECT_STREQ(
        "ReactNativeFeatureFlagsDynamicProvider: values must be an object",
        e.what());
  }
}

} // namespace facebook::react
