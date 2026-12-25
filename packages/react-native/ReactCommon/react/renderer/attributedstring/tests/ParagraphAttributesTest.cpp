/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/attributedstring/ParagraphAttributes.h>
#include <react/renderer/attributedstring/conversions.h>

namespace facebook::react {

// The two Float fields default to NaN, and NaN != NaN under IEEE-754.
// operator== must special-case NaN via floatEquality so two freshly
// default-constructed ParagraphAttributes compare equal.
TEST(
    ParagraphAttributesTest,
    testOperatorEqualsDefaultConstructedInstancesAreEqual) {
  ParagraphAttributes a{};
  ParagraphAttributes b{};

  EXPECT_TRUE(a == b);
}

// operator== compares Float fields with an epsilon tolerance (0.005) rather
// than an exact ==. Differences below the epsilon must still compare equal;
// differences well above the epsilon must compare unequal.
TEST(
    ParagraphAttributesTest,
    testOperatorEqualsFloatFieldsUseEpsilonComparison) {
  ParagraphAttributes a{};
  a.minimumFontSize = 12.0f;
  a.minimumFontScale = 0.5f;
  auto b = a;

  b.minimumFontSize = a.minimumFontSize + 0.001f;
  b.minimumFontScale = a.minimumFontScale + 0.001f;
  EXPECT_TRUE(a == b);

  b = a;
  b.minimumFontSize = a.minimumFontSize + 1.0f;
  EXPECT_FALSE(a == b);
}

// floatEquality returns true only when *both* operands are NaN or when
// *neither* is. A NaN-vs-finite mismatch in either float field must
// therefore make the instances unequal, even though both operands are
// "invalid" font sizes.
TEST(
    ParagraphAttributesTest,
    testOperatorEqualsNaNVsFiniteFloatComparesUnequal) {
  ParagraphAttributes withNaN{};
  ParagraphAttributes withFinite{};
  withFinite.minimumFontSize = 12.0f;

  EXPECT_FALSE(withNaN == withFinite);
}

// minimumFontScale defaults to NaN, meaning "unset"; an instance with a scale
// must compare unequal to one without.
TEST(
    ParagraphAttributesTest,
    testOperatorEqualsNaNVsFiniteMinimumFontScaleComparesUnequal) {
  ParagraphAttributes unset{};
  ParagraphAttributes withScale{};
  withScale.minimumFontScale = 0.5f;

  EXPECT_FALSE(unset == withScale);
}

// textAlignVertical is a std::optional; operator== must treat "unset" and
// "set" as distinct, independent of the wrapped value.
TEST(
    ParagraphAttributesTest,
    testOperatorEqualsHandlesOptionalTextAlignVerticalSetVsUnset) {
  ParagraphAttributes unset{};
  ParagraphAttributes set{};
  set.textAlignVertical = TextAlignmentVertical::Auto;

  EXPECT_FALSE(unset == set);
}

TEST(ParagraphAttributesTest, testOperatorEqualsIncludesTextWidthMode) {
  ParagraphAttributes autoWidth{};
  ParagraphAttributes longestLineWidth{};
  longestLineWidth.textWidthMode = TextWidthMode::LongestLine;

  EXPECT_FALSE(autoWidth == longestLineWidth);
}

TEST(ParagraphAttributesTest, testAutoTextWidthModeSerializesAsAuto) {
  EXPECT_EQ(toString(TextWidthMode::Auto), "auto");
}

TEST(ParagraphAttributesTest, testOperatorEqualsIncludesLineBreakAndWordBreak) {
  ParagraphAttributes defaults{};
  ParagraphAttributes strict{};
  strict.lineBreak = LineBreak::Strict;
  ParagraphAttributes phrase{};
  phrase.wordBreak = WordBreak::AutoPhrase;

  EXPECT_FALSE(defaults == strict);
  EXPECT_FALSE(defaults == phrase);
  EXPECT_NE(
      std::hash<ParagraphAttributes>{}(defaults),
      std::hash<ParagraphAttributes>{}(strict));
}

TEST(
    ParagraphAttributesTest,
    testLineBreakAndWordBreakDefaultToCssInitialValues) {
  ParagraphAttributes defaults{};

  EXPECT_EQ(defaults.lineBreak, LineBreak::Auto);
  EXPECT_EQ(defaults.wordBreak, WordBreak::Normal);
}

// The Android TextLayoutManager parses these strings, so they must match the
// values accepted from JavaScript.
TEST(ParagraphAttributesTest, testLineBreakAndWordBreakSerializeToPropValues) {
  EXPECT_EQ(toString(LineBreak::Auto), "auto");
  EXPECT_EQ(toString(LineBreak::Loose), "loose");
  EXPECT_EQ(toString(LineBreak::Normal), "normal");
  EXPECT_EQ(toString(LineBreak::Strict), "strict");
  EXPECT_EQ(toString(WordBreak::Normal), "normal");
  EXPECT_EQ(toString(WordBreak::AutoPhrase), "auto-phrase");
}

TEST(
    ParagraphAttributesTest,
    testOperatorEqualsAndHashIncludeDataDetectorType) {
  ParagraphAttributes unset{};
  ParagraphAttributes none{};
  none.dataDetectorType = DataDetectorType::None;
  ParagraphAttributes link{};
  link.dataDetectorType = DataDetectorType::Link;
  ParagraphAttributes all{};
  all.dataDetectorType = DataDetectorType::All;

  EXPECT_FALSE(unset == link);
  EXPECT_FALSE(none == link);
  EXPECT_FALSE(link == all);
  EXPECT_TRUE(link == ParagraphAttributes{link});
  EXPECT_TRUE(link.equalsForTextCache(ParagraphAttributes{link}));
  EXPECT_FALSE(link.equalsForTextCache(all));
  EXPECT_NE(
      std::hash<ParagraphAttributes>{}(unset),
      std::hash<ParagraphAttributes>{}(link));
  EXPECT_NE(
      std::hash<ParagraphAttributes>{}(link),
      std::hash<ParagraphAttributes>{}(all));
}

// The platforms parse these strings, so they must match the values accepted
// from JavaScript.
TEST(ParagraphAttributesTest, testDataDetectorTypeSerializesToPropValues) {
  EXPECT_EQ(toString(DataDetectorType::All), "all");
  EXPECT_EQ(toString(DataDetectorType::Email), "email");
  EXPECT_EQ(toString(DataDetectorType::Link), "link");
  EXPECT_EQ(toString(DataDetectorType::None), "none");
  EXPECT_EQ(toString(DataDetectorType::PhoneNumber), "phoneNumber");
}

#ifdef RN_SERIALIZABLE_STATE
TEST(ParagraphAttributesTest, testDataDetectorTypeIsInMapBufferOnlyWhenSet) {
  ParagraphAttributes unset{};
  ParagraphAttributes phoneNumber{};
  phoneNumber.dataDetectorType = DataDetectorType::PhoneNumber;
  auto unsetMapBuffer = toMapBuffer(unset);
  auto mapBuffer = toMapBuffer(phoneNumber);

  // Android's TextLayoutManager reads the value under this key.
  EXPECT_EQ(PA_KEY_DATA_DETECTOR_TYPE, 13);
  EXPECT_EQ(mapBuffer.count(), unsetMapBuffer.count() + 1);
  EXPECT_EQ(mapBuffer.getString(PA_KEY_DATA_DETECTOR_TYPE), "phoneNumber");
}
#endif

} // namespace facebook::react
