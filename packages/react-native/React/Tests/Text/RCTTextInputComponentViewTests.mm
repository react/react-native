/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTTextInputComponentView.h>
#import <XCTest/XCTest.h>
#import <react/renderer/components/iostextinput/TextInputProps.h>
#import <react/renderer/components/iostextinput/TextInputShadowNode.h>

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

@end
