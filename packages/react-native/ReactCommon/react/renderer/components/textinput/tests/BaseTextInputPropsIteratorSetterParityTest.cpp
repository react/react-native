/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>

#include <react/renderer/components/textinput/BaseTextInputProps.h>
#include <react/test_utils/PropsIteratorSetterParity.h>

namespace facebook::react {

using folly::dynamic;

TEST(BaseTextInputPropsIteratorSetterParityTest, setsAndClearsTextInputProps) {
  const auto parity = buildIteratorSetterParity<BaseTextInputProps>(
      dynamic::object("numberOfLines", 2)("ellipsizeMode", "middle")(
          "textBreakStrategy", "simple")(
          "experimental_textWidthMode", "longest-line")(
          "adjustsFontSizeToFit", true)("minimumFontScale", 0.5)(
          "minimumFontSize", 8)("includeFontPadding", false)(
          "android_hyphenationFrequency", "full")("lineBreak", "strict")(
          "wordBreak", "auto-phrase")("textAlignVertical", "center")(
          "underlineColorAndroid", 0xFF00FF00)("autoFocus", true)(
          "maxLength", 10)("placeholder", "placeholder")(
          "placeholderTextColor", 0xFFFF0000)("selectionColor", 0xFF0000FF)(
          "selectionHandleColor", 0xFF00FFFF)("defaultValue", "default")(
          "cursorColor", 0xFFFFFF00)("text", "text")("mostRecentEventCount", 3)(
          "autoCapitalize", "words")("editable", false)("readOnly", true)(
          "submitBehavior", "submit")("multiline", true)(
          "disableKeyboardShortcuts", true)(
          "acceptDragAndDropTypes", dynamic::array("text/plain"))(
          "acceptPasteTypes", dynamic::array("image/*"))("fontSize", 18));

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
  EXPECT_ITERATOR_SETTER_PARITY(parity, underlineColorAndroid);
  EXPECT_ITERATOR_SETTER_PARITY(parity, autoFocus);
  EXPECT_ITERATOR_SETTER_PARITY(parity, maxLength);
  EXPECT_ITERATOR_SETTER_PARITY(parity, placeholder);
  EXPECT_ITERATOR_SETTER_PARITY(parity, placeholderTextColor);
  EXPECT_ITERATOR_SETTER_PARITY(parity, selectionColor);
  EXPECT_ITERATOR_SETTER_PARITY(parity, selectionHandleColor);
  EXPECT_ITERATOR_SETTER_PARITY(parity, defaultValue);
  EXPECT_ITERATOR_SETTER_PARITY(parity, cursorColor);
  EXPECT_ITERATOR_SETTER_PARITY(parity, text);
  EXPECT_ITERATOR_SETTER_PARITY(parity, mostRecentEventCount);
  EXPECT_ITERATOR_SETTER_PARITY(parity, autoCapitalize);
  EXPECT_ITERATOR_SETTER_PARITY(parity, editable);
  EXPECT_ITERATOR_SETTER_PARITY(parity, readOnly);
  EXPECT_ITERATOR_SETTER_PARITY(parity, submitBehavior);
  EXPECT_ITERATOR_SETTER_PARITY(parity, multiline);
  EXPECT_ITERATOR_SETTER_PARITY(parity, disableKeyboardShortcuts);
  EXPECT_ITERATOR_SETTER_PARITY(parity, acceptDragAndDropTypes);
  EXPECT_ITERATOR_SETTER_PARITY(parity, acceptPasteTypes);
  EXPECT_ITERATOR_SETTER_PARITY(parity, textAttributes.fontSize);
}

} // namespace facebook::react
