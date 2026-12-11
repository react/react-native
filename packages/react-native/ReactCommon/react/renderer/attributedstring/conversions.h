/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/Debug.h>
#include <React/RendererCore.h>
#include <React/View.h>
#include <react/featureflags/ReactNativePublicFeatureFlags.h>
#include <react/renderer/attributedstring/AttributedString.h>
#include <react/renderer/attributedstring/ParagraphAttributes.h>
#include <react/renderer/attributedstring/TextAttributes.h>
#include <react/renderer/attributedstring/primitives.h>
#include <react/renderer/css/CSSFontVariant.h>
#include <react/renderer/css/CSSValueParser.h>
#include <unordered_map>

#ifdef RN_SERIALIZABLE_STATE
#include <React/MapBuffer.h>
#include <folly/json.h>
#endif

#include <glog/logging.h>

namespace facebook::react {

inline std::string toString(const DynamicTypeRamp &dynamicTypeRamp)
{
  switch (dynamicTypeRamp) {
    case DynamicTypeRamp::Caption2:
      return "caption2";
    case DynamicTypeRamp::Caption1:
      return "caption1";
    case DynamicTypeRamp::Footnote:
      return "footnote";
    case DynamicTypeRamp::Subheadline:
      return "subheadline";
    case DynamicTypeRamp::Callout:
      return "callout";
    case DynamicTypeRamp::Body:
      return "body";
    case DynamicTypeRamp::Headline:
      return "headline";
    case DynamicTypeRamp::Title3:
      return "title3";
    case DynamicTypeRamp::Title2:
      return "title2";
    case DynamicTypeRamp::Title1:
      return "title1";
    case DynamicTypeRamp::LargeTitle:
      return "largeTitle";
  }

  LOG(ERROR) << "Unsupported DynamicTypeRamp value";
  react_native_expect(false);

  // Sane default in case of parsing errors
  return "body";
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, DynamicTypeRamp &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "caption2") {
      result = DynamicTypeRamp::Caption2;
    } else if (string == "caption1") {
      result = DynamicTypeRamp::Caption1;
    } else if (string == "footnote") {
      result = DynamicTypeRamp::Footnote;
    } else if (string == "subheadline") {
      result = DynamicTypeRamp::Subheadline;
    } else if (string == "callout") {
      result = DynamicTypeRamp::Callout;
    } else if (string == "body") {
      result = DynamicTypeRamp::Body;
    } else if (string == "headline") {
      result = DynamicTypeRamp::Headline;
    } else if (string == "title3") {
      result = DynamicTypeRamp::Title3;
    } else if (string == "title2") {
      result = DynamicTypeRamp::Title2;
    } else if (string == "title1") {
      result = DynamicTypeRamp::Title1;
    } else if (string == "largeTitle") {
      result = DynamicTypeRamp::LargeTitle;
    } else {
      // sane default
      LOG(ERROR) << "Unsupported DynamicTypeRamp value: " << string;
      react_native_expect(false);
      result = DynamicTypeRamp::Body;
    }
    return;
  }

  LOG(ERROR) << "Unsupported DynamicTypeRamp type";
  react_native_expect(false);

  // Sane default in case of parsing errors
  result = DynamicTypeRamp::Body;
}

inline std::string toString(const EllipsizeMode &ellipsisMode)
{
  switch (ellipsisMode) {
    case EllipsizeMode::Clip:
      return "clip";
    case EllipsizeMode::Head:
      return "head";
    case EllipsizeMode::Tail:
      return "tail";
    case EllipsizeMode::Middle:
      return "middle";
  }

  LOG(ERROR) << "Unsupported EllipsizeMode value";
  react_native_expect(false);

  // Sane default in case of parsing errors
  return "tail";
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, EllipsizeMode &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "clip") {
      result = EllipsizeMode::Clip;
    } else if (string == "head") {
      result = EllipsizeMode::Head;
    } else if (string == "tail") {
      result = EllipsizeMode::Tail;
    } else if (string == "middle") {
      result = EllipsizeMode::Middle;
    } else {
      // sane default
      LOG(ERROR) << "Unsupported EllipsizeMode value: " << string;
      react_native_expect(false);
      result = EllipsizeMode::Tail;
    }
    return;
  }

  LOG(ERROR) << "Unsupported EllipsizeMode type";
  react_native_expect(false);

  // Sane default in case of parsing errors
  result = EllipsizeMode::Tail;
}

inline std::string toString(const TextBreakStrategy &textBreakStrategy)
{
  switch (textBreakStrategy) {
    case TextBreakStrategy::Simple:
      return "simple";
    case TextBreakStrategy::HighQuality:
      return "highQuality";
    case TextBreakStrategy::Balanced:
      return "balanced";
  }

  LOG(ERROR) << "Unsupported TextBreakStrategy value";
  react_native_expect(false);
  return "highQuality";
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, TextBreakStrategy &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "simple") {
      result = TextBreakStrategy::Simple;
    } else if (string == "highQuality") {
      result = TextBreakStrategy::HighQuality;
    } else if (string == "balanced") {
      result = TextBreakStrategy::Balanced;
    } else {
      // sane default
      LOG(ERROR) << "Unsupported TextBreakStrategy value: " << string;
      react_native_expect(false);
      result = TextBreakStrategy::HighQuality;
    }
    return;
  }

  LOG(ERROR) << "Unsupported TextBreakStrategy type";
  react_native_expect(false);
  result = TextBreakStrategy::HighQuality;
}

inline std::string toString(const TextWidthMode &textWidthMode)
{
  switch (textWidthMode) {
    case TextWidthMode::Auto:
      return "auto";
    case TextWidthMode::LongestLine:
      return "longest-line";
  }

  LOG(ERROR) << "Unsupported TextWidthMode value";
  react_native_expect(false);
  return "auto";
}

inline void fromRawValue(const PropsParserContext & /*context*/, const RawValue &value, TextWidthMode &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "auto") {
      result = TextWidthMode::Auto;
    } else if (string == "longest-line") {
      result = TextWidthMode::LongestLine;
    } else {
      LOG(ERROR) << "Unsupported TextWidthMode value: " << string;
      react_native_expect(false);
      result = TextWidthMode::Auto;
    }
    return;
  }

  LOG(ERROR) << "Unsupported TextWidthMode type";
  react_native_expect(false);
  result = TextWidthMode::Auto;
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, FontWeight &result)
{
  react_native_expect(value.hasType<std::string>() || value.hasType<int>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "normal") {
      result = FontWeight::Regular;
    } else if (string == "regular") {
      result = FontWeight::Regular;
    } else if (string == "bold") {
      result = FontWeight::Bold;
    } else if (string == "100") {
      result = FontWeight::Weight100;
    } else if (string == "200") {
      result = FontWeight::Weight200;
    } else if (string == "300") {
      result = FontWeight::Weight300;
    } else if (string == "400") {
      result = FontWeight::Weight400;
    } else if (string == "500") {
      result = FontWeight::Weight500;
    } else if (string == "600") {
      result = FontWeight::Weight600;
    } else if (string == "700") {
      result = FontWeight::Weight700;
    } else if (string == "800") {
      result = FontWeight::Weight800;
    } else if (string == "900") {
      result = FontWeight::Weight900;
    } else {
      LOG(ERROR) << "Unsupported FontWeight value: " << string;
      // sane default for prod
      result = FontWeight::Regular;
    }
    return;
  }

  if (value.hasType<int>()) {
    auto numeric = (int)value;
    if (numeric == 100) {
      result = FontWeight::Weight100;
    } else if (numeric == 200) {
      result = FontWeight::Weight200;
    } else if (numeric == 300) {
      result = FontWeight::Weight300;
    } else if (numeric == 400) {
      result = FontWeight::Weight400;
    } else if (numeric == 500) {
      result = FontWeight::Weight500;
    } else if (numeric == 600) {
      result = FontWeight::Weight600;
    } else if (numeric == 700) {
      result = FontWeight::Weight700;
    } else if (numeric == 800) {
      result = FontWeight::Weight800;
    } else if (numeric == 900) {
      result = FontWeight::Weight900;
    } else {
      LOG(ERROR) << "Unsupported FontWeight value: " << numeric;
      // sane default for prod
      result = FontWeight::Regular;
    }
    return;
  }

  LOG(ERROR) << "Unsupported FontWeight type";
  react_native_expect(false);
  result = FontWeight::Regular;
}

inline std::string toString(const FontWeight &fontWeight)
{
  return std::to_string((int)fontWeight);
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, FontStyle &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "normal") {
      result = FontStyle::Normal;
    } else if (string == "italic") {
      result = FontStyle::Italic;
    } else if (string == "oblique") {
      result = FontStyle::Oblique;
    } else {
      LOG(ERROR) << "Unsupported FontStyle value: " << string;
      react_native_expect(false);
      // sane default for prod
      result = FontStyle::Normal;
    }
    return;
  }

  LOG(ERROR) << "Unsupported FontStyle type";
  react_native_expect(false);
  // sane default for prod
  result = FontStyle::Normal;
}

inline std::string toString(const FontStyle &fontStyle)
{
  switch (fontStyle) {
    case FontStyle::Normal:
      return "normal";
    case FontStyle::Italic:
      return "italic";
    case FontStyle::Oblique:
      return "oblique";
  }

  LOG(ERROR) << "Unsupported FontStyle value";
  react_native_expect(false);
  // sane default for prod
  return "normal";
}

inline std::optional<FontVariant> fontVariantFromCSSFontVariant(CSSFontVariant cssVariant)
{
  switch (cssVariant) {
    case CSSFontVariant::SmallCaps:
      return FontVariant::SmallCaps;
    case CSSFontVariant::OldstyleNums:
      return FontVariant::OldstyleNums;
    case CSSFontVariant::LiningNums:
      return FontVariant::LiningNums;
    case CSSFontVariant::TabularNums:
      return FontVariant::TabularNums;
    case CSSFontVariant::ProportionalNums:
      return FontVariant::ProportionalNums;
    case CSSFontVariant::StylisticOne:
      return FontVariant::StylisticOne;
    case CSSFontVariant::StylisticTwo:
      return FontVariant::StylisticTwo;
    case CSSFontVariant::StylisticThree:
      return FontVariant::StylisticThree;
    case CSSFontVariant::StylisticFour:
      return FontVariant::StylisticFour;
    case CSSFontVariant::StylisticFive:
      return FontVariant::StylisticFive;
    case CSSFontVariant::StylisticSix:
      return FontVariant::StylisticSix;
    case CSSFontVariant::StylisticSeven:
      return FontVariant::StylisticSeven;
    case CSSFontVariant::StylisticEight:
      return FontVariant::StylisticEight;
    case CSSFontVariant::StylisticNine:
      return FontVariant::StylisticNine;
    case CSSFontVariant::StylisticTen:
      return FontVariant::StylisticTen;
    case CSSFontVariant::StylisticEleven:
      return FontVariant::StylisticEleven;
    case CSSFontVariant::StylisticTwelve:
      return FontVariant::StylisticTwelve;
    case CSSFontVariant::StylisticThirteen:
      return FontVariant::StylisticThirteen;
    case CSSFontVariant::StylisticFourteen:
      return FontVariant::StylisticFourteen;
    case CSSFontVariant::StylisticFifteen:
      return FontVariant::StylisticFifteen;
    case CSSFontVariant::StylisticSixteen:
      return FontVariant::StylisticSixteen;
    case CSSFontVariant::StylisticSeventeen:
      return FontVariant::StylisticSeventeen;
    case CSSFontVariant::StylisticEighteen:
      return FontVariant::StylisticEighteen;
    case CSSFontVariant::StylisticNineteen:
      return FontVariant::StylisticNineteen;
    case CSSFontVariant::StylisticTwenty:
      return FontVariant::StylisticTwenty;
    case CSSFontVariant::CommonLigatures:
      return FontVariant::CommonLigatures;
    case CSSFontVariant::NoCommonLigatures:
      return FontVariant::NoCommonLigatures;
    case CSSFontVariant::DiscretionaryLigatures:
      return FontVariant::DiscretionaryLigatures;
    case CSSFontVariant::NoDiscretionaryLigatures:
      return FontVariant::NoDiscretionaryLigatures;
    case CSSFontVariant::HistoricalLigatures:
      return FontVariant::HistoricalLigatures;
    case CSSFontVariant::NoHistoricalLigatures:
      return FontVariant::NoHistoricalLigatures;
    case CSSFontVariant::Contextual:
      return FontVariant::Contextual;
    case CSSFontVariant::NoContextual:
      return FontVariant::NoContextual;
  }
}

inline void
parseProcessedFontVariant(const PropsParserContext & /*context*/, const RawValue &value, FontVariant &result)
{
  result = FontVariant::Default;
  react_native_expect(value.hasType<std::vector<std::string>>());
  if (value.hasType<std::vector<std::string>>()) {
    auto items = std::vector<std::string>{value};
    for (const auto &item : items) {
      if (item == "small-caps") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::SmallCaps);
      } else if (item == "oldstyle-nums") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::OldstyleNums);
      } else if (item == "lining-nums") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::LiningNums);
      } else if (item == "tabular-nums") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::TabularNums);
      } else if (item == "proportional-nums") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::ProportionalNums);
      } else if (item == "stylistic-one") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticOne);
      } else if (item == "stylistic-two") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticTwo);
      } else if (item == "stylistic-three") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticThree);
      } else if (item == "stylistic-four") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticFour);
      } else if (item == "stylistic-five") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticFive);
      } else if (item == "stylistic-six") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticSix);
      } else if (item == "stylistic-seven") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticSeven);
      } else if (item == "stylistic-eight") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticEight);
      } else if (item == "stylistic-nine") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticNine);
      } else if (item == "stylistic-ten") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticTen);
      } else if (item == "stylistic-eleven") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticEleven);
      } else if (item == "stylistic-twelve") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticTwelve);
      } else if (item == "stylistic-thirteen") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticThirteen);
      } else if (item == "stylistic-fourteen") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticFourteen);
      } else if (item == "stylistic-fifteen") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticFifteen);
      } else if (item == "stylistic-sixteen") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticSixteen);
      } else if (item == "stylistic-seventeen") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticSeventeen);
      } else if (item == "stylistic-eighteen") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticEighteen);
      } else if (item == "stylistic-nineteen") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticNineteen);
      } else if (item == "stylistic-twenty") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::StylisticTwenty);
      } else if (item == "common-ligatures") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::CommonLigatures);
      } else if (item == "no-common-ligatures") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::NoCommonLigatures);
      } else if (item == "discretionary-ligatures") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::DiscretionaryLigatures);
      } else if (item == "no-discretionary-ligatures") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::NoDiscretionaryLigatures);
      } else if (item == "historical-ligatures") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::HistoricalLigatures);
      } else if (item == "no-historical-ligatures") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::NoHistoricalLigatures);
      } else if (item == "contextual") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::Contextual);
      } else if (item == "no-contextual") {
        result = (FontVariant)((int64_t)result | (int64_t)FontVariant::NoContextual);
      } else {
        LOG(ERROR) << "Unsupported FontVariant value: " << item;
      }
    }
  } else {
    LOG(ERROR) << "Unsupported FontVariant type";
  }
}

inline void parseUnprocessedFontVariantString(const std::string &value, FontVariant &result)
{
  auto fontVariantList = parseCSSProperty<CSSFontVariantList>(value);
  if (!std::holds_alternative<CSSFontVariantList>(fontVariantList)) {
    result = FontVariant::Default;
    return;
  }

  result = FontVariant::Default;
  for (const auto &cssVariant : std::get<CSSFontVariantList>(fontVariantList)) {
    if (auto fv = fontVariantFromCSSFontVariant(cssVariant)) {
      result = (FontVariant)((int64_t)result | (int64_t)*fv);
    }
  }
}

inline void parseUnprocessedFontVariant(const PropsParserContext &context, const RawValue &value, FontVariant &result)
{
  if (value.hasType<std::string>()) {
    parseUnprocessedFontVariantString((std::string)value, result);
  } else {
    parseProcessedFontVariant(context, value, result);
  }
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, FontVariant &result)
{
  if (ReactNativeFeatureFlags_DO_NOT_USE::enableNativeCSSParsing()) {
    parseUnprocessedFontVariant(context, value, result);
  } else {
    parseProcessedFontVariant(context, value, result);
  }
}

inline std::string toString(const FontVariant &fontVariant)
{
  auto result = std::string{};
  auto separator = std::string{", "};
  if (((int64_t)fontVariant & (int64_t)FontVariant::SmallCaps) != 0) {
    result += "small-caps" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::OldstyleNums) != 0) {
    result += "oldstyle-nums" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::LiningNums) != 0) {
    result += "lining-nums" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::TabularNums) != 0) {
    result += "tabular-nums" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::ProportionalNums) != 0) {
    result += "proportional-nums" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticOne) != 0) {
    result += "stylistic-one" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticTwo) != 0) {
    result += "stylistic-two" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticThree) != 0) {
    result += "stylistic-three" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticFour) != 0) {
    result += "stylistic-four" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticFive) != 0) {
    result += "stylistic-five" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticSix) != 0) {
    result += "stylistic-six" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticSeven) != 0) {
    result += "stylistic-seven" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticEight) != 0) {
    result += "stylistic-eight" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticNine) != 0) {
    result += "stylistic-nine" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticTen) != 0) {
    result += "stylistic-ten" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticEleven) != 0) {
    result += "stylistic-eleven" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticTwelve) != 0) {
    result += "stylistic-twelve" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticThirteen) != 0) {
    result += "stylistic-thirteen" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticFourteen) != 0) {
    result += "stylistic-fourteen" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticFifteen) != 0) {
    result += "stylistic-fifteen" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticSixteen) != 0) {
    result += "stylistic-sixteen" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticSeventeen) != 0) {
    result += "stylistic-seventeen" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticEighteen) != 0) {
    result += "stylistic-eighteen" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticNineteen) != 0) {
    result += "stylistic-nineteen" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::StylisticTwenty) != 0) {
    result += "stylistic-twenty" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::CommonLigatures) != 0) {
    result += "common-ligatures" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::NoCommonLigatures) != 0) {
    result += "no-common-ligatures" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::DiscretionaryLigatures) != 0) {
    result += "discretionary-ligatures" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::NoDiscretionaryLigatures) != 0) {
    result += "no-discretionary-ligatures" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::HistoricalLigatures) != 0) {
    result += "historical-ligatures" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::NoHistoricalLigatures) != 0) {
    result += "no-historical-ligatures" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::Contextual) != 0) {
    result += "contextual" + separator;
  }
  if (((int64_t)fontVariant & (int64_t)FontVariant::NoContextual) != 0) {
    result += "no-contextual" + separator;
  }

  if (!result.empty()) {
    result.erase(result.length() - separator.length());
  }

  return result;
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, TextTransform &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "none") {
      result = TextTransform::None;
    } else if (string == "uppercase") {
      result = TextTransform::Uppercase;
    } else if (string == "lowercase") {
      result = TextTransform::Lowercase;
    } else if (string == "capitalize") {
      result = TextTransform::Capitalize;
    } else if (string == "unset") {
      result = TextTransform::Unset;
    } else {
      LOG(ERROR) << "Unsupported TextTransform value: " << string;
      react_native_expect(false);
      // sane default for prod
      result = TextTransform::None;
    }
    return;
  }

  LOG(ERROR) << "Unsupported TextTransform type";
  react_native_expect(false);
  // sane default for prod
  result = TextTransform::None;
}

inline std::string toString(const TextTransform &textTransform)
{
  switch (textTransform) {
    case TextTransform::None:
      return "none";
    case TextTransform::Uppercase:
      return "uppercase";
    case TextTransform::Lowercase:
      return "lowercase";
    case TextTransform::Capitalize:
      return "capitalize";
    case TextTransform::Unset:
      return "unset";
  }

  LOG(ERROR) << "Unsupported TextTransform value";
  react_native_expect(false);
  // sane default for prod
  return "none";
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, TextAlignment &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "auto") {
      result = TextAlignment::Natural;
    } else if (string == "start") {
      result = TextAlignment::Start;
    } else if (string == "end") {
      result = TextAlignment::End;
    } else if (string == "left") {
      result = TextAlignment::Left;
    } else if (string == "center") {
      result = TextAlignment::Center;
    } else if (string == "right") {
      result = TextAlignment::Right;
    } else if (string == "justify") {
      result = TextAlignment::Justified;
    } else {
      LOG(ERROR) << "Unsupported TextAlignment value: " << string;
      // sane default for prod
      result = TextAlignment::Natural;
    }
    return;
  }

  LOG(ERROR) << "Unsupported TextAlignment type";
  // sane default for prod
  result = TextAlignment::Natural;
}

inline std::string toString(const TextAlignment &textAlignment)
{
  switch (textAlignment) {
    case TextAlignment::Natural:
      return "auto";
    case TextAlignment::Left:
      return "left";
    case TextAlignment::Center:
      return "center";
    case TextAlignment::Right:
      return "right";
    case TextAlignment::Justified:
      return "justified";
    case TextAlignment::Start:
      return "start";
    case TextAlignment::End:
      return "end";
  }

  LOG(ERROR) << "Unsupported TextAlignment value";
  // sane default for prod
  return "auto";
}

inline void fromRawValue(const PropsParserContext & /*context*/, const RawValue &value, TextAlignmentVertical &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "auto") {
      result = TextAlignmentVertical::Auto;
    } else if (string == "top") {
      result = TextAlignmentVertical::Top;
    } else if (string == "bottom") {
      result = TextAlignmentVertical::Bottom;
    } else if (string == "center") {
      result = TextAlignmentVertical::Center;
    } else {
      LOG(ERROR) << "Unsupported TextAlignment value: " << string;
      react_native_expect(false);
      // sane default for prod
      result = TextAlignmentVertical::Auto;
    }
    return;
  }

  LOG(ERROR) << "Unsupported TextAlignmentVertical type";
  // sane default for prod
  result = TextAlignmentVertical::Auto;
}

inline std::string toString(const TextAlignmentVertical &textAlignment)
{
  switch (textAlignment) {
    case TextAlignmentVertical::Auto:
      return "auto";
    case TextAlignmentVertical::Top:
      return "top";
    case TextAlignmentVertical::Bottom:
      return "bottom";
    case TextAlignmentVertical::Center:
      return "center";
  }

  LOG(ERROR) << "Unsupported TextAlignmentVertical value";
  // sane default for prod
  return "auto";
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, WritingDirection &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "natural" || string == "auto") {
      result = WritingDirection::Natural;
    } else if (string == "ltr") {
      result = WritingDirection::LeftToRight;
    } else if (string == "rtl") {
      result = WritingDirection::RightToLeft;
    } else {
      LOG(ERROR) << "Unsupported WritingDirection value: " << string;
      react_native_expect(false);
      // sane default for prod
      result = WritingDirection::Natural;
    }
    return;
  }

  LOG(ERROR) << "Unsupported WritingDirection type";
  // sane default for prod
  result = WritingDirection::Natural;
}

inline std::string toString(const WritingDirection &writingDirection)
{
  switch (writingDirection) {
    case WritingDirection::Natural:
      return "auto";
    case WritingDirection::LeftToRight:
      return "ltr";
    case WritingDirection::RightToLeft:
      return "rtl";
  }

  LOG(ERROR) << "Unsupported WritingDirection value";
  // sane default for prod
  return "auto";
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, LineBreakStrategy &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "none") {
      result = LineBreakStrategy::None;
    } else if (string == "push-out") {
      result = LineBreakStrategy::PushOut;
    } else if (string == "hangul-word") {
      result = LineBreakStrategy::HangulWordPriority;
    } else if (string == "standard") {
      result = LineBreakStrategy::Standard;
    } else {
      LOG(ERROR) << "Unsupported LineBreakStrategy value: " << string;
      react_native_expect(false);
      // sane default for prod
      result = LineBreakStrategy::None;
    }
    return;
  }

  LOG(ERROR) << "Unsupported LineBreakStrategy type";
  // sane default for prod
  result = LineBreakStrategy::None;
}

inline std::string toString(const LineBreakStrategy &lineBreakStrategy)
{
  switch (lineBreakStrategy) {
    case LineBreakStrategy::None:
      return "none";
    case LineBreakStrategy::PushOut:
      return "push-out";
    case LineBreakStrategy::HangulWordPriority:
      return "hangul-word";
    case LineBreakStrategy::Standard:
      return "standard";
  }

  LOG(ERROR) << "Unsupported LineBreakStrategy value";
  // sane default for prod
  return "none";
}

inline void fromRawValue(const PropsParserContext & /*context*/, const RawValue &value, LineBreakMode &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "wordWrapping") {
      result = LineBreakMode::Word;
    } else if (string == "char") {
      result = LineBreakMode::Char;
    } else if (string == "clip") {
      result = LineBreakMode::Clip;
    } else if (string == "head") {
      result = LineBreakMode::Head;
    } else if (string == "middle") {
      result = LineBreakMode::Middle;
    } else if (string == "tail") {
      result = LineBreakMode::Tail;
    } else {
      LOG(ERROR) << "Unsupported LineBreakStrategy value: " << string;
      react_native_expect(false);
      // sane default for prod
      result = LineBreakMode::Word;
    }
    return;
  }

  LOG(ERROR) << "Unsupported LineBreakStrategy type";
  // sane default for prod
  result = LineBreakMode::Word;
}

inline std::string toString(const LineBreakMode &lineBreakMode)
{
  switch (lineBreakMode) {
    case LineBreakMode::Word:
      return "wordWrapping";
    case LineBreakMode::Char:
      return "char";
    case LineBreakMode::Clip:
      return "clip";
    case LineBreakMode::Head:
      return "head";
    case LineBreakMode::Middle:
      return "middle";
    case LineBreakMode::Tail:
      return "tail";
  }

  LOG(ERROR) << "Unsupported LineBreakStrategy value";
  // sane default for prod
  return "wordWrapping";
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, TextDecorationLineType &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "none") {
      result = TextDecorationLineType::None;
    } else if (string == "underline") {
      result = TextDecorationLineType::Underline;
    } else if (string == "strikethrough" || string == "line-through") {
      // TODO: remove "line-through" after deprecation
      result = TextDecorationLineType::Strikethrough;
    } else if (string == "underline-strikethrough" || string == "underline line-through") {
      // TODO: remove "underline line-through" after "line-through" deprecation
      result = TextDecorationLineType::UnderlineStrikethrough;
    } else {
      LOG(ERROR) << "Unsupported TextDecorationLineType value: " << string;
      react_native_expect(false);
      // sane default for prod
      result = TextDecorationLineType::None;
    }
    return;
  }

  LOG(ERROR) << "Unsupported TextDecorationLineType type";
  // sane default for prod
  result = TextDecorationLineType::None;
}

inline std::string toString(const TextDecorationLineType &textDecorationLineType)
{
  switch (textDecorationLineType) {
    case TextDecorationLineType::None:
      return "none";
    case TextDecorationLineType::Underline:
      return "underline";
    case TextDecorationLineType::Strikethrough:
      return "strikethrough";
    case TextDecorationLineType::UnderlineStrikethrough:
      return "underline-strikethrough";
  }

  LOG(ERROR) << "Unsupported TextDecorationLineType value";
  react_native_expect(false);
  // sane default for prod
  return "none";
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, TextDecorationStyle &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "solid") {
      result = TextDecorationStyle::Solid;
    } else if (string == "double") {
      result = TextDecorationStyle::Double;
    } else if (string == "dotted") {
      result = TextDecorationStyle::Dotted;
    } else if (string == "dashed") {
      result = TextDecorationStyle::Dashed;
    } else if (string == "wavy") {
      result = TextDecorationStyle::Wavy;
    } else {
      LOG(ERROR) << "Unsupported TextDecorationStyle value: " << string;
      react_native_expect(false);
      // sane default for prod
      result = TextDecorationStyle::Solid;
    }
    return;
  }

  LOG(ERROR) << "Unsupported TextDecorationStyle type";
  // sane default for prod
  result = TextDecorationStyle::Solid;
}

inline std::string toString(const TextDecorationStyle &textDecorationStyle)
{
  switch (textDecorationStyle) {
    case TextDecorationStyle::Solid:
      return "solid";
    case TextDecorationStyle::Double:
      return "double";
    case TextDecorationStyle::Dotted:
      return "dotted";
    case TextDecorationStyle::Dashed:
      return "dashed";
    case TextDecorationStyle::Wavy:
      return "wavy";
  }

  LOG(ERROR) << "Unsupported TextDecorationStyle value";
  react_native_expect(false);
  // sane default for prod
  return "solid";
}

inline std::string toString(const HyphenationFrequency &hyphenationFrequency)
{
  switch (hyphenationFrequency) {
    case HyphenationFrequency::None:
      return "none";
    case HyphenationFrequency::Normal:
      return "normal";
    case HyphenationFrequency::Full:
      return "full";
  }

  LOG(ERROR) << "Unsupported HyphenationFrequency value";
  react_native_expect(false);
  return "none";
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, HyphenationFrequency &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "none") {
      result = HyphenationFrequency::None;
    } else if (string == "normal") {
      result = HyphenationFrequency::Normal;
    } else if (string == "full") {
      result = HyphenationFrequency::Full;
    } else {
      // sane default
      LOG(ERROR) << "Unsupported HyphenationFrequency value: " << string;
      react_native_expect(false);
      result = HyphenationFrequency::None;
    }
    return;
  }

  LOG(ERROR) << "Unsupported HyphenationFrequency type";
  react_native_expect(false);
  result = HyphenationFrequency::None;
}

inline std::string toString(const LineBreak &lineBreak)
{
  switch (lineBreak) {
    case LineBreak::Auto:
      return "auto";
    case LineBreak::Loose:
      return "loose";
    case LineBreak::Normal:
      return "normal";
    case LineBreak::Strict:
      return "strict";
  }

  LOG(ERROR) << "Unsupported LineBreak value";
  react_native_expect(false);
  return "auto";
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, LineBreak &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "auto") {
      result = LineBreak::Auto;
    } else if (string == "loose") {
      result = LineBreak::Loose;
    } else if (string == "normal") {
      result = LineBreak::Normal;
    } else if (string == "strict") {
      result = LineBreak::Strict;
    } else {
      // sane default
      LOG(ERROR) << "Unsupported LineBreak value: " << string;
      react_native_expect(false);
      result = LineBreak::Auto;
    }
    return;
  }

  LOG(ERROR) << "Unsupported LineBreak type";
  react_native_expect(false);
  result = LineBreak::Auto;
}

inline std::string toString(const WordBreak &wordBreak)
{
  switch (wordBreak) {
    case WordBreak::Normal:
      return "normal";
    case WordBreak::AutoPhrase:
      return "auto-phrase";
  }

  LOG(ERROR) << "Unsupported WordBreak value";
  react_native_expect(false);
  return "normal";
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, WordBreak &result)
{
  react_native_expect(value.hasType<std::string>());
  if (value.hasType<std::string>()) {
    auto string = (std::string)value;
    if (string == "normal") {
      result = WordBreak::Normal;
    } else if (string == "auto-phrase") {
      result = WordBreak::AutoPhrase;
    } else {
      // sane default
      LOG(ERROR) << "Unsupported WordBreak value: " << string;
      react_native_expect(false);
      result = WordBreak::Normal;
    }
    return;
  }

  LOG(ERROR) << "Unsupported WordBreak type";
  react_native_expect(false);
  result = WordBreak::Normal;
}

inline ParagraphAttributes convertRawProp(
    const PropsParserContext &context,
    const RawProps &rawProps,
    const ParagraphAttributes &sourceParagraphAttributes,
    const ParagraphAttributes &defaultParagraphAttributes)
{
  auto paragraphAttributes = ParagraphAttributes{};

  paragraphAttributes.maximumNumberOfLines = convertRawProp(
      context,
      rawProps,
      "numberOfLines",
      sourceParagraphAttributes.maximumNumberOfLines,
      defaultParagraphAttributes.maximumNumberOfLines);
  paragraphAttributes.ellipsizeMode = convertRawProp(
      context,
      rawProps,
      "ellipsizeMode",
      sourceParagraphAttributes.ellipsizeMode,
      defaultParagraphAttributes.ellipsizeMode);
  paragraphAttributes.textBreakStrategy = convertRawProp(
      context,
      rawProps,
      "textBreakStrategy",
      sourceParagraphAttributes.textBreakStrategy,
      defaultParagraphAttributes.textBreakStrategy);
  paragraphAttributes.textWidthMode = convertRawProp(
      context,
      rawProps,
      "experimental_textWidthMode",
      sourceParagraphAttributes.textWidthMode,
      defaultParagraphAttributes.textWidthMode);
  paragraphAttributes.adjustsFontSizeToFit = convertRawProp(
      context,
      rawProps,
      "adjustsFontSizeToFit",
      sourceParagraphAttributes.adjustsFontSizeToFit,
      defaultParagraphAttributes.adjustsFontSizeToFit);
  paragraphAttributes.minimumFontScale = convertRawProp(
      context,
      rawProps,
      "minimumFontScale",
      sourceParagraphAttributes.minimumFontScale,
      defaultParagraphAttributes.minimumFontScale);
  paragraphAttributes.minimumFontSize = convertRawProp(
      context,
      rawProps,
      "minimumFontSize",
      sourceParagraphAttributes.minimumFontSize,
      defaultParagraphAttributes.minimumFontSize);
  paragraphAttributes.includeFontPadding = convertRawProp(
      context,
      rawProps,
      "includeFontPadding",
      sourceParagraphAttributes.includeFontPadding,
      defaultParagraphAttributes.includeFontPadding);
  paragraphAttributes.android_hyphenationFrequency = convertRawProp(
      context,
      rawProps,
      "android_hyphenationFrequency",
      sourceParagraphAttributes.android_hyphenationFrequency,
      defaultParagraphAttributes.android_hyphenationFrequency);
  paragraphAttributes.lineBreak = convertRawProp(
      context, rawProps, "lineBreak", sourceParagraphAttributes.lineBreak, defaultParagraphAttributes.lineBreak);
  paragraphAttributes.wordBreak = convertRawProp(
      context, rawProps, "wordBreak", sourceParagraphAttributes.wordBreak, defaultParagraphAttributes.wordBreak);
  paragraphAttributes.textAlignVertical = convertRawProp(
      context,
      rawProps,
      "textAlignVertical",
      sourceParagraphAttributes.textAlignVertical,
      defaultParagraphAttributes.textAlignVertical);

  return paragraphAttributes;
}

inline void fromRawValue(const PropsParserContext &context, const RawValue &value, AttributedString::Range &result)
{
  auto map = (std::unordered_map<std::string, int>)value;

  auto start = map.find("start");
  if (start != map.end()) {
    result.location = start->second;
  }
  auto end = map.find("end");
  if (end != map.end()) {
    result.length = start->second - result.location;
  }
}

inline std::string toString(const AttributedString::Range &range)
{
  return "{location: " + std::to_string(range.location) + ", length: " + std::to_string(range.length) + "}";
}

#ifdef RN_SERIALIZABLE_STATE

// constants for AttributedString serialization
constexpr static MapBuffer::Key AS_KEY_HASH = 0;
constexpr static MapBuffer::Key AS_KEY_STRING = 1;
constexpr static MapBuffer::Key AS_KEY_FRAGMENTS = 2;
constexpr static MapBuffer::Key AS_KEY_CACHE_ID = 3;
constexpr static MapBuffer::Key AS_KEY_BASE_ATTRIBUTES = 4;

// constants for Fragment serialization
constexpr static MapBuffer::Key FR_KEY_STRING = 0;
constexpr static MapBuffer::Key FR_KEY_REACT_TAG = 1;
constexpr static MapBuffer::Key FR_KEY_IS_ATTACHMENT = 2;
constexpr static MapBuffer::Key FR_KEY_WIDTH = 3;
constexpr static MapBuffer::Key FR_KEY_HEIGHT = 4;
constexpr static MapBuffer::Key FR_KEY_TEXT_ATTRIBUTES = 5;

// constants for Text Attributes serialization
constexpr static MapBuffer::Key TA_KEY_FOREGROUND_COLOR = 0;
constexpr static MapBuffer::Key TA_KEY_BACKGROUND_COLOR = 1;
constexpr static MapBuffer::Key TA_KEY_OPACITY = 2;
constexpr static MapBuffer::Key TA_KEY_FONT_FAMILY = 3;
constexpr static MapBuffer::Key TA_KEY_FONT_SIZE = 4;
constexpr static MapBuffer::Key TA_KEY_FONT_SIZE_MULTIPLIER = 5;
constexpr static MapBuffer::Key TA_KEY_FONT_WEIGHT = 6;
constexpr static MapBuffer::Key TA_KEY_FONT_STYLE = 7;
constexpr static MapBuffer::Key TA_KEY_FONT_VARIANT = 8;
constexpr static MapBuffer::Key TA_KEY_ALLOW_FONT_SCALING = 9;
constexpr static MapBuffer::Key TA_KEY_LETTER_SPACING = 10;
constexpr static MapBuffer::Key TA_KEY_LINE_HEIGHT = 11;
constexpr static MapBuffer::Key TA_KEY_ALIGNMENT = 12;
constexpr static MapBuffer::Key TA_KEY_BEST_WRITING_DIRECTION = 13;
constexpr static MapBuffer::Key TA_KEY_TEXT_DECORATION_COLOR = 14;
constexpr static MapBuffer::Key TA_KEY_TEXT_DECORATION_LINE = 15;
constexpr static MapBuffer::Key TA_KEY_TEXT_DECORATION_STYLE = 16;
constexpr static MapBuffer::Key TA_KEY_TEXT_SHADOW_RADIUS = 18;
constexpr static MapBuffer::Key TA_KEY_TEXT_SHADOW_COLOR = 19;
constexpr static MapBuffer::Key TA_KEY_TEXT_SHADOW_OFFSET_DX = 20;
constexpr static MapBuffer::Key TA_KEY_TEXT_SHADOW_OFFSET_DY = 21;
constexpr static MapBuffer::Key TA_KEY_IS_HIGHLIGHTED = 22;
constexpr static MapBuffer::Key TA_KEY_LAYOUT_DIRECTION = 23;
constexpr static MapBuffer::Key TA_KEY_ACCESSIBILITY_ROLE = 24;
constexpr static MapBuffer::Key TA_KEY_LINE_BREAK_STRATEGY = 25;
constexpr static MapBuffer::Key TA_KEY_ROLE = 26;
constexpr static MapBuffer::Key TA_KEY_TEXT_TRANSFORM = 27;
constexpr static MapBuffer::Key TA_KEY_ALIGNMENT_VERTICAL = 28;
constexpr static MapBuffer::Key TA_KEY_MAX_FONT_SIZE_MULTIPLIER = 29;
constexpr static MapBuffer::Key TA_KEY_TEXT_EFFECTS = 30;
constexpr static MapBuffer::Key TA_KEY_FONT_VARIATION_SETTINGS = 31;

// Keys within each text effect entry MapBuffer
constexpr static MapBuffer::Key TE_KEY_NAME = 0;
constexpr static MapBuffer::Key TE_KEY_PROPS = 1;

// constants for ParagraphAttributes serialization
constexpr static MapBuffer::Key PA_KEY_MAX_NUMBER_OF_LINES = 0;
constexpr static MapBuffer::Key PA_KEY_ELLIPSIZE_MODE = 1;
constexpr static MapBuffer::Key PA_KEY_TEXT_BREAK_STRATEGY = 2;
constexpr static MapBuffer::Key PA_KEY_ADJUST_FONT_SIZE_TO_FIT = 3;
constexpr static MapBuffer::Key PA_KEY_INCLUDE_FONT_PADDING = 4;
constexpr static MapBuffer::Key PA_KEY_HYPHENATION_FREQUENCY = 5;
constexpr static MapBuffer::Key PA_KEY_MINIMUM_FONT_SIZE = 6;
constexpr static MapBuffer::Key PA_KEY_TEXT_ALIGN_VERTICAL = 8;
constexpr static MapBuffer::Key PA_KEY_TEXT_WIDTH_MODE = 9;
constexpr static MapBuffer::Key PA_KEY_MINIMUM_FONT_SCALE = 10;
constexpr static MapBuffer::Key PA_KEY_LINE_BREAK = 11;
constexpr static MapBuffer::Key PA_KEY_WORD_BREAK = 12;

inline MapBuffer toMapBuffer(const ParagraphAttributes &paragraphAttributes)
{
  auto builder = MapBufferBuilder();
  builder.putInt(PA_KEY_MAX_NUMBER_OF_LINES, paragraphAttributes.maximumNumberOfLines);
  builder.putString(PA_KEY_ELLIPSIZE_MODE, toString(paragraphAttributes.ellipsizeMode));
  builder.putString(PA_KEY_TEXT_BREAK_STRATEGY, toString(paragraphAttributes.textBreakStrategy));
  builder.putString(PA_KEY_TEXT_WIDTH_MODE, toString(paragraphAttributes.textWidthMode));
  builder.putBool(PA_KEY_ADJUST_FONT_SIZE_TO_FIT, paragraphAttributes.adjustsFontSizeToFit);
  builder.putBool(PA_KEY_INCLUDE_FONT_PADDING, paragraphAttributes.includeFontPadding);
  builder.putString(PA_KEY_HYPHENATION_FREQUENCY, toString(paragraphAttributes.android_hyphenationFrequency));
  builder.putString(PA_KEY_LINE_BREAK, toString(paragraphAttributes.lineBreak));
  builder.putString(PA_KEY_WORD_BREAK, toString(paragraphAttributes.wordBreak));
  if (paragraphAttributes.textAlignVertical.has_value()) {
    builder.putString(PA_KEY_TEXT_ALIGN_VERTICAL, toString(*paragraphAttributes.textAlignVertical));
  }
  builder.putDouble(PA_KEY_MINIMUM_FONT_SIZE, paragraphAttributes.minimumFontSize);
  builder.putDouble(PA_KEY_MINIMUM_FONT_SCALE, paragraphAttributes.minimumFontScale);

  return builder.build();
}

inline MapBuffer toMapBuffer(const FontVariant &fontVariant)
{
  auto builder = MapBufferBuilder();
  int index = 0;
  if ((int64_t)fontVariant & (int64_t)FontVariant::SmallCaps) {
    builder.putString(index++, "small-caps");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::OldstyleNums) {
    builder.putString(index++, "oldstyle-nums");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::LiningNums) {
    builder.putString(index++, "lining-nums");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::TabularNums) {
    builder.putString(index++, "tabular-nums");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::ProportionalNums) {
    builder.putString(index++, "proportional-nums");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticOne) {
    builder.putString(index++, "stylistic-one");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticTwo) {
    builder.putString(index++, "stylistic-two");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticThree) {
    builder.putString(index++, "stylistic-three");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticFour) {
    builder.putString(index++, "stylistic-four");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticFive) {
    builder.putString(index++, "stylistic-five");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticSix) {
    builder.putString(index++, "stylistic-six");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticSeven) {
    builder.putString(index++, "stylistic-seven");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticEight) {
    builder.putString(index++, "stylistic-eight");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticNine) {
    builder.putString(index++, "stylistic-nine");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticTen) {
    builder.putString(index++, "stylistic-ten");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticEleven) {
    builder.putString(index++, "stylistic-eleven");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticTwelve) {
    builder.putString(index++, "stylistic-twelve");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticThirteen) {
    builder.putString(index++, "stylistic-thirteen");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticFourteen) {
    builder.putString(index++, "stylistic-fourteen");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticFifteen) {
    builder.putString(index++, "stylistic-fifteen");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticSixteen) {
    builder.putString(index++, "stylistic-sixteen");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticSeventeen) {
    builder.putString(index++, "stylistic-seventeen");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticEighteen) {
    builder.putString(index++, "stylistic-eighteen");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticNineteen) {
    builder.putString(index++, "stylistic-nineteen");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::StylisticTwenty) {
    builder.putString(index++, "stylistic-twenty");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::CommonLigatures) {
    builder.putString(index++, "common-ligatures");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::NoCommonLigatures) {
    builder.putString(index++, "no-common-ligatures");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::DiscretionaryLigatures) {
    builder.putString(index++, "discretionary-ligatures");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::NoDiscretionaryLigatures) {
    builder.putString(index++, "no-discretionary-ligatures");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::HistoricalLigatures) {
    builder.putString(index++, "historical-ligatures");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::NoHistoricalLigatures) {
    builder.putString(index++, "no-historical-ligatures");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::Contextual) {
    builder.putString(index++, "contextual");
  }
  if ((int64_t)fontVariant & (int64_t)FontVariant::NoContextual) {
    builder.putString(index++, "no-contextual");
  }

  return builder.build();
}

inline MapBuffer toMapBuffer(const TextAttributes &textAttributes)
{
  auto builder = MapBufferBuilder();
  if (textAttributes.foregroundColor) {
    builder.putInt(TA_KEY_FOREGROUND_COLOR, toAndroidRepr(textAttributes.foregroundColor));
  }
  if (textAttributes.backgroundColor) {
    builder.putInt(TA_KEY_BACKGROUND_COLOR, toAndroidRepr(textAttributes.backgroundColor));
  }
  if (!std::isnan(textAttributes.opacity)) {
    builder.putDouble(TA_KEY_OPACITY, textAttributes.opacity);
  }
  if (!textAttributes.fontFamily.empty()) {
    builder.putString(TA_KEY_FONT_FAMILY, textAttributes.fontFamily);
  }
  if (!std::isnan(textAttributes.fontSize)) {
    builder.putDouble(TA_KEY_FONT_SIZE, textAttributes.fontSize);
  }
  if (!std::isnan(textAttributes.fontSizeMultiplier)) {
    builder.putDouble(TA_KEY_FONT_SIZE_MULTIPLIER, textAttributes.fontSizeMultiplier);
  }
  if (textAttributes.fontWeight.has_value()) {
    builder.putString(TA_KEY_FONT_WEIGHT, toString(*textAttributes.fontWeight));
  }
  if (textAttributes.fontStyle.has_value()) {
    builder.putString(TA_KEY_FONT_STYLE, toString(*textAttributes.fontStyle));
  }
  if (textAttributes.fontVariant.has_value()) {
    auto fontVariantMap = toMapBuffer(*textAttributes.fontVariant);
    builder.putMapBuffer(TA_KEY_FONT_VARIANT, fontVariantMap);
  }
  if (textAttributes.fontVariationSettings.has_value()) {
    builder.putString(TA_KEY_FONT_VARIATION_SETTINGS, *textAttributes.fontVariationSettings);
  }
  if (textAttributes.allowFontScaling.has_value()) {
    builder.putBool(TA_KEY_ALLOW_FONT_SCALING, *textAttributes.allowFontScaling);
  }
  if (!std::isnan(textAttributes.maxFontSizeMultiplier)) {
    builder.putDouble(TA_KEY_MAX_FONT_SIZE_MULTIPLIER, textAttributes.maxFontSizeMultiplier);
  }
  if (!std::isnan(textAttributes.letterSpacing)) {
    builder.putDouble(TA_KEY_LETTER_SPACING, textAttributes.letterSpacing);
  }
  if (!std::isnan(textAttributes.lineHeight)) {
    builder.putDouble(TA_KEY_LINE_HEIGHT, textAttributes.lineHeight);
  }
  if (textAttributes.alignment.has_value()) {
    builder.putString(TA_KEY_ALIGNMENT, toString(*textAttributes.alignment));
  }
  if (textAttributes.baseWritingDirection.has_value()) {
    builder.putString(TA_KEY_BEST_WRITING_DIRECTION, toString(*textAttributes.baseWritingDirection));
  }
  if (textAttributes.lineBreakStrategy.has_value()) {
    builder.putString(TA_KEY_LINE_BREAK_STRATEGY, toString(*textAttributes.lineBreakStrategy));
  }
  if (textAttributes.textTransform.has_value()) {
    builder.putString(TA_KEY_TEXT_TRANSFORM, toString(*textAttributes.textTransform));
  }

  // Decoration
  if (textAttributes.textDecorationColor) {
    builder.putInt(TA_KEY_TEXT_DECORATION_COLOR, toAndroidRepr(textAttributes.textDecorationColor));
  }
  if (textAttributes.textDecorationLineType.has_value()) {
    builder.putString(TA_KEY_TEXT_DECORATION_LINE, toString(*textAttributes.textDecorationLineType));
  }
  if (textAttributes.textDecorationStyle.has_value()) {
    builder.putString(TA_KEY_TEXT_DECORATION_STYLE, toString(*textAttributes.textDecorationStyle));
  }

  // Shadow
  if (!std::isnan(textAttributes.textShadowRadius)) {
    builder.putDouble(TA_KEY_TEXT_SHADOW_RADIUS, textAttributes.textShadowRadius);
  }
  if (textAttributes.textShadowColor) {
    builder.putInt(TA_KEY_TEXT_SHADOW_COLOR, toAndroidRepr(textAttributes.textShadowColor));
  }
  if (textAttributes.textShadowOffset) {
    builder.putDouble(TA_KEY_TEXT_SHADOW_OFFSET_DX, textAttributes.textShadowOffset->width);
    builder.putDouble(TA_KEY_TEXT_SHADOW_OFFSET_DY, textAttributes.textShadowOffset->height);
  }
  // Special
  if (textAttributes.isHighlighted.has_value()) {
    builder.putBool(TA_KEY_IS_HIGHLIGHTED, *textAttributes.isHighlighted);
  }
  if (textAttributes.layoutDirection.has_value()) {
    builder.putString(TA_KEY_LAYOUT_DIRECTION, toString(*textAttributes.layoutDirection));
  }
  if (textAttributes.accessibilityRole.has_value()) {
    builder.putString(TA_KEY_ACCESSIBILITY_ROLE, toString(*textAttributes.accessibilityRole));
  }
  if (textAttributes.role.has_value()) {
    builder.putInt(TA_KEY_ROLE, static_cast<int32_t>(*textAttributes.role));
  }
  if (!textAttributes.textEffects.empty()) {
    auto effectsBuilder = MapBufferBuilder();
    for (size_t i = 0; i < textAttributes.textEffects.size(); i++) {
      auto effectBuilder = MapBufferBuilder();
      effectBuilder.putString(TE_KEY_NAME, textAttributes.textEffects[i].name);
      effectBuilder.putString(TE_KEY_PROPS, folly::toJson(textAttributes.textEffects[i].props));
      effectsBuilder.putMapBuffer(i, effectBuilder.build());
    }
    builder.putMapBuffer(TA_KEY_TEXT_EFFECTS, effectsBuilder.build());
  }
  return builder.build();
}

inline MapBuffer toMapBuffer(const AttributedString::Fragment &fragment)
{
  auto builder = MapBufferBuilder();

  builder.putString(FR_KEY_STRING, fragment.string);
  if (fragment.parentShadowView.componentHandle) {
    builder.putInt(FR_KEY_REACT_TAG, fragment.parentShadowView.tag);
  }
  if (fragment.isAttachment()) {
    builder.putBool(FR_KEY_IS_ATTACHMENT, true);
    builder.putDouble(FR_KEY_WIDTH, fragment.parentShadowView.layoutMetrics.frame.size.width);
    builder.putDouble(FR_KEY_HEIGHT, fragment.parentShadowView.layoutMetrics.frame.size.height);
  }
  auto textAttributesMap = toMapBuffer(fragment.textAttributes);
  builder.putMapBuffer(FR_KEY_TEXT_ATTRIBUTES, textAttributesMap);

  return builder.build();
}

inline MapBuffer toMapBuffer(const AttributedString &attributedString)
{
  auto fragmentsBuilder = MapBufferBuilder();

  int index = 0;
  for (const auto &fragment : attributedString.getFragments()) {
    fragmentsBuilder.putMapBuffer(index++, toMapBuffer(fragment));
  }

  auto builder = MapBufferBuilder();
  size_t hash = std::hash<facebook::react::AttributedString>{}(attributedString);
  // TODO: This truncates half the hash
  builder.putInt(AS_KEY_HASH, static_cast<int>(hash));
  builder.putString(AS_KEY_STRING, attributedString.getString());
  builder.putMapBuffer(AS_KEY_BASE_ATTRIBUTES, toMapBuffer(attributedString.getBaseTextAttributes()));
  auto fragmentsMap = fragmentsBuilder.build();
  builder.putMapBuffer(AS_KEY_FRAGMENTS, fragmentsMap);
  return builder.build();
}

#endif

} // namespace facebook::react
