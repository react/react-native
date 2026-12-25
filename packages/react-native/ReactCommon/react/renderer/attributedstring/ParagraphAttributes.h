/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <limits>

#include <React/Graphics.h>
#include <React/RendererCore.h>
#include <React/RendererDebug.h>
#include <React/Utils.h>
#include <react/renderer/attributedstring/primitives.h>

namespace facebook::react {

class ParagraphAttributes;

using SharedParagraphAttributes = std::shared_ptr<const ParagraphAttributes>;

/*
 * Represents all visual attributes of a paragraph of text.
 * Two data structures, ParagraphAttributes and AttributedText, should be
 * enough to define visual representation of a piece of text on the screen.
 */
class ParagraphAttributes : public DebugStringConvertible {
 public:
#pragma mark - Fields

  /*
   * Maximum number of lines which paragraph can take.
   * Zero value represents "no limit".
   */
  int maximumNumberOfLines{};

  /*
   * In case if a text cannot fit given boundaries, defines a place where
   * an ellipsize should be placed.
   */
  EllipsizeMode ellipsizeMode{};

  /*
   * (Android only) Break strategy for breaking paragraphs into lines.
   */
  TextBreakStrategy textBreakStrategy{TextBreakStrategy::HighQuality};

  TextWidthMode textWidthMode{TextWidthMode::Auto};

  /*
   * Enables font size adjustment to fit constrained boundaries.
   */
  bool adjustsFontSizeToFit{};

  /*
   * (Android only) Leaves enough room for ascenders and descenders instead of
   * using the font ascent and descent strictly.
   */
  bool includeFontPadding{true};

  /*
   * (Android only) Frequency of automatic hyphenation to use when determining
   * word breaks.
   */
  HyphenationFrequency android_hyphenationFrequency{};

  /*
   * Strictness of the line-breaking rules (CSS `line-break`).
   * Currently applied on Android only.
   */
  LineBreak lineBreak{};

  /*
   * Word-based line breaking (CSS `word-break`).
   * Currently applied on Android only.
   */
  WordBreak wordBreak{};

  /*
   * In case of font size adjustment enabled, defines the minimum font size.
   * Deprecated in favor of minimumFontScale.
   */
  Float minimumFontSize{std::numeric_limits<Float>::quiet_NaN()};

  /*
   * Specifies the smallest possible scale a font can reach when
   * adjustsFontSizeToFit is enabled. (values 0.01-1.0).
   */
  Float minimumFontScale{std::numeric_limits<Float>::quiet_NaN()};

  /*
   * The vertical alignment of the text, causing the glyphs to be vertically
   * aligned in its container.
   */
  std::optional<TextAlignmentVertical> textAlignVertical{};

  /*
   * The kinds of data (phone numbers, links, email addresses) to detect in the
   * text and make tappable.
   */
  std::optional<DataDetectorType> dataDetectorType{};

  bool operator==(const ParagraphAttributes &rhs) const;
  bool equalsForTextCache(const ParagraphAttributes &rhs) const;

#pragma mark - DebugStringConvertible

#if RN_DEBUG_STRING_CONVERTIBLE
  SharedDebugStringConvertibleList getDebugProps() const override;
#endif

 private:
  template <bool Exact>
  bool equals(const ParagraphAttributes &rhs) const;
};

namespace detail {

template <typename FloatProjection>
size_t hashParagraphAttributes(const ParagraphAttributes &attributes, FloatProjection projectFloat)
{
  return facebook::react::hash_combine(
      attributes.maximumNumberOfLines,
      attributes.ellipsizeMode,
      attributes.textBreakStrategy,
      attributes.textWidthMode,
      attributes.adjustsFontSizeToFit,
      projectFloat(attributes.minimumFontSize),
      attributes.includeFontPadding,
      attributes.android_hyphenationFrequency,
      attributes.lineBreak,
      attributes.wordBreak,
      projectFloat(attributes.minimumFontScale),
      attributes.textAlignVertical,
      attributes.dataDetectorType);
}

} // namespace detail
} // namespace facebook::react

namespace std {
template <>
struct hash<facebook::react::ParagraphAttributes> {
  size_t operator()(const facebook::react::ParagraphAttributes &attributes) const
  {
    return facebook::react::detail::hashParagraphAttributes(attributes, std::identity{});
  }
};
} // namespace std
