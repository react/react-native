/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>

#include <react/renderer/components/text/ParagraphProps.h>
#include <react/renderer/components/text/TextProps.h>
#include <react/test_utils/PropsIteratorSetterParity.h>

namespace facebook::react {

using folly::dynamic;

TEST(TextPropsIteratorSetterParityTest, setsAndClearsTextProps) {
  const auto parity = buildIteratorSetterParity<TextProps>(dynamic::object(
      "color", 0xFF00FF00)("fontFamily", "Menlo")("fontSize", 18)(
      "fontSizeMultiplier", 2)("fontWeight", "bold")("fontStyle", "italic")(
      "fontVariant", dynamic::array("small-caps"))(
      "fontVariationSettings", "'wght' 700")("allowFontScaling", false)(
      "maxFontSizeMultiplier", 3)("dynamicTypeRamp", "body")(
      "letterSpacing", 1.5)("textTransform", "uppercase")("lineHeight", 22)(
      "textAlign", "center")("writingDirection", "rtl")(
      "lineBreakStrategyIOS", "standard")("lineBreakModeIOS", "clipping")(
      "textDecorationColor", 0xFFFF0000)("textDecorationLine", "underline")(
      "textDecorationStyle", "dashed")(
      "textShadowOffset", dynamic::object("width", 1)("height", 2))(
      "textShadowRadius", 3)("textShadowColor", 0xFF0000FF)(
      "isHighlighted", true)("isPressable", true)("accessibilityRole", "link")(
      "role", "button")("opacity", 0.5)("backgroundColor", 0xFF00FFFF));

  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.foregroundColor);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.fontFamily);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.fontSize);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.fontSizeMultiplier);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.fontWeight);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.fontStyle);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.fontVariant);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.fontVariationSettings);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.allowFontScaling);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.maxFontSizeMultiplier);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.dynamicTypeRamp);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.letterSpacing);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.textTransform);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.lineHeight);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.alignment);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.baseWritingDirection);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.lineBreakStrategy);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.lineBreakMode);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.textDecorationColor);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.textDecorationLineType);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.textDecorationStyle);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.textShadowOffset);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.textShadowRadius);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.textShadowColor);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.isHighlighted);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.isPressable);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.accessibilityRole);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.role);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.opacity);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.backgroundColor);
}

TEST(TextPropsIteratorSetterParityTest, setsAndClearsParagraphProps) {
  const auto parity = buildIteratorSetterParity<ParagraphProps>(
      dynamic::object("numberOfLines", 2)("ellipsizeMode", "middle")(
          "textBreakStrategy", "simple")(
          "experimental_textWidthMode", "longest-line")(
          "adjustsFontSizeToFit", true)("minimumFontScale", 0.5)(
          "minimumFontSize", 8)("includeFontPadding", false)(
          "android_hyphenationFrequency", "full")("lineBreak", "strict")(
          "wordBreak", "auto-phrase")("textAlignVertical", "center")(
          "selectable", true)("onTextLayout", true)("fontSize", 18)(
          "opacity", 0.5)("backgroundColor", 0xFF00FFFF));

  EXPECT_ITERATOR_SETTER_PARITY(
      parity, paragraphAttributes.maximumNumberOfLines);
  EXPECT_ITERATOR_SETTER_PARITY(parity, paragraphAttributes.ellipsizeMode);
  EXPECT_ITERATOR_SETTER_PARITY(parity, paragraphAttributes.textBreakStrategy);
  EXPECT_ITERATOR_SETTER_PARITY(parity, paragraphAttributes.textWidthMode);
  EXPECT_ITERATOR_SETTER_PARITY(
      parity, paragraphAttributes.adjustsFontSizeToFit);
  EXPECT_ITERATOR_SETTER_PARITY(parity, paragraphAttributes.minimumFontScale);
  EXPECT_ITERATOR_SETTER_PARITY(parity, paragraphAttributes.minimumFontSize);
  EXPECT_ITERATOR_SETTER_PARITY(parity, paragraphAttributes.includeFontPadding);
  EXPECT_ITERATOR_SETTER_PARITY(
      parity, paragraphAttributes.android_hyphenationFrequency);
  EXPECT_ITERATOR_SETTER_PARITY(parity, paragraphAttributes.lineBreak);
  EXPECT_ITERATOR_SETTER_PARITY(parity, paragraphAttributes.wordBreak);
  EXPECT_ITERATOR_SETTER_PARITY(parity, paragraphAttributes.textAlignVertical);
  EXPECT_ITERATOR_SETTER_PARITY(parity, isSelectable);
  EXPECT_ITERATOR_SETTER_PARITY(parity, onTextLayout);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.fontSize);
  EXPECT_ITERATOR_SETTER_PARITY(parity, opacity);
  EXPECT_ITERATOR_SETTER_PARITY(parity, backgroundColor);

  // Paragraph applies `opacity` and `backgroundColor` to its view, not to its
  // text attributes
  EXPECT_TRUE(std::isnan(parity.iterator.textAttributes.opacity));
  EXPECT_EQ(parity.iterator.textAttributes.backgroundColor, SharedColor{});
}

} // namespace facebook::react
