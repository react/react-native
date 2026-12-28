/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <UIKit/UIKit.h>
#import <XCTest/XCTest.h>

#import <react/renderer/animationbackend/AnimatedPropsBuilder.h>
#import <react/renderer/animationbackend/AnimatedPropsSerializer.h>
#import <react/renderer/graphics/Color.h>

#import <array>
#import <cmath>
#import <string>
#import <vector>

using facebook::react::AnimatedPropsBuilder;
using facebook::react::CascadedBorderColors;
using facebook::react::Color;
using facebook::react::colorFromComponents;
using facebook::react::colorFromRGBA;
using facebook::react::ColorSpace;
using facebook::react::SharedColor;
namespace animationbackend = facebook::react::animationbackend;

@interface RCTAnimatedPropsSerializerTests : XCTestCase
@end

@implementation RCTAnimatedPropsSerializerTests

- (int32_t)packedBackgroundColor:(const SharedColor &)color
{
  AnimatedPropsBuilder builder;
  builder.setBackgroundColor(color);
  return static_cast<int32_t>(animationbackend::packAnimatedProps(builder.get())["backgroundColor"].asInt());
}

- (int32_t)argbFromUIColor:(UIColor *)color
{
  std::array<CGFloat, 4> rgba{};
  [color getRed:&rgba[0] green:&rgba[1] blue:&rgba[2] alpha:&rgba[3]];
  auto channel = [](CGFloat value) { return static_cast<uint32_t>(std::lround(value * 255)) & 0xff; };
  return static_cast<int32_t>(
      (channel(rgba[3]) << 24) | (channel(rgba[0]) << 16) | (channel(rgba[1]) << 8) | channel(rgba[2]));
}

- (SharedColor)semanticColorNamed:(const std::string &)name
{
  std::vector<std::string> items{name};
  return SharedColor(Color::createSemanticColor(items));
}

- (void)testFixedColorPacksItsBytes
{
  XCTAssertEqual([self packedBackgroundColor:colorFromRGBA(0x11, 0x22, 0x33, 0x44)], 0x44112233);
  XCTAssertEqual([self packedBackgroundColor:colorFromRGBA(0xAA, 0xBB, 0xCC, 0xFF)], static_cast<int32_t>(0xFFAABBCC));
}

- (void)testSemanticColorResolvesInTheCurrentAppearance
{
  auto systemRed = [self semanticColorNamed:"systemRed"];
  UITraitCollection *light = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleLight];
  UITraitCollection *dark = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleDark];

  __block int32_t packedLight = 0;
  __block int32_t packedDark = 0;
  [light performAsCurrentTraitCollection:^{
    packedLight = [self packedBackgroundColor:systemRed];
  }];
  [dark performAsCurrentTraitCollection:^{
    packedDark = [self packedBackgroundColor:systemRed];
  }];

  XCTAssertEqual(packedLight, [self argbFromUIColor:[UIColor.systemRedColor resolvedColorWithTraitCollection:light]]);
  XCTAssertEqual(packedDark, [self argbFromUIColor:[UIColor.systemRedColor resolvedColorWithTraitCollection:dark]]);
  XCTAssertNotEqual(packedLight, packedDark);
}

- (void)testWideGamutColorKeepsTheBytesOfItsIntegerConversion
{
  auto displayP3Red =
      colorFromComponents({.red = 1, .green = 0, .blue = 0, .alpha = 1, .colorSpace = ColorSpace::DisplayP3});

  XCTAssertEqual([self packedBackgroundColor:displayP3Red], static_cast<int32_t>(*displayP3Red));
}

- (void)testMissingSemanticColorIsNotPackedAsABorderColor
{
  auto missing = [self semanticColorNamed:"notASystemColor"];
  CascadedBorderColors borderColors{};
  borderColors.left = missing;
  AnimatedPropsBuilder builder;
  builder.setBorderColor(borderColors);

  auto packed = animationbackend::packAnimatedProps(builder.get());

  XCTAssertFalse(static_cast<bool>(missing));
  XCTAssertEqual(packed.count("borderLeftColor"), 0u);
}

@end
