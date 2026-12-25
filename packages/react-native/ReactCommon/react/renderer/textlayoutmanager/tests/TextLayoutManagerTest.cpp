/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <limits>
#include <type_traits>

#include <react/renderer/textlayoutmanager/TextMeasureCache.h>
#include <react/renderer/textlayoutmanager/TextMeasurementRounding.h>

using namespace facebook::react;

TEST(TextLayoutManagerTest, defaultTextAttributesAreLayoutEquivalent) {
  TextAttributes lhs;
  TextAttributes rhs;

  EXPECT_TRUE(areTextAttributesEquivalentLayoutWise(lhs, rhs));
  EXPECT_EQ(
      textAttributesHashLayoutWise(lhs), textAttributesHashLayoutWise(rhs));
}

TEST(TextLayoutManagerTest, maxFontSizeMultiplierAffectsLayoutCacheEquality) {
  TextAttributes lhs;
  TextAttributes rhs;

  lhs.fontSize = rhs.fontSize = 16;
  lhs.fontSizeMultiplier = rhs.fontSizeMultiplier = 2;
  lhs.maxFontSizeMultiplier = 1;
  rhs.maxFontSizeMultiplier = 2;

  EXPECT_FALSE(areTextAttributesEquivalentLayoutWise(lhs, rhs));
}

TEST(TextLayoutManagerTest, maxFontSizeMultiplierAffectsLayoutCacheHash) {
  TextAttributes lhs;
  TextAttributes rhs;

  lhs.fontSize = rhs.fontSize = 16;
  lhs.fontSizeMultiplier = rhs.fontSizeMultiplier = 2;
  lhs.maxFontSizeMultiplier = 1;
  rhs.maxFontSizeMultiplier = 2;

  EXPECT_NE(
      textAttributesHashLayoutWise(lhs), textAttributesHashLayoutWise(rhs));
}

TEST(TextLayoutManagerTest, fontVariationSettingsAffectLayoutCacheEquality) {
  TextAttributes lhs;
  TextAttributes rhs;

  lhs.fontVariationSettings = "'wght' 400";
  rhs.fontVariationSettings = "'wght' 700";

  EXPECT_FALSE(areTextAttributesEquivalentLayoutWise(lhs, rhs));
}

TEST(TextLayoutManagerTest, fontVariationSettingsAffectLayoutCacheHash) {
  TextAttributes lhs;
  TextAttributes rhs;

  lhs.fontVariationSettings = "'wght' 400";
  rhs.fontVariationSettings = "'wght' 700";

  EXPECT_NE(
      textAttributesHashLayoutWise(lhs), textAttributesHashLayoutWise(rhs));
}

TEST(TextLayoutManagerTest, emptyFontVariationSettingsClearInheritedSettings) {
  TextAttributes parent;
  TextAttributes child;

  parent.fontVariationSettings = "'wght' 700";
  child.fontVariationSettings = "";
  parent.apply(child);

  EXPECT_TRUE(parent.fontVariationSettings.has_value());
  EXPECT_TRUE(parent.fontVariationSettings->empty());
}

TEST(TextLayoutManagerTest, hashedLayoutAttributesAffectCacheKeys) {
  TextAttributes baseline;
  baseline.fontFamily = "Inter";
  baseline.fontSize = 16;
  baseline.fontSizeMultiplier = 1;
  baseline.maxFontSizeMultiplier = 2;
  baseline.letterSpacing = 0.5;
  baseline.lineHeight = 20;
  baseline.fontWeight = FontWeight::Weight400;
  baseline.fontStyle = FontStyle::Normal;
  baseline.fontVariant = FontVariant::Default;
  baseline.fontVariationSettings = "'wght' 400";
  baseline.allowFontScaling = true;
  baseline.dynamicTypeRamp = DynamicTypeRamp::Body;
  baseline.alignment = TextAlignment::Natural;

  struct TestCase {
    const char* name;
    void (*mutate)(TextAttributes&);
  };
  const std::array<TestCase, 13> testCases{{
      {.name = "fontFamily",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.fontFamily = "Roboto";
           }},
      {.name = "fontSize",
       .mutate = [](TextAttributes& attributes) { attributes.fontSize = 17; }},
      {.name = "fontSizeMultiplier",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.fontSizeMultiplier = 1.5;
           }},
      {.name = "maxFontSizeMultiplier",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.maxFontSizeMultiplier = 3;
           }},
      {.name = "letterSpacing",
       .mutate =
           [](TextAttributes& attributes) { attributes.letterSpacing = 1; }},
      {.name = "lineHeight",
       .mutate =
           [](TextAttributes& attributes) { attributes.lineHeight = 24; }},
      {.name = "fontWeight",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.fontWeight = FontWeight::Weight700;
           }},
      {.name = "fontStyle",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.fontStyle = FontStyle::Italic;
           }},
      {.name = "fontVariant",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.fontVariant = FontVariant::SmallCaps;
           }},
      {.name = "fontVariationSettings",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.fontVariationSettings = "'wght' 700";
           }},
      {.name = "allowFontScaling",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.allowFontScaling = false;
           }},
      {.name = "dynamicTypeRamp",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.dynamicTypeRamp = DynamicTypeRamp::Headline;
           }},
      {.name = "alignment",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.alignment = TextAlignment::Center;
           }},
  }};

  for (const auto& testCase : testCases) {
    SCOPED_TRACE(testCase.name);
    auto changed = baseline;
    testCase.mutate(changed);

    EXPECT_FALSE(areTextAttributesEquivalentLayoutWise(baseline, changed));
    EXPECT_NE(
        textAttributesHashLayoutWise(baseline),
        textAttributesHashLayoutWise(changed));
  }
}

TEST(TextLayoutManagerTest, additionalLayoutAttributesAffectCacheKeyEquality) {
  AttributedString baseline;
  baseline.appendFragment({.string = "Text"});

  struct TestCase {
    const char* name;
    void (*mutate)(TextAttributes&);
  };
  const std::array<TestCase, 6> testCases{{
      {.name = "textTransform",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.textTransform = TextTransform::Uppercase;
           }},
      {.name = "baseWritingDirection",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.baseWritingDirection = WritingDirection::RightToLeft;
           }},
      {.name = "lineBreakStrategy",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.lineBreakStrategy =
                 LineBreakStrategy::HangulWordPriority;
           }},
      {.name = "lineBreakMode",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.lineBreakMode = LineBreakMode::Char;
           }},
      {.name = "layoutDirection",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.layoutDirection = LayoutDirection::RightToLeft;
           }},
      {.name = "textEffects",
       .mutate =
           [](TextAttributes& attributes) {
             attributes.textEffects.push_back(
                 {.name = "scale", .props = nullptr});
           }},
  }};

  for (const auto& testCase : testCases) {
    SCOPED_TRACE(testCase.name);
    auto changed = baseline;
    testCase.mutate(changed.getFragments().front().textAttributes);

    EXPECT_FALSE(
        TextMeasureCacheKey{.attributedString = baseline} ==
        TextMeasureCacheKey{.attributedString = changed});
    EXPECT_FALSE(
        LineMeasureCacheKey{.attributedString = baseline} ==
        LineMeasureCacheKey{.attributedString = changed});
  }
}

TEST(TextLayoutManagerTest, equivalentPopulatedLayoutAttributesHashEqually) {
  TextAttributes lhs;
  lhs.fontFamily = "Inter";
  lhs.fontSize = 16;
  lhs.fontSizeMultiplier = 1;
  lhs.maxFontSizeMultiplier = 2;
  lhs.letterSpacing = 0.5;
  lhs.lineHeight = 20;
  lhs.fontWeight = FontWeight::Weight400;
  lhs.fontStyle = FontStyle::Italic;
  lhs.fontVariant = FontVariant::SmallCaps;
  lhs.fontVariationSettings = "'wght' 400";
  lhs.allowFontScaling = true;
  lhs.dynamicTypeRamp = DynamicTypeRamp::Body;
  lhs.alignment = TextAlignment::Center;

  auto rhs = lhs;

  EXPECT_TRUE(areTextAttributesEquivalentLayoutWise(lhs, rhs));
  EXPECT_EQ(
      textAttributesHashLayoutWise(lhs), textAttributesHashLayoutWise(rhs));
}

// Measurements are rounded to the pixel grid, so a measurement cached at one
// pixel scale factor must not satisfy a lookup at another. Keys that differ
// only by pointScaleFactor must compare unequal.
TEST(TextLayoutManagerTest, pointScaleFactorAffectsTextMeasureCacheEquality) {
  TextMeasureCacheKey lhs;
  TextMeasureCacheKey rhs;

  lhs.pointScaleFactor = 2.0;
  rhs.pointScaleFactor = 1.6;
  EXPECT_FALSE(lhs == rhs);

  rhs.pointScaleFactor = 2.0;
  EXPECT_TRUE(lhs == rhs);
}

TEST(TextLayoutManagerTest, pointScaleFactorAffectsTextMeasureCacheHash) {
  TextMeasureCacheKey lhs;
  TextMeasureCacheKey rhs;

  lhs.pointScaleFactor = 2.0;
  rhs.pointScaleFactor = 1.6;

  EXPECT_NE(
      std::hash<TextMeasureCacheKey>{}(lhs),
      std::hash<TextMeasureCacheKey>{}(rhs));
}

// Same invariant for the prepared-text cache: a prepared layout is pixel-grid
// rounded and is only reusable at the pixel scale factor it was prepared at.
TEST(TextLayoutManagerTest, pointScaleFactorAffectsPreparedTextCacheEquality) {
  PreparedTextCacheKey lhs;
  PreparedTextCacheKey rhs;

  lhs.pointScaleFactor = 2.0;
  rhs.pointScaleFactor = 1.6;
  EXPECT_FALSE(lhs == rhs);

  rhs.pointScaleFactor = 2.0;
  EXPECT_TRUE(lhs == rhs);
}

TEST(TextLayoutManagerTest, pointScaleFactorAffectsPreparedTextCacheHash) {
  PreparedTextCacheKey lhs;
  PreparedTextCacheKey rhs;

  lhs.pointScaleFactor = 2.0;
  rhs.pointScaleFactor = 1.6;

  EXPECT_NE(
      std::hash<PreparedTextCacheKey>{}(lhs),
      std::hash<PreparedTextCacheKey>{}(rhs));
}

// With data detectors on, a URL inside a nested Text with its own role is not
// detected, so the root Text's role must be part of the prepared-text cache
// key. Without data detectors it must not be, to keep the cache hit rate.
TEST(
    TextLayoutManagerTest,
    rootRoleAffectsPreparedTextCacheOnlyWithDataDetectors) {
  PreparedTextCacheKey lhs;
  PreparedTextCacheKey rhs;

  auto linkRoot = TextAttributes::defaultTextAttributes();
  linkRoot.accessibilityRole = AccessibilityRole::Link;
  lhs.attributedString.setBaseTextAttributes(linkRoot);
  rhs.attributedString.setBaseTextAttributes(
      TextAttributes::defaultTextAttributes());

  EXPECT_TRUE(lhs == rhs);

  lhs.paragraphAttributes.dataDetectorType = DataDetectorType::Link;
  rhs.paragraphAttributes.dataDetectorType = DataDetectorType::Link;
  EXPECT_FALSE(lhs == rhs);
  EXPECT_NE(
      std::hash<PreparedTextCacheKey>{}(lhs),
      std::hash<PreparedTextCacheKey>{}(rhs));

  rhs.attributedString.setBaseTextAttributes(linkRoot);
  EXPECT_TRUE(lhs == rhs);
  EXPECT_EQ(
      std::hash<PreparedTextCacheKey>{}(lhs),
      std::hash<PreparedTextCacheKey>{}(rhs));
}

// Tests for internal_roundTextMeasurementToPixelGrid (the pixel-grid rounding
// used by text measurement). A small epsilon is added before ceil so a
// dimension that lands exactly on a pixel boundary gains one physical pixel of
// slack (avoiding double->float->Yoga precision from clipping the last line or
// trailing glyph), while dimensions with sub-pixel headroom are left untouched.
// pointScaleFactor 3 (an @3x screen) is used so one physical pixel is 1/3 pt.
// These lock in the behavior of D7074168 / PR #54260 in the new architecture,
// with the unit coverage that change lacked.
namespace {
constexpr Float kScale = 3.0;
long heightInPixels(Size raw) {
  return std::lround(
      internal_roundTextMeasurementToPixelGrid(raw, kScale).height * kScale);
}
long widthInPixels(Size raw) {
  return std::lround(
      internal_roundTextMeasurementToPixelGrid(raw, kScale).width * kScale);
}
} // namespace

// Height exactly on a pixel boundary gains one extra physical pixel (60 -> 61)
// so the final line is not clipped after layout rounding.
TEST(TextMeasurementRoundingTest, addsSlackWhenHeightOnPixelBoundary) {
  EXPECT_EQ(heightInPixels(Size{100.0, 20.0}), 61);
}

// Width exactly on a pixel boundary likewise gains one extra physical pixel so
// the trailing glyph is not clipped (matches the legacy both-dimensions fix).
TEST(TextMeasurementRoundingTest, addsSlackWhenWidthOnPixelBoundary) {
  EXPECT_EQ(widthInPixels(Size{20.0, 100.0}), 61);
}

// Height with sub-pixel headroom must NOT be inflated: 20.1pt -> 60.3px ->
// 61px, never 62. The epsilon only nudges boundary values, so text is not made
// taller than needed.
TEST(TextMeasurementRoundingTest, doesNotInflateHeightWithSubpixelHeadroom) {
  EXPECT_EQ(heightInPixels(Size{100.0, 20.1}), 61);
}

// Width with sub-pixel headroom must NOT be inflated either: 20.1pt -> 61px.
TEST(TextMeasurementRoundingTest, doesNotInflateWidthWithSubpixelHeadroom) {
  EXPECT_EQ(widthInPixels(Size{20.1, 100.0}), 61);
}

TEST(TextLayoutManagerTest, cacheKeysDistinguishAdjacentFloatValues) {
  AttributedString first;
  TextAttributes attributes;
  attributes.fontSize = 16;
  first.appendFragment({.string = "Text", .textAttributes = attributes});
  auto second = first;
  second.getFragments().front().textAttributes.fontSize =
      std::nextafter(attributes.fontSize, Float{17});

  EXPECT_NE(
      (TextMeasureCacheKey{.attributedString = first}),
      (TextMeasureCacheKey{.attributedString = second}));
  EXPECT_NE(
      (LineMeasureCacheKey{.attributedString = first}),
      (LineMeasureCacheKey{.attributedString = second}));
  EXPECT_NE(
      (PreparedTextCacheKey{.attributedString = first}),
      (PreparedTextCacheKey{.attributedString = second}));

  ParagraphAttributes paragraph;
  paragraph.minimumFontSize = 8;
  paragraph.minimumFontScale = 0.5;
  auto changed = paragraph;
  changed.minimumFontSize = std::nextafter(paragraph.minimumFontSize, Float{9});
  EXPECT_NE(
      (LineMeasureCacheKey{.paragraphAttributes = paragraph}),
      (LineMeasureCacheKey{.paragraphAttributes = changed}));
  changed = paragraph;
  changed.minimumFontScale =
      std::nextafter(paragraph.minimumFontScale, Float{1});
  EXPECT_NE(
      (LineMeasureCacheKey{.paragraphAttributes = paragraph}),
      (LineMeasureCacheKey{.paragraphAttributes = changed}));

  const auto scale = Float{2};
  const auto nextScale = std::nextafter(scale, Float{3});
  EXPECT_NE(
      (TextMeasureCacheKey{.pointScaleFactor = scale}),
      (TextMeasureCacheKey{.pointScaleFactor = nextScale}));
  EXPECT_NE(
      (PreparedTextCacheKey{.pointScaleFactor = scale}),
      (PreparedTextCacheKey{.pointScaleFactor = nextScale}));
}

TEST(TextLayoutManagerTest, cacheKeysHashUnsetFloatRepresentationsEqually) {
  const auto expectSameKey = [](const auto& lhs, const auto& rhs) {
    using Key = std::decay_t<decltype(lhs)>;
    EXPECT_EQ(lhs, rhs);
    EXPECT_EQ(std::hash<Key>{}(lhs), std::hash<Key>{}(rhs));
  };

  for (const auto value : {std::numeric_limits<Float>::quiet_NaN(), Float{0}}) {
    SCOPED_TRACE(value);
    TextAttributes attributes;
    attributes.fontSize = value;
    AttributedString first;
    first.appendFragment({.string = "Text", .textAttributes = attributes});
    auto second = first;
    second.getFragments().front().textAttributes.fontSize = -value;
    expectSameKey(
        TextMeasureCacheKey{.attributedString = first},
        TextMeasureCacheKey{.attributedString = second});
    expectSameKey(
        LineMeasureCacheKey{.attributedString = first},
        LineMeasureCacheKey{.attributedString = second});
    expectSameKey(
        PreparedTextCacheKey{.attributedString = first},
        PreparedTextCacheKey{.attributedString = second});

    ParagraphAttributes paragraph;
    paragraph.minimumFontScale = value;
    auto changed = paragraph;
    changed.minimumFontScale = -value;
    expectSameKey(
        TextMeasureCacheKey{.paragraphAttributes = paragraph},
        TextMeasureCacheKey{.paragraphAttributes = changed});
    expectSameKey(
        LineMeasureCacheKey{.paragraphAttributes = paragraph},
        LineMeasureCacheKey{.paragraphAttributes = changed});
    expectSameKey(
        PreparedTextCacheKey{.paragraphAttributes = paragraph},
        PreparedTextCacheKey{.paragraphAttributes = changed});

    expectSameKey(
        TextMeasureCacheKey{.pointScaleFactor = value},
        TextMeasureCacheKey{.pointScaleFactor = -value});
    expectSameKey(
        PreparedTextCacheKey{.pointScaleFactor = value},
        PreparedTextCacheKey{.pointScaleFactor = -value});
  }
}

TEST(TextLayoutManagerTest, identicalInfiniteFontLimitsAreReusableCacheKeys) {
  ParagraphAttributes paragraph;
  paragraph.minimumFontSize = std::numeric_limits<Float>::infinity();
  const LineMeasureCacheKey key{.paragraphAttributes = paragraph};
  LineMeasureCache cache{1};
  int measurements = 0;
  const auto measure = [&] {
    ++measurements;
    return LinesMeasurements{};
  };

  cache.get(key, measure);
  cache.get(key, measure);

  EXPECT_EQ(measurements, 1);
}

TEST(TextLayoutManagerTest, preparedCacheDistinguishesHashedLineBreakModes) {
  AttributedString first;
  first.appendFragment({.string = "Text"});
  auto second = first;
  second.getFragments().front().textAttributes.lineBreakMode =
      LineBreakMode::Char;

  EXPECT_FALSE(
      (PreparedTextCacheKey{.attributedString = first} ==
       PreparedTextCacheKey{.attributedString = second}));
}

TEST(TextLayoutManagerTest, preparedCacheReusesNaNShadowOffsets) {
  TextAttributes attributes;
  attributes.textShadowOffset =
      Size{.width = std::numeric_limits<Float>::quiet_NaN(), .height = 1};
  AttributedString text;
  text.appendFragment({.string = "Text", .textAttributes = attributes});
  const PreparedTextCacheKey first{.attributedString = text};
  auto second = first;
  second.attributedString.getFragments()
      .front()
      .textAttributes.textShadowOffset->width =
      -attributes.textShadowOffset->width;

  EXPECT_EQ(first, second);
  EXPECT_EQ(
      std::hash<PreparedTextCacheKey>{}(first),
      std::hash<PreparedTextCacheKey>{}(second));

  SimpleThreadSafeCache<PreparedTextCacheKey, int, 1> cache;
  int preparations = 0;
  const auto prepare = [&] { return ++preparations; };
  EXPECT_EQ(cache.get(first, prepare), 1);
  EXPECT_EQ(cache.get(second, prepare), 1);
  EXPECT_EQ(cache.get(PreparedTextCacheKey{}, prepare), 2);
  EXPECT_EQ(cache.get(first, prepare), 3);
}
