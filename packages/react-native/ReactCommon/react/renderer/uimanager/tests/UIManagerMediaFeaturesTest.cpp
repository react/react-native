/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <memory>

#include <gtest/gtest.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/core/MediaFeatures.h>
#include <react/renderer/uimanager/UIManager.h>

namespace facebook::react {

namespace {

const MediaFeatures kDark{.colorScheme = ColorScheme::Dark};

class ConditionalStyleValuesFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableConditionalStyleValues() override {
    return true;
  }
};

class UIManagerMediaFeaturesTest : public ::testing::Test {
 protected:
  UIManagerMediaFeaturesTest() {
    ReactNativeFeatureFlags::dangerouslyReset();
    contextContainer_->insert(kMediaFeaturesStoreKey, store_);
  }

  ~UIManagerMediaFeaturesTest() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }

  std::unique_ptr<UIManager> createUIManager() {
    RuntimeExecutor runtimeExecutor =
        [](std::function<void(jsi::Runtime & runtime)>&& /*callback*/) {};
    return std::make_unique<UIManager>(runtimeExecutor, contextContainer_);
  }

  std::shared_ptr<ContextContainer> contextContainer_ =
      std::make_shared<ContextContainer>();
  std::shared_ptr<MediaFeaturesStore> store_ =
      std::make_shared<MediaFeaturesStore>();
};

} // namespace

TEST_F(UIManagerMediaFeaturesTest, setsTheMediaFeaturesOfTheStore) {
  ReactNativeFeatureFlags::override(
      std::make_unique<ConditionalStyleValuesFlags>());
  auto uiManager = createUIManager();

  uiManager->setMediaFeatures(kDark);
  EXPECT_EQ(store_->get(), kDark);
  EXPECT_EQ(getMediaFeatures(contextContainer_.get()), kDark);

  uiManager->setMediaFeatures({});
  EXPECT_EQ(store_->get(), MediaFeatures{});
}

TEST_F(UIManagerMediaFeaturesTest, doesNothingWhenTheFeatureFlagIsOff) {
  auto uiManager = createUIManager();

  uiManager->setMediaFeatures(kDark);
  EXPECT_EQ(store_->get(), MediaFeatures{});
}

} // namespace facebook::react
