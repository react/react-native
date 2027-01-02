/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/renderer/graphics/Color.h>
#include <react/renderer/graphics/PlatformColorParserShared.h>

#include <gtest/gtest.h>
#include <type_traits>

TEST(ColorTest, testColorConversion) {
  using namespace facebook::react;
  {
    auto color = colorFromRGBA(255, 0, 15, 17);

    EXPECT_EQ(alphaFromColor(color), 17);
    EXPECT_EQ(redFromColor(color), 255);
    EXPECT_EQ(greenFromColor(color), 0);
    EXPECT_EQ(blueFromColor(color), 15);
  }

  {
    auto color = colorFromComponents(
        {.red = 0.1f, .green = 0.2f, .blue = 0, .alpha = 0.3f});

    EXPECT_EQ(alphaFromColor(color), std::round(255 * 0.3f));
    EXPECT_EQ(redFromColor(color), std::round(255 * 0.1f));
    EXPECT_EQ(greenFromColor(color), 255 * 0.2f);
    EXPECT_EQ(blueFromColor(color), 0.f);

    auto colorComponents = colorComponentsFromColor(color);
    EXPECT_EQ(std::round(colorComponents.alpha * 10) / 10.f, 0.3f);
    EXPECT_EQ(std::round(colorComponents.red * 10) / 10.f, 0.1f);
    EXPECT_EQ(std::round(colorComponents.green * 10) / 10.f, 0.2f);
    EXPECT_EQ(std::round(colorComponents.blue * 10) / 10.f, 0);
  }
}

#ifdef ANDROID
TEST(ColorTest, testTransparentColorIsDistinctFromUndefined) {
  using namespace facebook::react;

  EXPECT_NE(Color{}, Color{0});

  SharedColor undefinedColor;
  auto transparentColor = clearColor();

  EXPECT_FALSE(undefinedColor);
  EXPECT_TRUE(transparentColor);
  EXPECT_NE(undefinedColor, transparentColor);
}
#endif

namespace {
using namespace facebook::react;

// A host's color parser, written against the stock types and the
// fromRawValueShared hook only.
SharedColor parseAccentColor(
    const ContextContainer& contextContainer,
    int32_t surfaceId,
    const RawValue& value) {
  auto items = (std::unordered_map<std::string, RawValue>)value;
  if ((std::vector<std::string>)items.at("semantic") ==
      std::vector<std::string>{"accent"}) {
    return colorFromRGBA(0, 122, 255, 255);
  }
  if (items.contains("fallback")) {
    SharedColor fallback;
    fromRawValueShared(
        contextContainer,
        surfaceId,
        items.at("fallback"),
        fallback,
        parseAccentColor);
    return fallback;
  }
  return clearColor();
}
} // namespace

TEST(ColorTest, testPlatformColorParserHook) {
  static_assert(
      std::is_same_v<decltype(&parsePlatformColor), parsePlatformColorFn>);

  ContextContainer contextContainer;
  auto unset = colorFromRGBA(1, 2, 3, 4);
  auto parse = [&](const folly::dynamic& value) {
    SharedColor result = unset;
    fromRawValueShared(
        contextContainer, 0, RawValue{value}, result, parseAccentColor);
    return result;
  };
  auto semantic = [](const char* name) {
    return folly::dynamic::object("semantic", folly::dynamic::array(name));
  };

  EXPECT_EQ(parse(semantic("accent")), colorFromRGBA(0, 122, 255, 255));
  EXPECT_EQ(
      parse(semantic("unknown")("fallback", 0xFFFF0000)),
      colorFromRGBA(255, 0, 0, 255));
  EXPECT_EQ(parse(semantic("unknown")), clearColor());

  // fromRawValue hands what it can't parse to this platform's parser.
  SharedColor result = unset;
  fromRawValue(contextContainer, 0, RawValue{semantic("unknown")}, result);
  EXPECT_NE(result, unset);
  EXPECT_EQ(
      result,
      parsePlatformColor(contextContainer, 0, RawValue{semantic("unknown")}));
}
