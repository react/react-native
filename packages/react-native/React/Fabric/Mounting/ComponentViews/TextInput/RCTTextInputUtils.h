/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <UIKit/UIKit.h>

#import <optional>

#import <React/RCTBackedTextInputViewProtocol.h>
#import <react/renderer/components/iostextinput/primitives.h>

NS_ASSUME_NONNULL_BEGIN

void RCTCopyBackedTextInput(
    UIView<RCTBackedTextInputViewProtocol> *fromTextInput,
    UIView<RCTBackedTextInputViewProtocol> *toTextInput);

/*
 * Returns `paragraphStyle` with `NSLineBreakByTruncatingTail` in place of a wrapping line break mode, as
 * `UITextField`'s own default paragraph style has. A text field that is not being edited lays out its text as the
 * paragraph style says, so a wrapping mode draws a second line.
 */
NSParagraphStyle *RCTSingleLineParagraphStyle(NSParagraphStyle *paragraphStyle);

/*
 * Returns `attributedString` with each paragraph style replaced as `RCTSingleLineParagraphStyle` does.
 */
NSAttributedString *RCTAttributedStringWithSingleLineParagraphStyles(NSAttributedString *attributedString);

/*
 * Returns `paragraphStyle` with no minimum or maximum line height and the rest of the style unchanged.
 */
NSParagraphStyle *RCTParagraphStyleByOmittingLineHeight(NSParagraphStyle *paragraphStyle);

/*
 * Returns `attributedString` with each paragraph style that has a line height replaced as
 * `RCTParagraphStyleByOmittingLineHeight` does. A private attribute records the replaced style of each range
 * where it is not `inputParagraphStyle`, the input's own, so that the other ranges follow the input when its
 * style changes.
 */
NSAttributedString *RCTAttributedStringByOmittingLineHeight(
    NSAttributedString *attributedString,
    NSParagraphStyle *inputParagraphStyle);

/*
 * Reverses `RCTAttributedStringByOmittingLineHeight`: each range gets back the paragraph style recorded for it. A
 * range with no record, such as the input's own text and text typed into the field, gets `inputParagraphStyle`.
 */
NSAttributedString *RCTAttributedStringByRestoringLineHeight(
    NSAttributedString *attributedString,
    NSParagraphStyle *inputParagraphStyle);

UITextAutocorrectionType RCTUITextAutocorrectionTypeFromOptionalBool(std::optional<bool> autoCorrect);

UITextAutocapitalizationType RCTUITextAutocapitalizationTypeFromAutocapitalizationType(
    facebook::react::AutocapitalizationType autocapitalizationType);

UIKeyboardAppearance RCTUIKeyboardAppearanceFromKeyboardAppearance(
    facebook::react::KeyboardAppearance keyboardAppearance);

UITextSpellCheckingType RCTUITextSpellCheckingTypeFromOptionalBool(std::optional<bool> spellCheck);

UITextFieldViewMode RCTUITextFieldViewModeFromTextInputAccessoryVisibilityMode(
    facebook::react::TextInputAccessoryVisibilityMode mode);

UIKeyboardType RCTUIKeyboardTypeFromKeyboardType(facebook::react::KeyboardType keyboardType);

UIReturnKeyType RCTUIReturnKeyTypeFromReturnKeyType(facebook::react::ReturnKeyType returnKeyType);

UITextContentType RCTUITextContentTypeFromString(const std::string &contentType);

UITextInputPasswordRules *RCTUITextInputPasswordRulesFromString(const std::string &passwordRules);

UITextSmartInsertDeleteType RCTUITextSmartInsertDeleteTypeFromOptionalBool(std::optional<bool> smartInsertDelete);

#if !TARGET_OS_TV
UIDataDetectorTypes RCTUITextViewDataDetectorTypesFromStringVector(const std::vector<std::string> &dataDetectorTypes);
#endif

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST && __IPHONE_OS_VERSION_MAX_ALLOWED >= 180400
UIConversationContext *_Nullable RCTTextInputConversationContextFromJSON(id _Nullable value) API_AVAILABLE(ios(18.4));
#endif

NS_ASSUME_NONNULL_END
