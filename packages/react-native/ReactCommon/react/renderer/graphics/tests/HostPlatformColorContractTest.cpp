/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "HostPlatformColorContract.h"

#include <gtest/gtest.h>

#include <algorithm>

using namespace facebook::react;
using namespace facebook::react::test;

namespace {

// A host that keeps colors as four floats in [0, 1] instead of a packed
// integer, the way hosts with a native floating-point color type do.
struct FloatHostProvider {
  struct Color {
    float red;
    float green;
    float blue;
    float alpha;
  };

  static Color fromRGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return {
        .red = static_cast<float>(r) / 255.0f,
        .green = static_cast<float>(g) / 255.0f,
        .blue = static_cast<float>(b) / 255.0f,
        .alpha = static_cast<float>(a) / 255.0f};
  }
  static Color fromComponents(ColorComponents components) {
    return {
        .red = components.red,
        .green = components.green,
        .blue = components.blue,
        .alpha = components.alpha};
  }
  static float red(Color color) {
    return color.red * 255.0f;
  }
  static float green(Color color) {
    return color.green * 255.0f;
  }
  static float blue(Color color) {
    return color.blue * 255.0f;
  }
  static float alpha(Color color) {
    return color.alpha * 255.0f;
  }
  static ColorComponents components(Color color) {
    return {
        .red = color.red,
        .green = color.green,
        .blue = color.blue,
        .alpha = color.alpha};
  }
  static bool isMeaningful(Color color) {
    return color.alpha > 0;
  }
};

// The same host with channel getters that return the stored fraction instead
// of a number of 0 to 255. Shared code that rounds these reads every channel
// as 0 or 1.
struct FractionChannelHostProvider : FloatHostProvider {
  static float red(Color color) {
    return color.red;
  }
  static float green(Color color) {
    return color.green;
  }
  static float blue(Color color) {
    return color.blue;
  }
  static float alpha(Color color) {
    return color.alpha;
  }
};

bool contains(
    const std::vector<std::string>& violations,
    const std::string& expected) {
  return std::find(violations.begin(), violations.end(), expected) !=
      violations.end();
}

} // namespace

TEST(HostPlatformColorContractTest, buildHostMeetsContract) {
  EXPECT_EQ(hostPlatformColorContractViolations(), std::vector<std::string>{});
}

TEST(HostPlatformColorContractTest, floatHostMeetsContract) {
  EXPECT_EQ(
      hostPlatformColorContractViolations<FloatHostProvider>(),
      std::vector<std::string>{});
}

TEST(HostPlatformColorContractTest, rejectsChannelsReturnedAsFractions) {
  const auto violations =
      hostPlatformColorContractViolations<FractionChannelHostProvider>();

  EXPECT_TRUE(contains(
      violations,
      "red(fromRGBA(170, 187, 204, 255)) is 0.666667, expected 170"))
      << ::testing::PrintToString(violations);
  EXPECT_TRUE(
      contains(violations, "alpha(fromRGBA(0, 0, 0, 255)) is 1, expected 255"))
      << ::testing::PrintToString(violations);
  EXPECT_TRUE(contains(
      violations,
      "green(fromComponents({0.2, 0.4, 0.6, 0.8})) is 0.4, expected 102"))
      << ::testing::PrintToString(violations);
}
