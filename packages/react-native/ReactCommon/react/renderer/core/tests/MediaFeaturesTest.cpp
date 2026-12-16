/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>

#include <react/renderer/core/MediaFeatures.h>

namespace facebook::react {

TEST(MediaFeaturesTest, defaultColorSchemeIsLight) {
  MediaFeatures features{};
  EXPECT_EQ(features.colorScheme, ColorScheme::Light);
}

TEST(MediaFeaturesTest, differencesDetectsChangedColorScheme) {
  const MediaFeatures light{.colorScheme = ColorScheme::Light};
  const MediaFeatures dark{.colorScheme = ColorScheme::Dark};

  EXPECT_EQ(light.differences(light), 0);
  EXPECT_EQ(dark.differences(dark), 0);
  EXPECT_EQ(
      light.differences(dark),
      static_cast<MediaFeatureSet>(MediaFeature::ColorScheme));
  EXPECT_EQ(
      dark.differences(light),
      static_cast<MediaFeatureSet>(MediaFeature::ColorScheme));
}

TEST(MediaFeaturesTest, storeAndContextContainerLookup) {
  EXPECT_EQ(getMediaFeatures(nullptr), MediaFeatures{});

  ContextContainer container{};
  EXPECT_EQ(getMediaFeatures(&container), MediaFeatures{});

  auto store = std::make_shared<MediaFeaturesStore>();
  EXPECT_EQ(store->get(), MediaFeatures{});

  container.insert(kMediaFeaturesStoreKey, store);
  EXPECT_EQ(getMediaFeatures(&container).colorScheme, ColorScheme::Light);

  store->set(MediaFeatures{.colorScheme = ColorScheme::Dark});
  EXPECT_EQ(getMediaFeatures(&container).colorScheme, ColorScheme::Dark);
}

} // namespace facebook::react
