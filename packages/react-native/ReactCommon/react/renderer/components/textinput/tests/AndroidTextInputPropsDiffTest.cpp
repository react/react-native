/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>

#if defined(ANDROID) && defined(RN_SERIALIZABLE_STATE)

#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/components/androidtextinput/AndroidTextInputProps.h>
#include <react/renderer/components/androidtextinput/AndroidTextInputShadowNode.h>
#include <react/test_utils/PropsIteratorSetterParity.h>
#include <react/test_utils/PropsPayloads.h>

namespace facebook::react {

TEST(AndroidTextInputPropsDiffTest, targetsAndroidTextInput) {
  EXPECT_STREQ(
      AndroidTextInputProps().getDiffPropsImplementationTarget(),
      AndroidTextInputShadowNode::Name());
}

TEST(AndroidTextInputPropsDiffTest, sendsAndClearsTextColor) {
  using folly::dynamic;
  expectPayloadsMatchRawProps<AndroidTextInputProps>({
      {dynamic::object("color", -65536)},
      {dynamic::object("color", 0)},
      {dynamic::object("color", nullptr)},
  });
}

TEST(AndroidTextInputPropsDiffTest, distinguishesFalseFromUnset) {
  using folly::dynamic;
  expectPayloadsMatchRawProps<AndroidTextInputProps>({
      {dynamic::object("showSoftInputOnFocus", false)(
          "allowFontScaling", false)("autoCorrect", false)(
          "includeFontPadding", false)},
      {dynamic::object("autoCorrect", true)},
      {dynamic::object("showSoftInputOnFocus", nullptr)(
           "allowFontScaling", nullptr)("autoCorrect", nullptr)(
           "includeFontPadding", nullptr),
       dynamic::object("showSoftInputOnFocus", true)(
           "includeFontPadding", true)},
  });
}

TEST(
    AndroidTextInputPropsDiffTest,
    clearingExplicitFontPaddingKeepsAndroidDefault) {
  auto props = buildIteratorSetterParity<AndroidTextInputProps>(
      folly::dynamic::object("includeFontPadding", true));
  EXPECT_TRUE(props.clearedClassic.getDiffProps(&props.classic).empty());
  EXPECT_TRUE(props.clearedIterator.getDiffProps(&props.iterator).empty());
}

TEST(AndroidTextInputPropsDiffTest, transparentColorsAreDistinctFromRemoval) {
  using folly::dynamic;
  for (const auto* name :
       {"placeholderTextColor",
        "selectionColor",
        "selectionHandleColor",
        "cursorColor",
        "underlineColorAndroid"}) {
    SCOPED_TRACE(name);
    expectPayloadsMatchRawProps<AndroidTextInputProps>({
        {dynamic::object(name, -65536)},
        {dynamic::object(name, 0)},
        {dynamic::object(name, nullptr)},
    });
  }
}

TEST(AndroidTextInputPropsDiffTest, clearsNumericProps) {
  using folly::dynamic;
  expectPayloadsMatchRawProps<AndroidTextInputProps>({
      {dynamic::object("fontSize", 20)("maxLength", 5)("numberOfLines", 2)},
      {dynamic::object("fontSize", nullptr)("maxLength", nullptr)(
          "numberOfLines", nullptr)},
  });
}

TEST(
    AndroidTextInputPropsDiffTest,
    numericTextStylesDistinguishZeroFromRemoval) {
  using folly::dynamic;
  const dynamic zero = dynamic::object("letterSpacing", 0)("lineHeight", 0)(
      "maxFontSizeMultiplier", 0)("fontSize", 0);
  const dynamic cleared =
      dynamic::object("letterSpacing", nullptr)("lineHeight", nullptr)(
          "maxFontSizeMultiplier", nullptr)("fontSize", nullptr);
  expectPayloadsMatchRawProps<AndroidTextInputProps>({
      {zero},
      {dynamic::object("letterSpacing", 1.5)("lineHeight", 22)(
          "maxFontSizeMultiplier", 2)("fontSize", 18)},
      {cleared},
      {dynamic::object("placeholder", "Hint")},
  });
  auto props = buildIteratorSetterParity<AndroidTextInputProps>(zero);
  EXPECT_EQ(props.iterator.getDiffProps(nullptr), zero);
  EXPECT_EQ(props.clearedIterator.getDiffProps(&props.iterator), cleared);
  EXPECT_TRUE(props.clearedIterator.getDiffProps(nullptr).empty());
}

TEST(AndroidTextInputPropsDiffTest, sendsVariantArraysAndClearsStrings) {
  using folly::dynamic;
  expectPayloadsMatchRawProps<AndroidTextInputProps>({
      {dynamic::object(
          "fontVariant", dynamic::array("small-caps", "tabular-nums"))(
          "fontFamily", "monospace")("returnKeyLabel", "Go")(
          "autoComplete", "email")("textAlign", "right")},
      {dynamic::object("fontVariant", dynamic::array("lining-nums"))},
      {dynamic::object("fontVariant", nullptr)("fontFamily", nullptr)(
          "returnKeyLabel", nullptr)("autoComplete", nullptr)(
          "textAlign", nullptr)},
  });
}

TEST(AndroidTextInputPropsDiffTest, preservesAndroidFontVariants) {
  using folly::dynamic;
  const dynamic values = dynamic::object(
      "fontVariant",
      dynamic::array(
          "tabular-nums",
          "no-common-ligatures",
          "discretionary-ligatures",
          "no-historical-ligatures",
          "contextual",
          "small-caps"));
  const dynamic updated = dynamic::object(
      "fontVariant",
      dynamic::array(
          "tabular-nums",
          "common-ligatures",
          "no-discretionary-ligatures",
          "historical-ligatures",
          "no-contextual",
          "small-caps"));
  expectPayloadsMatchRawProps<AndroidTextInputProps>({
      {values},
      {dynamic::object("placeholder", "Hint")},
      {updated},
      {dynamic::object("fontVariant", nullptr)},
  });
  auto props = buildIteratorSetterParity<AndroidTextInputProps>(values);
  EXPECT_EQ(props.iterator.getDiffProps(nullptr), values);
  EXPECT_TRUE(props.clearedIterator.getDiffProps(&props.iterator)["fontVariant"]
                  .isNull());
}

TEST(AndroidTextInputPropsDiffTest, parsesNativeFontVariantStrings) {
  struct Flags : ReactNativeFeatureFlagsDefaults {
    bool enableNativeCSSParsing() override {
      return true;
    }
  };
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<Flags>());
  using folly::dynamic;
  auto props = buildIteratorSetterParity<AndroidTextInputProps>(dynamic::object(
      "fontVariant", "Small-Caps  no-common-ligatures\tcontextual"));
  const dynamic expected = dynamic::object(
      "fontVariant",
      dynamic::array("small-caps", "no-common-ligatures", "contextual"));
  EXPECT_EQ(props.classic.getDiffProps(nullptr), expected);
  EXPECT_EQ(props.iterator.getDiffProps(nullptr), expected);
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST(AndroidTextInputPropsDiffTest, normalizesLegacyAutoCapitalizeFlags) {
  using folly::dynamic;
  for (const auto& [flag, name] :
       {std::pair{0, "none"},
        {0x1000, "characters"},
        {0x2000, "words"},
        {0x4000, "sentences"}}) {
    SCOPED_TRACE(name);
    auto props = buildIteratorSetterParity<AndroidTextInputProps>(
        dynamic::object("autoCapitalize", flag));
    const dynamic expected = dynamic::object("autoCapitalize", name);
    EXPECT_EQ(props.classic.getDiffProps(nullptr), expected);
    EXPECT_EQ(props.iterator.getDiffProps(nullptr), expected);
    EXPECT_TRUE(props.clearedClassic.autoCapitalize.empty());
    EXPECT_TRUE(props.clearedIterator.autoCapitalize.empty());
    const auto [classic, iterator] =
        buildClassicAndIteratorProps(props.classic, expected);
    EXPECT_TRUE(classic.getDiffProps(&props.classic).empty());
    EXPECT_TRUE(iterator.getDiffProps(&props.iterator).empty());
  }
}

TEST(AndroidTextInputPropsDiffTest, iteratorPreservesPresenceAndResets) {
  using folly::dynamic;
  const dynamic values = dynamic::object("autoCorrect", false)(
      "numberOfLines", 0)("allowFontScaling", false)("fontSize", 0);
  auto props = buildIteratorSetterParity<AndroidTextInputProps>(values);
  EXPECT_EQ(props.iterator.getDiffProps(nullptr), values);
  EXPECT_EQ(props.classic.getDiffProps(nullptr), values);
  const dynamic cleared =
      dynamic::object("autoCorrect", nullptr)("numberOfLines", nullptr)(
          "allowFontScaling", nullptr)("fontSize", nullptr);
  EXPECT_EQ(props.clearedIterator.getDiffProps(&props.iterator), cleared);
  EXPECT_EQ(props.clearedClassic.getDiffProps(&props.classic), cleared);
}

// ReactTextInputManager only sets up the event watchers when these props are
// sent. JS sends a handler as `true`, and false resets it like null does.
TEST(AndroidTextInputPropsDiffTest, eventHandlerPropsAreSent) {
  using folly::dynamic;
  expectPayloadsMatchRawProps<AndroidTextInputProps>({
      {dynamic::object("onKeyPress", true)("onSelectionChange", true)(
          "onContentSizeChange", true)("onScroll", true)},
      {dynamic::object("onKeyPress", nullptr)("onSelectionChange", nullptr)(
           "onContentSizeChange", nullptr)("onScroll", nullptr),
       dynamic::object("onKeyPress", false)("onSelectionChange", false)(
           "onContentSizeChange", false)("onScroll", false)},
  });
}

} // namespace facebook::react

#endif
