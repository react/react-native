/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/animationbackend/AnimatedPropsBuilder.h>
#include <react/renderer/animationbackend/AnimatedPropsSerializer.h>
#include <react/renderer/graphics/Color.h>

namespace facebook::react {

TEST(AnimatedPropsSerializerTest, packsColorsAsArgbIntegers) {
  AnimatedPropsBuilder builder;
  builder.setBackgroundColor(colorFromRGBA(0x11, 0x22, 0x33, 0x44));
  builder.setOutlineColor(colorFromRGBA(0xAA, 0xBB, 0xCC, 0xFF));

  auto packed = animationbackend::packAnimatedProps(builder.get());

  EXPECT_EQ(packed["backgroundColor"].asInt(), 0x44112233);
  EXPECT_EQ(packed["outlineColor"].asInt(), static_cast<int32_t>(0xFFAABBCC));
}

TEST(AnimatedPropsSerializerTest, keepsTheChannelsOfATransparentColor) {
  AnimatedPropsBuilder builder;
  builder.setShadowColor(colorFromRGBA(0x11, 0x22, 0x33, 0x00));

  auto packed = animationbackend::packAnimatedProps(builder.get());

  EXPECT_EQ(packed["shadowColor"].asInt(), 0x00112233);
}

TEST(AnimatedPropsSerializerTest, packsBorderColorsPerEdge) {
  CascadedBorderColors borderColors{};
  borderColors.all = colorFromRGBA(0x01, 0x02, 0x03, 0xFF);
  borderColors.left = colorFromRGBA(0x10, 0x20, 0x30, 0x80);
  AnimatedPropsBuilder builder;
  builder.setBorderColor(borderColors);

  auto packed = animationbackend::packAnimatedProps(builder.get());

  EXPECT_EQ(packed["borderColor"].asInt(), static_cast<int32_t>(0xFF010203));
  EXPECT_EQ(
      packed["borderLeftColor"].asInt(), static_cast<int32_t>(0x80102030));
  EXPECT_EQ(packed.count("borderTopColor"), 0);
}

TEST(AnimatedPropsSerializerTest, packsShadowColorsInsideShadowObjects) {
  BoxShadow boxShadow{};
  boxShadow.color = colorFromRGBA(0x12, 0x34, 0x56, 0x78);
  FilterFunction dropShadow{
      .type = FilterType::DropShadow,
      .parameters =
          DropShadowParams{.color = colorFromRGBA(0x9A, 0xBC, 0xDE, 0xF0)}};
  AnimatedPropsBuilder builder;
  builder.setBoxShadow(std::vector<BoxShadow>{boxShadow});
  builder.setFilter(std::vector<FilterFunction>{dropShadow});

  auto packed = animationbackend::packAnimatedProps(builder.get());

  EXPECT_EQ(packed["boxShadow"][0]["color"].asInt(), 0x78123456);
  EXPECT_EQ(
      packed["filter"][0]["dropShadow"]["color"].asInt(),
      static_cast<int32_t>(0xF09ABCDE));
}

} // namespace facebook::react
