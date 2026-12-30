/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <cstdint>
#include <functional>
#include <limits>

namespace facebook::react {

// We explicitly use the smallest size for each enum type in TextAttributes to
// optimize memory used by each AttributedString fragment and text measurement
// cache key. Usually this is 1 byte but some types have larger enum values.
enum class FontStyle : uint8_t { Normal, Italic, Oblique };

enum class FontWeight : uint16_t {
  Weight100 = 100,
  UltraLight = 100,
  Weight200 = 200,
  Thin = 200,
  Weight300 = 300,
  Light = 300,
  Weight400 = 400,
  Regular = 400,
  Weight500 = 500,
  Medium = 500,
  Weight600 = 600,
  Semibold = 600,
  Demibold = 600,
  Weight700 = 700,
  Bold = 700,
  Weight800 = 800,
  Heavy = 800,
  Weight900 = 900,
  Black = 900
};

enum class FontVariant : int64_t {
  Default = 0,
  SmallCaps = 1 << 1,
  OldstyleNums = 1 << 2,
  LiningNums = 1 << 3,
  TabularNums = 1 << 4,
  ProportionalNums = 1 << 5,
  StylisticOne = 1 << 6,
  StylisticTwo = 1 << 7,
  StylisticThree = 1 << 8,
  StylisticFour = 1 << 9,
  StylisticFive = 1 << 10,
  StylisticSix = 1 << 11,
  StylisticSeven = 1 << 12,
  StylisticEight = 1 << 13,
  StylisticNine = 1 << 14,
  StylisticTen = 1 << 15,
  StylisticEleven = 1 << 16,
  StylisticTwelve = 1 << 17,
  StylisticThirteen = 1 << 18,
  StylisticFourteen = 1 << 19,
  StylisticFifteen = 1 << 20,
  StylisticSixteen = 1 << 21,
  StylisticSeventeen = 1 << 22,
  StylisticEighteen = 1 << 23,
  StylisticNineteen = 1 << 24,
  StylisticTwenty = 1 << 25,
  CommonLigatures = int64_t{1} << 26,
  NoCommonLigatures = int64_t{1} << 27,
  DiscretionaryLigatures = int64_t{1} << 28,
  NoDiscretionaryLigatures = int64_t{1} << 29,
  HistoricalLigatures = int64_t{1} << 30,
  NoHistoricalLigatures = int64_t{1} << 31,
  Contextual = int64_t{1} << 32,
  NoContextual = int64_t{1} << 33
};

enum class DynamicTypeRamp : uint8_t {
  Caption2,
  Caption1,
  Footnote,
  Subheadline,
  Callout,
  Body,
  Headline,
  Title3,
  Title2,
  Title1,
  LargeTitle
};

enum class EllipsizeMode {
  Clip, // Do not add ellipsize, simply clip.
  Head, // Truncate at head of line: "...wxyz".
  Tail, // Truncate at tail of line: "abcd...".
  Middle // Truncate middle of line: "ab...yz".
};

enum class TextBreakStrategy {
  Simple, // Simple strategy.
  HighQuality, // High-quality strategy, including hyphenation.
  Balanced // Balances line lengths.
};

enum class TextWidthMode {
  Auto,
  LongestLine,
};

enum class TextAlignment : uint8_t {
  Natural, // Indicates the default alignment for script.
  Left, // Visually left aligned.
  Center, // Visually centered.
  Right, // Visually right aligned.
  Justified, // Fully-justified. The last line in a paragraph is natural-aligned.
  Start, // Aligned to the start side of the paragraph direction.
  End // Aligned to the end side of the paragraph direction.
};

enum class TextAlignmentVertical {
  Auto,
  Top,
  Bottom,
  Center,
};

enum class WritingDirection : uint8_t {
  Natural, // Determines direction using the Unicode Bidi Algorithm rules P2 and
           // P3.
  LeftToRight, // Left to right writing direction.
  RightToLeft // Right to left writing direction.
};

enum class LineBreakStrategy : uint8_t {
  None, // Don't use any line break strategies
  PushOut, // Use the push out line break strategy.
  HangulWordPriority, // When specified, it prohibits breaking between Hangul
                      // characters.
  Standard // Use the same configuration of line break strategies that the
           // system uses for standard UI labels.
};

enum class LineBreakMode : uint8_t {
  Word, // Wrap at word boundaries, default
  Char, // Wrap at character boundaries
  Clip, // Simply clip
  Head, // Truncate at head of line: "...wxyz"
  Middle, // Truncate middle of line:  "ab...yz"
  Tail // Truncate at tail of line: "abcd..."
};

enum class TextDecorationLineType : uint8_t { None, Underline, Strikethrough, UnderlineStrikethrough };

enum class TextDecorationStyle : uint8_t { Solid, Double, Dotted, Dashed, Wavy };

enum class TextTransform : uint8_t {
  None,
  Uppercase,
  Lowercase,
  Capitalize,
  Unset,
};

enum class HyphenationFrequency {
  None, // No hyphenation.
  Normal, // Less frequent hyphenation.
  Full // Standard amount of hyphenation.
};

/*
 * Strictness of the line-breaking rules, as CSS `line-break`.
 * Currently applied on Android only.
 */
enum class LineBreak {
  Auto, // The platform's default rules.
  Loose, // The least restrictive rules.
  Normal, // The most common rules.
  Strict // The most restrictive rules.
};

/*
 * Word-based line breaking, as CSS `word-break`.
 * Currently applied on Android only.
 */
enum class WordBreak {
  Normal, // No word-based line breaking.
  AutoPhrase // Break Japanese text at phrase boundaries.
};

} // namespace facebook::react
