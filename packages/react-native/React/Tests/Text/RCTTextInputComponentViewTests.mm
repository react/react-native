/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTTextInputComponentView.h>
#import <React/RCTUtils.h>
#import <XCTest/XCTest.h>
#import <react/renderer/attributedstring/AttributedString.h>
#import <react/renderer/attributedstring/AttributedStringBox.h>
#import <react/renderer/attributedstring/ParagraphAttributes.h>
#import <react/renderer/attributedstring/TextAttributes.h>
#import <react/renderer/components/iostextinput/TextInputProps.h>
#import <react/renderer/components/iostextinput/TextInputShadowNode.h>
#import <react/renderer/components/textinput/TextInputState.h>

using namespace facebook::react;

// Props with the text attributes `<TextInput>` always sends and the given line break mode.
static std::shared_ptr<const TextInputProps> propsWithLineBreakMode(std::optional<LineBreakMode> lineBreakMode)
{
  auto props = std::make_shared<TextInputProps>();
  props->textAttributes.allowFontScaling = true;
  props->textAttributes.lineBreakMode = lineBreakMode;
  return props;
}

static UITextField *backedTextField(RCTTextInputComponentView *view)
{
  return [view valueForKey:@"_backedTextInputView"];
}

static NSParagraphStyle *defaultParagraphStyle(RCTTextInputComponentView *view)
{
  return backedTextField(view).defaultTextAttributes[NSParagraphStyleAttributeName];
}

#if TARGET_OS_IOS

static State::Shared RCTMakeTextInputState(NSString *wordFontFamily, Float fontSizeMultiplier = RCTFontSizeMultiplier())
{
  auto baseAttributes = TextAttributes::defaultTextAttributes();
  baseAttributes.fontSize = 18;
  baseAttributes.fontSizeMultiplier = fontSizeMultiplier;
  // `RCTFontSizeMultiplier()` is 0 in a test without a host app, which would make every font size 0.
  baseAttributes.allowFontScaling = false;
  auto wordAttributes = baseAttributes;
  wordAttributes.fontFamily = wordFontFamily.UTF8String;

  AttributedString attributedString;
  attributedString.appendFragment({.string = "plain ", .textAttributes = baseAttributes, .parentShadowView = {}});
  attributedString.appendFragment({.string = "word", .textAttributes = wordAttributes, .parentShadowView = {}});
  attributedString.appendFragment({.string = " end", .textAttributes = baseAttributes, .parentShadowView = {}});
  attributedString.setBaseTextAttributes(baseAttributes);

  auto data = std::make_shared<const TextInputState>(
      AttributedStringBox{attributedString}, attributedString, ParagraphAttributes{}, 0);
  return std::make_shared<const TextInputShadowNode::ConcreteState>(data, ShadowNodeFamily::Weak{});
}

static UITraitCollection *RCTOtherContentSizeTraitCollection(void)
{
  UIContentSizeCategory current = UITraitCollection.currentTraitCollection.preferredContentSizeCategory;
  UIContentSizeCategory other = [current isEqualToString:UIContentSizeCategoryExtraSmall]
      ? UIContentSizeCategoryAccessibilityExtraExtraExtraLarge
      : UIContentSizeCategoryExtraSmall;
  return [UITraitCollection traitCollectionWithPreferredContentSizeCategory:other];
}

static NSString *RCTFontFamilyAtIndex(UITextField *textField, NSUInteger index)
{
  UIFont *font = [textField.attributedText attribute:NSFontAttributeName atIndex:index effectiveRange:NULL];
  return font.familyName;
}

#endif

@interface RCTTextInputComponentViewTests : XCTestCase
@end

@implementation RCTTextInputComponentViewTests

- (void)testChangeOfLineBreakModeAloneSetsDefaultTextAttributes
{
  RCTTextInputComponentView *view = [RCTTextInputComponentView new];
  auto headProps = propsWithLineBreakMode(LineBreakMode::Head);
  [view updateProps:headProps oldProps:nullptr];
  XCTAssertEqual(defaultParagraphStyle(view).lineBreakMode, NSLineBreakByTruncatingHead);

  auto middleProps = propsWithLineBreakMode(LineBreakMode::Middle);
  [view updateProps:middleProps oldProps:headProps];
  XCTAssertEqual(defaultParagraphStyle(view).lineBreakMode, NSLineBreakByTruncatingMiddle);

  // A recycled view keeps the props of the input it showed before and compares the next input's with them
  [view prepareForRecycle];
  [view updateProps:propsWithLineBreakMode(std::nullopt) oldProps:nullptr];
  XCTAssertNil(defaultParagraphStyle(view));
}

#if TARGET_OS_IOS

- (void)testContentSizeChangeKeepsNestedTextAttributesInSingleLineInput
{
  RCTTextInputComponentView *view = [[RCTTextInputComponentView alloc] initWithFrame:CGRectMake(0, 0, 200, 40)];
  UITextField *textField = (UITextField *)view.subviews.firstObject;
  XCTAssertTrue([textField isKindOfClass:[UITextField class]]);
  [view updateState:RCTMakeTextInputState(@"Courier") oldState:nullptr];
  XCTAssertEqualObjects(RCTFontFamilyAtIndex(textField, 6), @"Courier");

  [view traitCollectionDidChange:RCTOtherContentSizeTraitCollection()];

  XCTAssertEqualObjects(textField.attributedText.string, @"plain word end");
  XCTAssertEqualObjects(RCTFontFamilyAtIndex(textField, 6), @"Courier");
  XCTAssertNotEqualObjects(RCTFontFamilyAtIndex(textField, 0), @"Courier");
}

- (void)testContentSizeChangeKeepsNestedTextAttributesInSecureInput
{
  RCTTextInputComponentView *view = [[RCTTextInputComponentView alloc] initWithFrame:CGRectMake(0, 0, 200, 40)];
  UITextField *textField = (UITextField *)view.subviews.firstObject;
  // `_textOf:equals:` compares only the strings of a secure input, and a content size change keeps the string.
  textField.secureTextEntry = YES;
  [view updateState:RCTMakeTextInputState(@"Courier") oldState:nullptr];
  XCTAssertEqualObjects(RCTFontFamilyAtIndex(textField, 6), @"Courier");

  [view traitCollectionDidChange:RCTOtherContentSizeTraitCollection()];

  XCTAssertEqualObjects(textField.attributedText.string, @"plain word end");
  XCTAssertEqualObjects(RCTFontFamilyAtIndex(textField, 6), @"Courier");
  XCTAssertNotEqualObjects(RCTFontFamilyAtIndex(textField, 0), @"Courier");
}

- (void)testContentSizeChangeDoesNotReplaceTextThatDiffersFromState
{
  RCTTextInputComponentView *view = [[RCTTextInputComponentView alloc] initWithFrame:CGRectMake(0, 0, 200, 40)];
  UITextField *textField = (UITextField *)view.subviews.firstObject;
  [view updateState:RCTMakeTextInputState(@"Courier") oldState:nullptr];
  textField.text = @"typed";

  [view traitCollectionDidChange:RCTOtherContentSizeTraitCollection()];

  XCTAssertEqualObjects(textField.attributedText.string, @"typed");
}

- (void)testContentSizeChangeDoesNotApplyStateWithOldFontSize
{
  RCTTextInputComponentView *view = [[RCTTextInputComponentView alloc] initWithFrame:CGRectMake(0, 0, 200, 40)];
  UITextField *textField = (UITextField *)view.subviews.firstObject;
  // Before iOS 17, the trait change comes before the state with the new size is mounted.
  [view updateState:RCTMakeTextInputState(@"Courier", RCTFontSizeMultiplier() + 1) oldState:nullptr];
  UIFont *oldSizeFont = [textField.attributedText attribute:NSFontAttributeName atIndex:0 effectiveRange:NULL];

  [view traitCollectionDidChange:RCTOtherContentSizeTraitCollection()];

  UIFont *font = [textField.attributedText attribute:NSFontAttributeName atIndex:0 effectiveRange:NULL];
  XCTAssertNotEqual(font.pointSize, oldSizeFont.pointSize);
}

#endif

@end
