/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/css/CSSCornerShape.h>

namespace facebook::react {

TEST(CSSCornerShape, keywordsAndFunctions) {
  EXPECT_EQ(
      parseCornerShape("round squircle bevel scoop"),
      parseCornerShape(
          "superellipse(1) superellipse(2) superellipse(0) superellipse(-1)"));
  EXPECT_EQ(
      parseCornerShape("square notch"),
      parseCornerShape("superellipse(infinity) superellipse(-infinity)"));
  EXPECT_EQ(
      parseCornerShape(" SuPeReLlIpSe( -1.5 ) "),
      (CornerShapeParameters{-1.5f, -1.5f, -1.5f, -1.5f}));
}

TEST(CSSCornerShape, adjacentFunctionValues) {
  EXPECT_EQ(
      parseCornerShape("superellipse(2)round"),
      (CornerShapeParameters{2, 1, 2, 1}));
  EXPECT_EQ(
      parseCornerShape("superellipse(1)superellipse(2)"),
      (CornerShapeParameters{1, 2, 1, 2}));
  EXPECT_FALSE(parseCornerShape("roundbevel"));
}

TEST(CSSCornerShape, physicalCornersFollowRadiusSwapping) {
  CornerShapeDeclarations declarations;
  declarations.values[0] = "bevel round squircle scoop";
  EXPECT_EQ(declarations.resolve(true), (CornerShapeParameters{0, 1, 2, -1}));
  EXPECT_EQ(
      declarations.resolve(true, true), (CornerShapeParameters{1, 0, -1, 2}));
  declarations.values[4] = "scoop bevel"; // left
  declarations.values[9] = "squircle"; // top left
  EXPECT_EQ(
      declarations.resolve(true, true), (CornerShapeParameters{1, 2, 0, 2}));
  declarations.values[13] =
      "bevel"; // start start overrides top left after swapping
  EXPECT_EQ(
      declarations.resolve(true, true), (CornerShapeParameters{1, 0, 0, 2}));
  EXPECT_EQ(declarations.resolve(true), (CornerShapeParameters{2, 0, 2, 0}));
}

TEST(CSSCornerShape, ltrSubtreeInSwappedRtlRoot) {
  CornerShapeDeclarations declarations;
  declarations.values[9] = "notch"; // top left
  // The root swaps physical radii to start/end, but start is left here.
  EXPECT_EQ(
      declarations.resolve(false, true),
      (CornerShapeParameters{-INFINITY, 1, 1, 1}));
  EXPECT_EQ(
      declarations.resolve(true, true),
      (CornerShapeParameters{1, -INFINITY, 1, 1}));
}

TEST(CSSCornerShape, expandsClockwise) {
  EXPECT_EQ(parseCornerShape("bevel"), (CornerShapeParameters{0, 0, 0, 0}));
  EXPECT_EQ(
      parseCornerShape("bevel round"), (CornerShapeParameters{0, 1, 0, 1}));
  EXPECT_EQ(
      parseCornerShape("bevel round scoop"),
      (CornerShapeParameters{0, 1, -1, 1}));
  EXPECT_EQ(
      parseCornerShape("bevel round scoop squircle"),
      (CornerShapeParameters{0, 1, -1, 2}));
}

TEST(CSSCornerShape, rejectsEntireInvalidDeclaration) {
  for (auto value :
       {"",
        " ",
        "continuous",
        "round, bevel",
        "round scoop bevel notch round",
        "superellipse()",
        "superellipse(3px)",
        "superellipse(+infinity)",
        "superellipse(1 2)",
        "superellipse(- infinity)",
        "bevel bad"}) {
    EXPECT_FALSE(parseCornerShape(value)) << value;
  }
  EXPECT_FALSE(parseCornerShape("bevel scoop", 1));
  EXPECT_FALSE(parseCornerShape("bevel scoop round", 2));
}

TEST(CSSCornerShape, numericShorthands) {
  EXPECT_EQ(
      expandCornerShape({-1.5f}, 1),
      (CornerShapeParameters{-1.5f, -1.5f, -1.5f, -1.5f}));
  EXPECT_EQ(
      expandCornerShape({-1, 2}, 2), (CornerShapeParameters{-1, 2, -1, 2}));
  EXPECT_EQ(
      expandCornerShape({0, 1, 2}, 3), (CornerShapeParameters{0, 1, 2, 1}));
}

TEST(CSSCornerShape, numericUpdatesWithStaticOverrides) {
  CornerShapeDeclarations declarations;
  declarations.values[0] = expandCornerShape({-1.5f, 2}, 2);
  declarations.values[1] = "bevel round";
  EXPECT_EQ(
      declarations.resolve(false), (CornerShapeParameters{0, 1, -1.5f, 2}));
  declarations.values[0] = expandCornerShape({0.25f}, 1);
  EXPECT_EQ(
      declarations.resolve(false), (CornerShapeParameters{0, 1, 0.25f, 0.25f}));
  declarations.values[1] = std::monostate{};
  EXPECT_EQ(
      declarations.resolve(false),
      (CornerShapeParameters{0.25f, 0.25f, 0.25f, 0.25f}));
  declarations.values[0] = std::monostate{};
  EXPECT_FALSE(declarations.resolve(false));
}

TEST(CSSCornerShape, logicalOverridesAndRemoval) {
  CornerShapeDeclarations declarations;
  EXPECT_FALSE(declarations.resolve(false));
  auto set = [&](std::string_view name, const char* value) {
    for (size_t i = 0; i < declarations.names.size(); ++i) {
      if (name == declarations.names[i]) {
        declarations.values[i] = value;
        return;
      }
    }
    FAIL() << name;
  };
  set("cornerShape", "round");
  set("cornerBlockStartShape", "bevel squircle");
  set("cornerEndStartShape", "scoop");
  EXPECT_EQ(declarations.resolve(false), (CornerShapeParameters{0, 2, 1, -1}));
  EXPECT_EQ(declarations.resolve(true), (CornerShapeParameters{2, 0, -1, 1}));
  set("cornerEndStartShape", "");
  set("cornerBottomShape", "scoop bevel");
  EXPECT_EQ(declarations.resolve(true), (CornerShapeParameters{2, 0, 0, -1}));
}

} // namespace facebook::react
