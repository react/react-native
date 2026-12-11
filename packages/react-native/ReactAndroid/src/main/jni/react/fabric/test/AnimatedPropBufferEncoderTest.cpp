/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <hermes/hermes.h>
#include <react/fabric/AnimatedPropBufferEncoder.h>
#include <react/renderer/animationbackend/AnimatedPropsBuilder.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>

namespace facebook::react {

namespace {

// Protocol codes read by BatchedAnimatedPropsMountItem.
enum Command : int {
  CMD_START_OF_VIEW = 1,
  CMD_START_OF_TRANSFORM = 2,
  CMD_END_OF_TRANSFORM = 3,
  CMD_END_OF_VIEW = 4,
  CMD_RAW_PROPS = 5,
  CMD_OPACITY = 10,
  CMD_ELEVATION = 11,
  CMD_Z_INDEX = 12,
  CMD_SHADOW_OPACITY = 13,
  CMD_SHADOW_RADIUS = 14,
  CMD_BACKGROUND_COLOR = 15,
  CMD_PLACEHOLDER_TEXT_COLOR = 18,
  CMD_SHADOW_COLOR = 19,
  CMD_BORDER_RADIUS = 20,
  CMD_BORDER_TOP_LEFT_RADIUS = 21,
  CMD_BORDER_TOP_RIGHT_RADIUS = 22,
  CMD_BORDER_TOP_START_RADIUS = 23,
  CMD_BORDER_TOP_END_RADIUS = 24,
  CMD_BORDER_BOTTOM_LEFT_RADIUS = 25,
  CMD_BORDER_BOTTOM_RIGHT_RADIUS = 26,
  CMD_BORDER_BOTTOM_START_RADIUS = 27,
  CMD_BORDER_BOTTOM_END_RADIUS = 28,
  CMD_BORDER_START_START_RADIUS = 29,
  CMD_BORDER_START_END_RADIUS = 30,
  CMD_BORDER_END_START_RADIUS = 31,
  CMD_BORDER_END_END_RADIUS = 32,
  CMD_BORDER_COLOR = 40,
  CMD_BORDER_TOP_COLOR = 41,
  CMD_BORDER_BOTTOM_COLOR = 42,
  CMD_BORDER_LEFT_COLOR = 43,
  CMD_BORDER_RIGHT_COLOR = 44,
  CMD_BORDER_START_COLOR = 45,
  CMD_BORDER_END_COLOR = 46,
  CMD_BORDER_BLOCK_COLOR = 47,
  CMD_BORDER_BLOCK_START_COLOR = 48,
  CMD_BORDER_BLOCK_END_COLOR = 49,
  CMD_OUTLINE_COLOR = 50,
  CMD_OUTLINE_OFFSET = 51,
  CMD_OUTLINE_WIDTH = 52,
  CMD_TRANSFORM_TRANSLATE_X = 100,
  CMD_TRANSFORM_TRANSLATE_Y = 101,
  CMD_TRANSFORM_SCALE = 102,
  CMD_TRANSFORM_SCALE_X = 103,
  CMD_TRANSFORM_SCALE_Y = 104,
  CMD_TRANSFORM_ROTATE = 105,
  CMD_TRANSFORM_ROTATE_X = 106,
  CMD_TRANSFORM_ROTATE_Y = 107,
  CMD_TRANSFORM_ROTATE_Z = 108,
  CMD_TRANSFORM_SKEW_X = 109,
  CMD_TRANSFORM_SKEW_Y = 110,
  CMD_TRANSFORM_MATRIX = 111,
  CMD_TRANSFORM_PERSPECTIVE = 112,
  CMD_UNIT_PX = 202,
  CMD_UNIT_PERCENT = 203,
};

constexpr std::array<std::pair<const char*, int>, 37> kPropCommands{{
    {"opacity", 10},
    {"elevation", 11},
    {"zIndex", 12},
    {"shadowOpacity", 13},
    {"shadowRadius", 14},
    {"backgroundColor", 15},
    {"color", 16},
    {"tintColor", 17},
    {"placeholderTextColor", 18},
    {"shadowColor", 19},
    {"borderRadius", 20},
    {"borderTopLeftRadius", 21},
    {"borderTopRightRadius", 22},
    {"borderTopStartRadius", 23},
    {"borderTopEndRadius", 24},
    {"borderBottomLeftRadius", 25},
    {"borderBottomRightRadius", 26},
    {"borderBottomStartRadius", 27},
    {"borderBottomEndRadius", 28},
    {"borderStartStartRadius", 29},
    {"borderStartEndRadius", 30},
    {"borderEndStartRadius", 31},
    {"borderEndEndRadius", 32},
    {"borderColor", 40},
    {"borderTopColor", 41},
    {"borderBottomColor", 42},
    {"borderLeftColor", 43},
    {"borderRightColor", 44},
    {"borderStartColor", 45},
    {"borderEndColor", 46},
    {"borderBlockColor", 47},
    {"borderBlockStartColor", 48},
    {"borderBlockEndColor", 49},
    {"outlineColor", 50},
    {"outlineOffset", 51},
    {"outlineWidth", 52},
    {"transform", 2},
}};

constexpr std::array<std::pair<const char*, int>, 13> kTransformCommands{{
    {"translateX", 100},
    {"translateY", 101},
    {"scale", 102},
    {"scaleX", 103},
    {"scaleY", 104},
    {"rotate", 105},
    {"rotateX", 106},
    {"rotateY", 107},
    {"rotateZ", 108},
    {"skewX", 109},
    {"skewY", 110},
    {"matrix", 111},
    {"perspective", 112},
}};

std::array<std::string, 7> lookupBoundaryNames(std::string_view name) {
  auto differentCase = std::string{name};
  differentCase[0] = static_cast<char>(differentCase[0] - 'a' + 'A');
  return {
      "",
      std::string{name.substr(0, name.size() - 1)},
      std::string{name} + "Suffix",
      differentCase,
      std::string{name} + '\0',
      std::string(1, '\0') + std::string{name},
      std::string{name.substr(0, name.size() / 2)} + '\0' +
          std::string{name.substr(name.size() / 2)},
  };
}

} // namespace

TEST(
    AnimatedPropBufferEncoderTest,
    encodesDynamicOpacityAndTransformWithoutConsumingInput) {
  folly::dynamic rawProps = folly::dynamic::object("opacity", 0.25)(
      "transform",
      folly::dynamic::array(
          folly::dynamic::object("translateX", 10),
          folly::dynamic::object("scale", 2)));
  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(
      10,
      AnimatedProps{
          .props = {}, .rawProps = std::make_unique<RawProps>(rawProps)});
  auto buffer = encodeAnimatedProps(updates);
  EXPECT_EQ(updates.at(10).rawProps->toDynamic(), rawProps);
  EXPECT_EQ(buffer.ints[0], CMD_START_OF_VIEW);
  EXPECT_EQ(buffer.ints[1], 10);
  EXPECT_EQ(buffer.ints.back(), CMD_END_OF_VIEW);
  EXPECT_TRUE(buffer.rawProps.empty());
  auto again = encodeAnimatedProps(updates);
  EXPECT_EQ(buffer.ints, again.ints);
  EXPECT_EQ(buffer.doubles, again.doubles);
}

TEST(AnimatedPropBufferEncoderTest, copiesFallbackPropsWithoutConsumingInput) {
  folly::dynamic rawProps = folly::dynamic::object("opacity", nullptr)(
      "transform",
      folly::dynamic::array(folly::dynamic::object("futureTransform", 1)))(
      "shadowOffset", folly::dynamic::object("width", 2)("height", 3));
  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(
      10,
      AnimatedProps{
          .props = {}, .rawProps = std::make_unique<RawProps>(rawProps)});
  auto buffer = encodeAnimatedProps(updates);
  EXPECT_EQ(updates.at(10).rawProps->toDynamic(), rawProps);
  ASSERT_EQ(buffer.rawProps.size(), 1);
  EXPECT_EQ(buffer.rawProps[0], rawProps);
  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
  EXPECT_TRUE(buffer.doubles.empty());
}

TEST(AnimatedPropBufferEncoderTest, convertsJSIProps) {
  auto runtime = hermes::makeHermesRuntime();
  auto object = jsi::Object(*runtime);
  object.setProperty(*runtime, "opacity", 0.5);
  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(
      10,
      AnimatedProps{
          .props = {},
          .rawProps = std::make_unique<RawProps>(
              *runtime, jsi::Value(*runtime, object))});
  auto buffer = encodeAnimatedProps(updates);
  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{CMD_START_OF_VIEW, 10, CMD_OPACITY, CMD_END_OF_VIEW}));
  EXPECT_EQ(buffer.doubles, (std::vector<double>{0.5}));
  EXPECT_TRUE(buffer.rawProps.empty());
}

TEST(AnimatedPropBufferEncoderTest, convertsJSIFallbackWithoutConsumingInput) {
  auto runtime = hermes::makeHermesRuntime();
  auto object = jsi::Object(*runtime);
  object.setProperty(*runtime, "testID", "animated-view");
  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(
      10,
      AnimatedProps{
          .props = {},
          .rawProps = std::make_unique<RawProps>(
              *runtime, jsi::Value(*runtime, object))});
  auto buffer = encodeAnimatedProps(updates);
  folly::dynamic expected = folly::dynamic::object("testID", "animated-view");
  ASSERT_EQ(buffer.rawProps.size(), 1);
  EXPECT_EQ(buffer.rawProps[0], expected);
  EXPECT_EQ(updates.at(10).rawProps->toDynamic(), expected);
}

namespace {
AnimatedPropsBuffer encodeRawProps(const folly::dynamic& props) {
  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(
      10,
      AnimatedProps{
          .props = {}, .rawProps = std::make_unique<RawProps>(props)});
  return encodeAnimatedProps(updates);
}
} // namespace

TEST(AnimatedPropBufferEncoderTest, encodesEveryPropertyCommand) {
  for (const auto& [name, command] : kPropCommands) {
    SCOPED_TRACE(name);
    folly::dynamic value = 1.25;
    std::vector<int> expectedInts{CMD_START_OF_VIEW, 10, command};
    std::vector<double> expectedDoubles;
    if (command == CMD_START_OF_TRANSFORM) {
      value = folly::dynamic::array;
      expectedInts.push_back(CMD_END_OF_TRANSFORM);
    } else if (
        (command >= CMD_BACKGROUND_COLOR && command <= CMD_SHADOW_COLOR) ||
        (command >= CMD_BORDER_COLOR && command <= CMD_OUTLINE_COLOR)) {
      value = int64_t{0xff112233};
      expectedInts.push_back(static_cast<int32_t>(0xff112233));
    } else {
      if (command >= CMD_BORDER_RADIUS &&
          command <= CMD_BORDER_END_END_RADIUS) {
        expectedInts.push_back(CMD_UNIT_PX);
      }
      expectedDoubles.push_back(1.25);
    }
    expectedInts.push_back(CMD_END_OF_VIEW);
    auto buffer = encodeRawProps(folly::dynamic::object(name, value));
    EXPECT_EQ(buffer.ints, expectedInts);
    EXPECT_EQ(buffer.doubles, expectedDoubles);
    EXPECT_TRUE(buffer.rawProps.empty());
  }
}

TEST(AnimatedPropBufferEncoderTest, encodesEveryTransformCommand) {
  for (const auto& [name, command] : kTransformCommands) {
    SCOPED_TRACE(name);
    folly::dynamic value = 1.25;
    std::vector<double> expectedDoubles{1.25};
    if (command == CMD_TRANSFORM_MATRIX) {
      value = folly::dynamic::array;
      for (int i = 0; i < 16; ++i) {
        value.push_back(1.25);
      }
      expectedDoubles.assign(16, 1.25);
    }
    std::vector<int> expectedInts{
        CMD_START_OF_VIEW, 10, CMD_START_OF_TRANSFORM, command};
    if (command == CMD_TRANSFORM_TRANSLATE_X ||
        command == CMD_TRANSFORM_TRANSLATE_Y) {
      expectedInts.push_back(CMD_UNIT_PX);
    }
    expectedInts.push_back(CMD_END_OF_TRANSFORM);
    expectedInts.push_back(CMD_END_OF_VIEW);
    auto buffer = encodeRawProps(
        folly::dynamic::object(
            "transform",
            folly::dynamic::array(folly::dynamic::object(name, value))));
    EXPECT_EQ(buffer.ints, expectedInts);
    EXPECT_EQ(buffer.doubles, expectedDoubles);
    EXPECT_TRUE(buffer.rawProps.empty());
  }
}

TEST(AnimatedPropBufferEncoderTest, preservesPropertyLookupBoundaryFallbacks) {
  for (const auto& mapping : kPropCommands) {
    for (const auto& name : lookupBoundaryNames(mapping.first)) {
      if (std::any_of(
              kPropCommands.begin(),
              kPropCommands.end(),
              [&](const auto& entry) { return name == entry.first; })) {
        continue;
      }
      SCOPED_TRACE(name);
      folly::dynamic props = folly::dynamic::object("opacity", 0.5)(name, 1);
      auto buffer = encodeRawProps(props);
      EXPECT_EQ(
          buffer.ints,
          (std::vector<int>{
              CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
      EXPECT_TRUE(buffer.doubles.empty());
      ASSERT_EQ(buffer.rawProps.size(), 1);
      EXPECT_EQ(buffer.rawProps[0], props);
    }
  }
}

TEST(AnimatedPropBufferEncoderTest, preservesTransformLookupBoundaryFallbacks) {
  for (const auto& mapping : kTransformCommands) {
    for (const auto& name : lookupBoundaryNames(mapping.first)) {
      if (std::any_of(
              kTransformCommands.begin(),
              kTransformCommands.end(),
              [&](const auto& entry) { return name == entry.first; })) {
        continue;
      }
      SCOPED_TRACE(name);
      folly::dynamic props = folly::dynamic::object("opacity", 0.5)(
          "transform",
          folly::dynamic::array(
              folly::dynamic::object("scale", 2),
              folly::dynamic::object(name, 1)));
      auto buffer = encodeRawProps(props);
      EXPECT_EQ(
          buffer.ints,
          (std::vector<int>{
              CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
      EXPECT_TRUE(buffer.doubles.empty());
      ASSERT_EQ(buffer.rawProps.size(), 1);
      EXPECT_EQ(buffer.rawProps[0], props);
    }
  }
}

TEST(AnimatedPropBufferEncoderTest, encodesIntegerRadiusAndTranslation) {
  auto radius = encodeRawProps(folly::dynamic::object("borderRadius", 4));
  EXPECT_EQ(
      radius.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW,
          10,
          CMD_BORDER_RADIUS,
          CMD_UNIT_PX,
          CMD_END_OF_VIEW}));
  EXPECT_EQ(radius.doubles, (std::vector<double>{4}));
  EXPECT_TRUE(radius.rawProps.empty());
  auto transform = encodeRawProps(
      folly::dynamic::object(
          "transform",
          folly::dynamic::array(folly::dynamic::object("translateX", 10))));
  EXPECT_EQ(
      transform.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW,
          10,
          CMD_START_OF_TRANSFORM,
          CMD_TRANSFORM_TRANSLATE_X,
          CMD_UNIT_PX,
          CMD_END_OF_TRANSFORM,
          CMD_END_OF_VIEW}));
  EXPECT_EQ(transform.doubles, (std::vector<double>{10}));
  EXPECT_TRUE(transform.rawProps.empty());
}

TEST(AnimatedPropBufferEncoderTest, encodesPercentAndConvertsAnglesToRadians) {
  folly::dynamic props = folly::dynamic::object(
      "transform",
      folly::dynamic::array(
          folly::dynamic::object("translateX", "12.345678901%"),
          folly::dynamic::object("rotate", "45.123456789deg"),
          folly::dynamic::object("skewY", "0.123456789rad")));
  auto buffer = encodeRawProps(props);
  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW,
          10,
          CMD_START_OF_TRANSFORM,
          CMD_TRANSFORM_TRANSLATE_X,
          CMD_UNIT_PERCENT,
          CMD_TRANSFORM_ROTATE,
          CMD_TRANSFORM_SKEW_Y,
          CMD_END_OF_TRANSFORM,
          CMD_END_OF_VIEW}));
  EXPECT_EQ(
      buffer.doubles,
      (std::vector<double>{
          12.345678901, 45.123456789 * std::numbers::pi / 180, 0.123456789}));
  EXPECT_TRUE(buffer.rawProps.empty());
}

TEST(AnimatedPropBufferEncoderTest, sendsWholeViewAsRawPropsOnUnsupportedProp) {
  folly::dynamic props = folly::dynamic::object("opacity", 0.5)(
      "transform",
      folly::dynamic::array(
          folly::dynamic::object("scale", 2),
          folly::dynamic::object("translateX", "auto")));
  auto buffer = encodeRawProps(props);
  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
  EXPECT_TRUE(buffer.doubles.empty());
  ASSERT_EQ(buffer.rawProps.size(), 1);
  EXPECT_EQ(buffer.rawProps[0], props);
}

TEST(AnimatedPropBufferEncoderTest, preservesUnsupportedPropsAndResets) {
  folly::dynamic props =
      folly::dynamic::object("opacity", nullptr)("backgroundColor", nullptr)(
          "transformOrigin", folly::dynamic::array("50%", 10, 0))(
          "filter",
          folly::dynamic::array(folly::dynamic::object("brightness", 0.5)));
  auto buffer = encodeRawProps(props);
  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
  ASSERT_EQ(buffer.rawProps.size(), 1);
  EXPECT_EQ(buffer.rawProps[0], props);
}

TEST(AnimatedPropBufferEncoderTest, rollsBackInvalidRadiusAndMatrix) {
  for (const auto& props : std::vector<folly::dynamic>{
           folly::dynamic::object("borderRadius", "wrong"),
           folly::dynamic::object(
               "transform",
               folly::dynamic::array(
                   folly::dynamic::object(
                       "matrix", folly::dynamic::array(1, 2, 3))))}) {
    auto buffer = encodeRawProps(props);
    EXPECT_EQ(
        buffer.ints,
        (std::vector<int>{
            CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
    EXPECT_TRUE(buffer.doubles.empty());
    ASSERT_EQ(buffer.rawProps.size(), 1);
    EXPECT_EQ(buffer.rawProps[0], props);
  }
}

TEST(AnimatedPropBufferEncoderTest, encodesColorWithoutSignLoss) {
  auto buffer = encodeRawProps(
      folly::dynamic::object("backgroundColor", int64_t{0xff112233}));
  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW,
          10,
          CMD_BACKGROUND_COLOR,
          static_cast<int32_t>(0xff112233),
          CMD_END_OF_VIEW}));
  EXPECT_TRUE(buffer.rawProps.empty());
}

TEST(AnimatedPropBufferEncoderTest, encodesAdditionalSynchronousColors) {
  for (const auto& [name, command] : std::vector<std::pair<const char*, int>>{
           {"placeholderTextColor", CMD_PLACEHOLDER_TEXT_COLOR},
           {"shadowColor", CMD_SHADOW_COLOR},
           {"borderBlockColor", CMD_BORDER_BLOCK_COLOR},
           {"borderBlockStartColor", CMD_BORDER_BLOCK_START_COLOR},
           {"borderBlockEndColor", CMD_BORDER_BLOCK_END_COLOR},
           {"outlineColor", CMD_OUTLINE_COLOR}}) {
    SCOPED_TRACE(name);
    for (const auto& color : std::vector<folly::dynamic>{
             int64_t{0xff112233}, double{0xff112233}, int64_t{-15654349}}) {
      auto buffer = encodeRawProps(folly::dynamic::object(name, color));
      EXPECT_EQ(
          buffer.ints,
          (std::vector<int>{
              CMD_START_OF_VIEW,
              10,
              command,
              static_cast<int32_t>(0xff112233),
              CMD_END_OF_VIEW}));
      EXPECT_TRUE(buffer.doubles.empty());
      EXPECT_TRUE(buffer.rawProps.empty());
    }
    for (const auto& color : std::vector<folly::dynamic>{
             nullptr,
             folly::dynamic::object(
                 "resource_paths",
                 folly::dynamic::array("?attr/colorAccent"))}) {
      folly::dynamic props = folly::dynamic::object(name, color);
      auto buffer = encodeRawProps(props);
      EXPECT_EQ(
          buffer.ints,
          (std::vector<int>{
              CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
      EXPECT_TRUE(buffer.doubles.empty());
      ASSERT_EQ(buffer.rawProps.size(), 1);
      EXPECT_EQ(buffer.rawProps[0], props);
    }
  }
}

TEST(AnimatedPropBufferEncoderTest, encodesDoubleColor) {
  auto buffer = encodeRawProps(
      folly::dynamic::object("backgroundColor", double{0xff112233}));
  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW,
          10,
          CMD_BACKGROUND_COLOR,
          static_cast<int32_t>(0xff112233),
          CMD_END_OF_VIEW}));
  EXPECT_TRUE(buffer.rawProps.empty());
}

TEST(
    AnimatedPropBufferEncoderTest,
    preservesUnsupportedNumericColorsInFallback) {
  for (double color :
       {-16777215.5,
        1.5,
        std::numeric_limits<double>::lowest(),
        std::numeric_limits<double>::max(),
        -std::numeric_limits<double>::infinity(),
        std::numeric_limits<double>::infinity(),
        std::numeric_limits<double>::quiet_NaN()}) {
    SCOPED_TRACE(color);
    auto buffer = encodeRawProps(
        folly::dynamic::object("opacity", 0.5)("backgroundColor", color));
    EXPECT_EQ(
        buffer.ints,
        (std::vector<int>{
            CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
    EXPECT_TRUE(buffer.doubles.empty());
    ASSERT_EQ(buffer.rawProps.size(), 1);
    EXPECT_EQ(buffer.rawProps[0]["opacity"], 0.5);
    auto decodedColor = buffer.rawProps[0]["backgroundColor"].asDouble();
    if (std::isnan(color)) {
      EXPECT_TRUE(std::isnan(decodedColor));
    } else {
      EXPECT_EQ(decodedColor, color);
    }
  }
}

TEST(AnimatedPropBufferEncoderTest, fallsBackForOutOfRangeIntegerColors) {
  for (const auto& color : std::vector<folly::dynamic>{
           int64_t{std::numeric_limits<uint32_t>::max()} + 1,
           int64_t{std::numeric_limits<int32_t>::min()} - 1,
           double{0x100000000}}) {
    SCOPED_TRACE(color.asString());
    auto buffer =
        encodeRawProps(folly::dynamic::object("backgroundColor", color));
    EXPECT_EQ(
        buffer.ints,
        (std::vector<int>{
            CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
    ASSERT_EQ(buffer.rawProps.size(), 1);
    EXPECT_EQ(buffer.rawProps[0]["backgroundColor"], color);
  }
}

TEST(AnimatedPropBufferEncoderTest, encodesOutlineDimensions) {
  for (const auto& [name, command] : std::vector<std::pair<const char*, int>>{
           {"outlineOffset", CMD_OUTLINE_OFFSET},
           {"outlineWidth", CMD_OUTLINE_WIDTH}}) {
    SCOPED_TRACE(name);
    for (const auto& value : std::vector<folly::dynamic>{-2, 1.25}) {
      auto buffer = encodeRawProps(folly::dynamic::object(name, value));
      EXPECT_EQ(
          buffer.ints,
          (std::vector<int>{CMD_START_OF_VIEW, 10, command, CMD_END_OF_VIEW}));
      EXPECT_EQ(buffer.doubles, (std::vector<double>{value.asDouble()}));
      EXPECT_TRUE(buffer.rawProps.empty());
    }
    for (const auto& value : std::vector<folly::dynamic>{nullptr, "10%"}) {
      folly::dynamic props = folly::dynamic::object(name, value);
      auto buffer = encodeRawProps(props);
      EXPECT_EQ(
          buffer.ints,
          (std::vector<int>{
              CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
      EXPECT_TRUE(buffer.doubles.empty());
      ASSERT_EQ(buffer.rawProps.size(), 1);
      EXPECT_EQ(buffer.rawProps[0], props);
    }
  }
}

TEST(AnimatedPropBufferEncoderTest, typedPropsOverrideRawPropsInFallback) {
  AnimatedPropsBuilder builder;
  builder.setShadowOffset(Size{.width = 2, .height = 3});
  auto props = builder.get();
  props.rawProps = std::make_unique<RawProps>(
      folly::dynamic::object("shadowOffset", nullptr)("opacity", 0.5));
  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(10, std::move(props));
  auto buffer = encodeAnimatedProps(updates);
  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
  EXPECT_TRUE(buffer.doubles.empty());
  ASSERT_EQ(buffer.rawProps.size(), 1);
  folly::dynamic expected = folly::dynamic::object("opacity", 0.5)(
      "shadowOffset", folly::dynamic::object("width", 2)("height", 3));
  EXPECT_EQ(buffer.rawProps[0], expected);
}

TEST(AnimatedPropBufferEncoderTest, encodesMixedTypedAndRawPropsInOrder) {
  AnimatedPropsBuilder builder;
  builder.setOpacity(0.75);
  auto props = builder.get();
  props.rawProps = std::make_unique<RawProps>(
      folly::dynamic::object("opacity", 0.25)("elevation", 4));
  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(10, std::move(props));
  auto buffer = encodeAnimatedProps(updates);
  EXPECT_TRUE(buffer.rawProps.empty());
  EXPECT_EQ(buffer.ints.front(), CMD_START_OF_VIEW);
  EXPECT_EQ(buffer.ints[1], 10);
  // Typed opacity is emitted after rawProps so it overrides on decode.
  EXPECT_EQ(buffer.ints[buffer.ints.size() - 2], CMD_OPACITY);
  EXPECT_EQ(buffer.ints.back(), CMD_END_OF_VIEW);
  EXPECT_DOUBLE_EQ(buffer.doubles.back(), 0.75);
  EXPECT_EQ(buffer.doubles.size(), 3u);
  // Re-encoding must remain deterministic and non-destructive.
  auto again = encodeAnimatedProps(updates);
  EXPECT_EQ(buffer.ints, again.ints);
  EXPECT_EQ(buffer.doubles, again.doubles);
  EXPECT_TRUE(again.rawProps.empty());
}

TEST(AnimatedPropBufferEncoderTest, encodesTypedScalarAndColorProps) {
  AnimatedPropsBuilder builder;
  builder.setOpacity(0.5f);
  builder.setShadowOpacity(0.25f);
  builder.setShadowRadius(6.0f);
  builder.setOutlineOffset(-2.0f);
  builder.setOutlineWidth(1.5f);
  builder.setBackgroundColor(
      SharedColor(static_cast<Color>(static_cast<int32_t>(0xff112233))));
  builder.setShadowColor(
      SharedColor(static_cast<Color>(static_cast<int32_t>(0x80445566))));
  builder.setOutlineColor(SharedColor(static_cast<Color>(0)));

  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(10, builder.get());
  auto buffer = encodeAnimatedProps(updates);

  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW,
          10,
          CMD_OPACITY,
          CMD_SHADOW_OPACITY,
          CMD_SHADOW_RADIUS,
          CMD_OUTLINE_OFFSET,
          CMD_OUTLINE_WIDTH,
          CMD_BACKGROUND_COLOR,
          static_cast<int32_t>(0xff112233),
          CMD_SHADOW_COLOR,
          static_cast<int32_t>(0x80445566),
          CMD_OUTLINE_COLOR,
          0,
          CMD_END_OF_VIEW}));
  EXPECT_EQ(buffer.doubles, (std::vector<double>{0.5, 0.25, 6.0, -2.0, 1.5}));
  EXPECT_TRUE(buffer.rawProps.empty());
}

TEST(AnimatedPropBufferEncoderTest, fallsBackOnUndefinedTypedScalarColors) {
  for (const auto propName : {BACKGROUND_COLOR, SHADOW_COLOR, OUTLINE_COLOR}) {
    SCOPED_TRACE(propName);
    AnimatedPropsBuilder builder;
    builder.setOpacity(0.5f);
    if (propName == BACKGROUND_COLOR) {
      builder.setBackgroundColor(SharedColor{});
    } else if (propName == SHADOW_COLOR) {
      builder.setShadowColor(SharedColor{});
    } else {
      builder.setOutlineColor(SharedColor{});
    }
    std::unordered_map<Tag, AnimatedProps> updates;
    updates.emplace(10, builder.get());
    auto buffer = encodeAnimatedProps(updates);

    EXPECT_EQ(
        buffer.ints,
        (std::vector<int>{
            CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
    EXPECT_TRUE(buffer.doubles.empty());
    ASSERT_EQ(buffer.rawProps.size(), 1u);
    EXPECT_DOUBLE_EQ(buffer.rawProps[0]["opacity"].asDouble(), 0.5);
    const char* key = propName == BACKGROUND_COLOR ? "backgroundColor"
        : propName == SHADOW_COLOR                 ? "shadowColor"
                                                   : "outlineColor";
    EXPECT_EQ(buffer.rawProps[0][key].asInt(), 0);
  }
}

TEST(AnimatedPropBufferEncoderTest, skipsTypedZIndexToMatchSerializer) {
  for (const std::optional<int> zIndex :
       std::vector<std::optional<int>>{7, std::nullopt}) {
    SCOPED_TRACE(zIndex.has_value());
    AnimatedPropsBuilder builder;
    builder.setOpacity(0.5f);
    builder.setZIndex(zIndex);
    std::unordered_map<Tag, AnimatedProps> updates;
    updates.emplace(10, builder.get());
    auto buffer = encodeAnimatedProps(updates);

    EXPECT_EQ(
        buffer.ints,
        (std::vector<int>{
            CMD_START_OF_VIEW, 10, CMD_OPACITY, CMD_END_OF_VIEW}));
    EXPECT_EQ(buffer.doubles, (std::vector<double>{0.5}));
    EXPECT_TRUE(buffer.rawProps.empty());
  }
}

TEST(AnimatedPropBufferEncoderTest, encodesAllTypedBorderRadiiCornersInPoints) {
  CascadedBorderRadii radii{};
  radii.all = ValueUnit{1.0f, UnitType::Point};
  radii.topLeft = ValueUnit{2.0f, UnitType::Point};
  radii.topRight = ValueUnit{3.0f, UnitType::Point};
  radii.topStart = ValueUnit{4.0f, UnitType::Point};
  radii.topEnd = ValueUnit{5.0f, UnitType::Point};
  radii.bottomLeft = ValueUnit{6.0f, UnitType::Point};
  radii.bottomRight = ValueUnit{7.0f, UnitType::Point};
  radii.bottomStart = ValueUnit{8.0f, UnitType::Point};
  radii.bottomEnd = ValueUnit{9.0f, UnitType::Point};
  radii.startStart = ValueUnit{10.0f, UnitType::Point};
  radii.startEnd = ValueUnit{11.0f, UnitType::Point};
  radii.endStart = ValueUnit{12.0f, UnitType::Point};
  radii.endEnd = ValueUnit{13.0f, UnitType::Point};

  AnimatedPropsBuilder builder;
  builder.setBorderRadii(radii);
  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(10, builder.get());
  auto buffer = encodeAnimatedProps(updates);

  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW,
          10,
          CMD_BORDER_RADIUS,
          CMD_UNIT_PX,
          CMD_BORDER_TOP_LEFT_RADIUS,
          CMD_UNIT_PX,
          CMD_BORDER_TOP_RIGHT_RADIUS,
          CMD_UNIT_PX,
          CMD_BORDER_TOP_START_RADIUS,
          CMD_UNIT_PX,
          CMD_BORDER_TOP_END_RADIUS,
          CMD_UNIT_PX,
          CMD_BORDER_BOTTOM_LEFT_RADIUS,
          CMD_UNIT_PX,
          CMD_BORDER_BOTTOM_RIGHT_RADIUS,
          CMD_UNIT_PX,
          CMD_BORDER_BOTTOM_START_RADIUS,
          CMD_UNIT_PX,
          CMD_BORDER_BOTTOM_END_RADIUS,
          CMD_UNIT_PX,
          CMD_BORDER_START_START_RADIUS,
          CMD_UNIT_PX,
          CMD_BORDER_START_END_RADIUS,
          CMD_UNIT_PX,
          CMD_BORDER_END_START_RADIUS,
          CMD_UNIT_PX,
          CMD_BORDER_END_END_RADIUS,
          CMD_UNIT_PX,
          CMD_END_OF_VIEW}));
  EXPECT_EQ(
      buffer.doubles,
      (std::vector<double>{
          1.0,
          2.0,
          3.0,
          4.0,
          5.0,
          6.0,
          7.0,
          8.0,
          9.0,
          10.0,
          11.0,
          12.0,
          13.0}));
  EXPECT_TRUE(buffer.rawProps.empty());
}

TEST(AnimatedPropBufferEncoderTest, fallsBackOnNonPointTypedBorderRadiusUnit) {
  for (const auto unit : {UnitType::Percent, UnitType::Undefined}) {
    SCOPED_TRACE(static_cast<int>(unit));
    CascadedBorderRadii radii{};
    radii.all = ValueUnit{8.0f, unit};
    AnimatedPropsBuilder builder;
    builder.setBorderRadii(radii);
    std::unordered_map<Tag, AnimatedProps> updates;
    updates.emplace(10, builder.get());
    auto buffer = encodeAnimatedProps(updates);

    EXPECT_EQ(
        buffer.ints,
        (std::vector<int>{
            CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
    EXPECT_TRUE(buffer.doubles.empty());
    ASSERT_EQ(buffer.rawProps.size(), 1u);
  }
}

TEST(AnimatedPropBufferEncoderTest, encodesAllSupportedTypedBorderColors) {
  auto makeColor = [](uint32_t argb) {
    return SharedColor(static_cast<Color>(static_cast<int32_t>(argb)));
  };
  CascadedBorderColors colors{};
  colors.all = makeColor(0xff000001);
  colors.top = makeColor(0xff000002);
  colors.bottom = makeColor(0xff000003);
  colors.left = makeColor(0xff000004);
  colors.right = makeColor(0xff000005);
  colors.start = makeColor(0xff000006);
  colors.end = makeColor(0xff000007);
  // Undefined SharedColor on an unsupported edge should be ignored.
  colors.horizontal = SharedColor{};

  AnimatedPropsBuilder builder;
  builder.setBorderColor(colors);
  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(10, builder.get());
  auto buffer = encodeAnimatedProps(updates);

  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW,
          10,
          CMD_BORDER_COLOR,
          static_cast<int32_t>(0xff000001),
          CMD_BORDER_TOP_COLOR,
          static_cast<int32_t>(0xff000002),
          CMD_BORDER_BOTTOM_COLOR,
          static_cast<int32_t>(0xff000003),
          CMD_BORDER_LEFT_COLOR,
          static_cast<int32_t>(0xff000004),
          CMD_BORDER_RIGHT_COLOR,
          static_cast<int32_t>(0xff000005),
          CMD_BORDER_START_COLOR,
          static_cast<int32_t>(0xff000006),
          CMD_BORDER_END_COLOR,
          static_cast<int32_t>(0xff000007),
          CMD_END_OF_VIEW}));
  EXPECT_TRUE(buffer.doubles.empty());
  EXPECT_TRUE(buffer.rawProps.empty());
}

TEST(
    AnimatedPropBufferEncoderTest,
    fallsBackOnUnsupportedTypedBorderColorEdge) {
  for (const bool useBlock : {false, true}) {
    SCOPED_TRACE(useBlock);
    CascadedBorderColors colors{};
    if (useBlock) {
      colors.block =
          SharedColor(static_cast<Color>(static_cast<int32_t>(0xff223344)));
    } else {
      colors.inline_ =
          SharedColor(static_cast<Color>(static_cast<int32_t>(0xff112233)));
    }
    AnimatedPropsBuilder builder;
    builder.setBorderColor(colors);
    std::unordered_map<Tag, AnimatedProps> updates;
    updates.emplace(10, builder.get());
    auto buffer = encodeAnimatedProps(updates);

    EXPECT_EQ(
        buffer.ints,
        (std::vector<int>{
            CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
    EXPECT_TRUE(buffer.doubles.empty());
    ASSERT_EQ(buffer.rawProps.size(), 1u);
  }
}

TEST(AnimatedPropBufferEncoderTest, skipsUndefinedSupportedTypedBorderColor) {
  CascadedBorderColors colors{};
  colors.all = SharedColor{};
  colors.top =
      SharedColor(static_cast<Color>(static_cast<int32_t>(0xff112233)));
  AnimatedPropsBuilder builder;
  builder.setBorderColor(colors);
  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(10, builder.get());
  auto buffer = encodeAnimatedProps(updates);

  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW,
          10,
          CMD_BORDER_TOP_COLOR,
          static_cast<int32_t>(0xff112233),
          CMD_END_OF_VIEW}));
  EXPECT_TRUE(buffer.doubles.empty());
  EXPECT_TRUE(buffer.rawProps.empty());
}

TEST(AnimatedPropBufferEncoderTest, encodesTypedTransformOperations) {
  Transform transform = Transform::Identity();
  transform = transform * Transform::Perspective(200.0f);
  transform = transform * Transform::Translate(12.5f, -4.0f, 0.0f);
  transform = transform * Transform::Scale(2.0f, 2.0f, 2.0f);
  transform = transform * Transform::Scale(1.5f, 0.75f, 1.0f);
  transform = transform * Transform::RotateX(0.25f);
  transform = transform * Transform::RotateY(0.5f);
  transform = transform * Transform::RotateZ(0.75f);
  transform = transform * Transform::Skew(0.125f, -0.25f);
  // Percent translation and Identity op.
  transform.operations.push_back(
      TransformOperation{
          .type = TransformOperationType::Translate,
          .x = ValueUnit{50.0f, UnitType::Percent},
          .y = ValueUnit{-25.0f, UnitType::Percent},
          .z = ValueUnit{0.0f, UnitType::Point}});
  transform.operations.push_back(
      Transform::DefaultTransformOperation(TransformOperationType::Identity));

  AnimatedPropsBuilder builder;
  builder.setTransform(transform);
  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(10, builder.get());
  auto buffer = encodeAnimatedProps(updates);

  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{CMD_START_OF_VIEW,         10,
                        CMD_START_OF_TRANSFORM,    CMD_TRANSFORM_PERSPECTIVE,
                        CMD_TRANSFORM_TRANSLATE_X, CMD_UNIT_PX,
                        CMD_TRANSFORM_TRANSLATE_Y, CMD_UNIT_PX,
                        CMD_TRANSFORM_SCALE,       CMD_TRANSFORM_SCALE_X,
                        CMD_TRANSFORM_SCALE_Y,     CMD_TRANSFORM_ROTATE_X,
                        CMD_TRANSFORM_ROTATE_Y,    CMD_TRANSFORM_ROTATE_Z,
                        CMD_TRANSFORM_SKEW_X,      CMD_TRANSFORM_SKEW_Y,
                        CMD_TRANSFORM_TRANSLATE_X, CMD_UNIT_PERCENT,
                        CMD_TRANSFORM_TRANSLATE_Y, CMD_UNIT_PERCENT,
                        CMD_END_OF_TRANSFORM,      CMD_END_OF_VIEW}));
  EXPECT_EQ(
      buffer.doubles,
      (std::vector<double>{
          200.0,
          12.5,
          -4.0,
          2.0,
          1.5,
          0.75,
          0.25,
          0.5,
          0.75,
          0.125,
          -0.25,
          50.0,
          -25.0}));
  EXPECT_TRUE(buffer.rawProps.empty());
}

TEST(AnimatedPropBufferEncoderTest, encodesTypedIdentityAndArbitraryTransform) {
  // Identity (empty operations) -> empty transform list.
  {
    AnimatedPropsBuilder builder;
    builder.setTransform(Transform::Identity());
    std::unordered_map<Tag, AnimatedProps> updates;
    updates.emplace(10, builder.get());
    auto buffer = encodeAnimatedProps(updates);

    EXPECT_EQ(
        buffer.ints,
        (std::vector<int>{
            CMD_START_OF_VIEW,
            10,
            CMD_START_OF_TRANSFORM,
            CMD_END_OF_TRANSFORM,
            CMD_END_OF_VIEW}));
    EXPECT_TRUE(buffer.doubles.empty());
    EXPECT_TRUE(buffer.rawProps.empty());
  }

  // Arbitrary matrix -> CMD_TRANSFORM_MATRIX + 16 doubles.
  {
    Transform arbitrary = Transform::Identity();
    arbitrary.operations.push_back(
        Transform::DefaultTransformOperation(
            TransformOperationType::Arbitrary));
    for (size_t i = 0; i < 16; ++i) {
      arbitrary.matrix[i] = static_cast<Float>(i + 1);
    }
    AnimatedPropsBuilder builder;
    builder.setTransform(arbitrary);
    std::unordered_map<Tag, AnimatedProps> updates;
    updates.emplace(10, builder.get());
    auto buffer = encodeAnimatedProps(updates);

    EXPECT_EQ(
        buffer.ints,
        (std::vector<int>{
            CMD_START_OF_VIEW,
            10,
            CMD_START_OF_TRANSFORM,
            CMD_TRANSFORM_MATRIX,
            CMD_END_OF_TRANSFORM,
            CMD_END_OF_VIEW}));
    std::vector<double> expectedDoubles(16);
    for (size_t i = 0; i < 16; ++i) {
      expectedDoubles[i] = static_cast<double>(i + 1);
    }
    EXPECT_EQ(buffer.doubles, expectedDoubles);
    EXPECT_TRUE(buffer.rawProps.empty());
  }

  // Arbitrary composed with sibling ops emits one matrix without
  // double-applying.
  {
    Transform arbitrary = Transform::Identity();
    arbitrary.operations.push_back(
        Transform::DefaultTransformOperation(
            TransformOperationType::Arbitrary));
    arbitrary.matrix[0] = 2.0f;
    Transform composed = Transform::Translate(10.0f, 0.0f, 0.0f) * arbitrary;
    AnimatedPropsBuilder builder;
    builder.setTransform(composed);
    std::unordered_map<Tag, AnimatedProps> updates;
    updates.emplace(10, builder.get());
    auto buffer = encodeAnimatedProps(updates);

    EXPECT_EQ(
        buffer.ints,
        (std::vector<int>{
            CMD_START_OF_VIEW,
            10,
            CMD_START_OF_TRANSFORM,
            CMD_TRANSFORM_MATRIX,
            CMD_END_OF_TRANSFORM,
            CMD_END_OF_VIEW}));
    ASSERT_EQ(buffer.doubles.size(), 16u);
    for (size_t i = 0; i < 16; ++i) {
      EXPECT_DOUBLE_EQ(
          buffer.doubles[i], static_cast<double>(composed.matrix[i]));
    }
    EXPECT_TRUE(buffer.rawProps.empty());
  }

  // Two Arbitrary ops composed together emit one matrix.
  {
    Transform a = Transform::Identity();
    a.operations.push_back(
        Transform::DefaultTransformOperation(
            TransformOperationType::Arbitrary));
    a.matrix[0] = 2.0f;
    Transform b = Transform::Identity();
    b.operations.push_back(
        Transform::DefaultTransformOperation(
            TransformOperationType::Arbitrary));
    b.matrix[5] = 3.0f;
    Transform composed = a * b;
    AnimatedPropsBuilder builder;
    builder.setTransform(composed);
    std::unordered_map<Tag, AnimatedProps> updates;
    updates.emplace(10, builder.get());
    auto buffer = encodeAnimatedProps(updates);

    EXPECT_EQ(
        buffer.ints,
        (std::vector<int>{
            CMD_START_OF_VIEW,
            10,
            CMD_START_OF_TRANSFORM,
            CMD_TRANSFORM_MATRIX,
            CMD_END_OF_TRANSFORM,
            CMD_END_OF_VIEW}));
    ASSERT_EQ(buffer.doubles.size(), 16u);
    EXPECT_DOUBLE_EQ(buffer.doubles[0], 2.0);
    EXPECT_DOUBLE_EQ(buffer.doubles[5], 3.0);
    EXPECT_TRUE(buffer.rawProps.empty());
  }

  // Arbitrary mixed with percent translation falls back to rawProps.
  {
    Transform mixed = Transform::Identity();
    mixed.operations.push_back(
        TransformOperation{
            .type = TransformOperationType::Translate,
            .x = ValueUnit{50.0f, UnitType::Percent},
            .y = ValueUnit{0.0f, UnitType::Point},
            .z = ValueUnit{0.0f, UnitType::Point}});
    mixed.operations.push_back(
        Transform::DefaultTransformOperation(
            TransformOperationType::Arbitrary));
    AnimatedPropsBuilder builder;
    builder.setTransform(mixed);
    std::unordered_map<Tag, AnimatedProps> updates;
    updates.emplace(10, builder.get());
    auto buffer = encodeAnimatedProps(updates);

    EXPECT_EQ(
        buffer.ints,
        (std::vector<int>{
            CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
    EXPECT_TRUE(buffer.doubles.empty());
    ASSERT_EQ(buffer.rawProps.size(), 1u);
  }
}

TEST(AnimatedPropBufferEncoderTest, encodesUniform2DScaleAsSingleScaleCommand) {
  AnimatedPropsBuilder builder;
  builder.setTransform(Transform::Scale(2.5f, 2.5f, 1.0f));
  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(10, builder.get());
  auto buffer = encodeAnimatedProps(updates);

  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW,
          10,
          CMD_START_OF_TRANSFORM,
          CMD_TRANSFORM_SCALE,
          CMD_END_OF_TRANSFORM,
          CMD_END_OF_VIEW}));
  EXPECT_EQ(buffer.doubles, (std::vector<double>{2.5}));
  EXPECT_TRUE(buffer.rawProps.empty());
}

TEST(AnimatedPropBufferEncoderTest, encodesMixedJSIRawPropsAndTypedProps) {
  auto runtime = hermes::makeHermesRuntime();
  auto object = jsi::Object(*runtime);
  object.setProperty(*runtime, "elevation", 3.0);
  AnimatedPropsBuilder builder;
  builder.setOpacity(0.6f);
  auto props = builder.get();
  props.rawProps =
      std::make_unique<RawProps>(*runtime, jsi::Value(*runtime, object));
  std::unordered_map<Tag, AnimatedProps> updates;
  updates.emplace(10, std::move(props));
  auto buffer = encodeAnimatedProps(updates);

  EXPECT_EQ(
      buffer.ints,
      (std::vector<int>{
          CMD_START_OF_VIEW, 10, CMD_ELEVATION, CMD_OPACITY, CMD_END_OF_VIEW}));
  EXPECT_EQ(
      buffer.doubles, (std::vector<double>{3.0, static_cast<double>(0.6f)}));
  EXPECT_TRUE(buffer.rawProps.empty());
}

TEST(AnimatedPropBufferEncoderTest, fallsBackOnUnsupportedTypedTransformOps) {
  std::vector<Transform> unsupported;

  // translateZ != 0
  unsupported.push_back(Transform::Translate(0.0f, 0.0f, 5.0f));
  // scaleZ != 1 (non-uniform)
  unsupported.push_back(Transform::Scale(1.0f, 1.0f, 2.0f));
  // skewZ != 0
  {
    Transform skewZ = Transform::Identity();
    skewZ.operations.push_back(
        TransformOperation{
            .type = TransformOperationType::Skew,
            .x = ValueUnit{0.0f, UnitType::Point},
            .y = ValueUnit{0.0f, UnitType::Point},
            .z = ValueUnit{0.5f, UnitType::Point}});
    unsupported.push_back(skewZ);
  }
  // Percent on scale
  {
    Transform badScale = Transform::Identity();
    badScale.operations.push_back(
        TransformOperation{
            .type = TransformOperationType::Scale,
            .x = ValueUnit{50.0f, UnitType::Percent},
            .y = ValueUnit{50.0f, UnitType::Percent},
            .z = ValueUnit{50.0f, UnitType::Percent}});
    unsupported.push_back(badScale);
  }
  // Undefined unit on non-zero translateX
  {
    Transform badTranslate = Transform::Identity();
    badTranslate.operations.push_back(
        TransformOperation{
            .type = TransformOperationType::Translate,
            .x = ValueUnit{10.0f, UnitType::Undefined},
            .y = ValueUnit{0.0f, UnitType::Point},
            .z = ValueUnit{0.0f, UnitType::Point}});
    unsupported.push_back(badTranslate);
  }

  for (size_t i = 0; i < unsupported.size(); ++i) {
    SCOPED_TRACE(i);
    AnimatedPropsBuilder builder;
    builder.setOpacity(0.5f);
    builder.setTransform(unsupported[i]);
    std::unordered_map<Tag, AnimatedProps> updates;
    updates.emplace(10, builder.get());
    auto buffer = encodeAnimatedProps(updates);

    EXPECT_EQ(
        buffer.ints,
        (std::vector<int>{
            CMD_START_OF_VIEW, 10, CMD_RAW_PROPS, CMD_END_OF_VIEW}));
    EXPECT_TRUE(buffer.doubles.empty());
    ASSERT_EQ(buffer.rawProps.size(), 1u);
    EXPECT_DOUBLE_EQ(buffer.rawProps[0]["opacity"].asDouble(), 0.5);
  }
}

TEST(
    AnimatedPropBufferEncoderTest,
    fallsBackCleanlyForMixedUnsupportedRawOrTypedWithoutAffectingSiblingViews) {
  std::unordered_map<Tag, AnimatedProps> updates;

  // View 1: pure typed props -> encoded into flat buffers.
  {
    AnimatedPropsBuilder builder;
    builder.setOpacity(0.8f);
    updates.emplace(1, builder.get());
  }
  // View 2: unsupported rawProp reset + typed override -> falls back cleanly.
  {
    AnimatedPropsBuilder builder;
    builder.setOpacity(0.75f);
    auto props = builder.get();
    props.rawProps =
        std::make_unique<RawProps>(folly::dynamic::object("opacity", nullptr));
    updates.emplace(2, std::move(props));
  }
  // View 3: supported rawProp + unsupported typed prop -> falls back cleanly.
  {
    AnimatedPropsBuilder builder;
    builder.setOpacity(0.25f);
    builder.setShadowOffset(Size{.width = 4, .height = 6});
    auto props = builder.get();
    props.rawProps =
        std::make_unique<RawProps>(folly::dynamic::object("elevation", 3));
    updates.emplace(3, std::move(props));
  }

  auto buffer = encodeAnimatedProps(updates);
  // Only view 1 contributes a double (0.8f); views 2 and 3 fall back cleanly.
  ASSERT_EQ(buffer.doubles.size(), 1u);
  EXPECT_DOUBLE_EQ(buffer.doubles[0], static_cast<double>(0.8f));
  ASSERT_EQ(buffer.rawProps.size(), 2u);
  // 3 views x 4 ints each (START, tag, OPACITY/RAW_PROPS, END).
  EXPECT_EQ(buffer.ints.size(), 12u);
  size_t rawIdx = 0;
  for (size_t i = 0; i < buffer.ints.size(); i += 4) {
    EXPECT_EQ(buffer.ints[i], CMD_START_OF_VIEW);
    EXPECT_EQ(buffer.ints[i + 3], CMD_END_OF_VIEW);
    const int tag = buffer.ints[i + 1];
    if (tag == 1) {
      EXPECT_EQ(buffer.ints[i + 2], CMD_OPACITY);
    } else if (tag == 2) {
      EXPECT_EQ(buffer.ints[i + 2], CMD_RAW_PROPS);
      EXPECT_DOUBLE_EQ(buffer.rawProps[rawIdx]["opacity"].asDouble(), 0.75);
      ++rawIdx;
    } else if (tag == 3) {
      EXPECT_EQ(buffer.ints[i + 2], CMD_RAW_PROPS);
      EXPECT_EQ(buffer.rawProps[rawIdx]["elevation"].asInt(), 3);
      EXPECT_DOUBLE_EQ(buffer.rawProps[rawIdx]["opacity"].asDouble(), 0.25);
      EXPECT_DOUBLE_EQ(
          buffer.rawProps[rawIdx]["shadowOffset"]["width"].asDouble(), 4.0);
      ++rawIdx;
    } else {
      FAIL() << "Unexpected tag " << tag;
    }
  }
  EXPECT_EQ(rawIdx, 2u);
}

} // namespace facebook::react
