/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTTextInputUtils.h>
#import <React/RCTUITextField.h>
#import <React/RCTUITextView.h>
#import <XCTest/XCTest.h>

static NSParagraphStyle *paragraphStyleWithLineHeight(CGFloat lineHeight)
{
  NSMutableParagraphStyle *paragraphStyle = [NSMutableParagraphStyle new];
  paragraphStyle.minimumLineHeight = lineHeight;
  paragraphStyle.maximumLineHeight = lineHeight;
  return paragraphStyle;
}

static NSDictionary<NSAttributedStringKey, id> *attributesWithLineHeight(CGFloat lineHeight)
{
  return @{NSParagraphStyleAttributeName : paragraphStyleWithLineHeight(lineHeight)};
}

static NSParagraphStyle *paragraphStyleAtIndex(NSAttributedString *attributedString, NSUInteger index)
{
  return [attributedString attribute:NSParagraphStyleAttributeName atIndex:index effectiveRange:NULL];
}

@interface RCTTextInputUtilsTest : XCTestCase
@end

@implementation RCTTextInputUtilsTest

- (void)testCopyBackedTextInputPreservesTintColor
{
  RCTUITextField *source = [RCTUITextField new];
  RCTUITextView *destination = [RCTUITextView new];
  source.tintColor = UIColor.redColor;

  RCTCopyBackedTextInput(source, destination);

  XCTAssertEqualObjects(destination.tintColor, UIColor.redColor);
}

- (void)testCopyBackedTextInputPreservesReturnKeyType
{
  RCTUITextField *source = [RCTUITextField new];
  RCTUITextView *destination = [RCTUITextView new];
  source.returnKeyType = UIReturnKeyDone;

  RCTCopyBackedTextInput(source, destination);

  XCTAssertEqual(destination.returnKeyType, UIReturnKeyDone);
}

- (void)testRestoringLineHeightGivesEachRunItsOwn
{
  // The input's own text, a run with its own line height, and a run with the input's line height that differs
  // from the input in another part of its style
  NSMutableParagraphStyle *clipping = [paragraphStyleWithLineHeight(24) mutableCopy];
  clipping.lineBreakMode = NSLineBreakByClipping;
  NSMutableAttributedString *original = [[NSMutableAttributedString alloc] initWithString:@"ab"
                                                                               attributes:attributesWithLineHeight(24)];
  [original appendAttributedString:[[NSAttributedString alloc] initWithString:@"cd"
                                                                   attributes:attributesWithLineHeight(40)]];
  [original
      appendAttributedString:[[NSAttributedString alloc] initWithString:@"ef"
                                                             attributes:@{NSParagraphStyleAttributeName : clipping}]];

  NSAttributedString *omitted = RCTAttributedStringByOmittingLineHeight(original, paragraphStyleWithLineHeight(24));
  for (NSUInteger index = 0; index < omitted.length; index += 2) {
    XCTAssertNotNil(paragraphStyleAtIndex(omitted, index));
    XCTAssertEqual(paragraphStyleAtIndex(omitted, index).minimumLineHeight, 0);
    XCTAssertEqual(paragraphStyleAtIndex(omitted, index).maximumLineHeight, 0);
  }
  XCTAssertEqual(paragraphStyleAtIndex(omitted, 4).lineBreakMode, NSLineBreakByClipping);

  NSAttributedString *restored = RCTAttributedStringByRestoringLineHeight(omitted, paragraphStyleWithLineHeight(24));
  XCTAssertEqualObjects(restored, original);

  // The run that had the input's style follows the input; the others keep their own
  NSAttributedString *restoredAfterChange =
      RCTAttributedStringByRestoringLineHeight(omitted, paragraphStyleWithLineHeight(30));
  XCTAssertEqualObjects(paragraphStyleAtIndex(restoredAfterChange, 0), paragraphStyleWithLineHeight(30));
  XCTAssertEqualObjects(paragraphStyleAtIndex(restoredAfterChange, 2), paragraphStyleWithLineHeight(40));
  XCTAssertEqualObjects(paragraphStyleAtIndex(restoredAfterChange, 4), clipping);
}

- (void)testRestoringLineHeightGivesUnrecordedTextTheInputsStyle
{
  // UIKit chooses the paragraph style of typed text, and gives it none in a unit test that no application hosts
  NSMutableAttributedString *typed = [[NSMutableAttributedString alloc] initWithString:@"ab"
                                                                            attributes:attributesWithLineHeight(0)];
  [typed appendAttributedString:[[NSAttributedString alloc] initWithString:@"cd"]];

  NSAttributedString *restored = RCTAttributedStringByRestoringLineHeight(typed, paragraphStyleWithLineHeight(24));
  XCTAssertEqualObjects(paragraphStyleAtIndex(restored, 0), paragraphStyleWithLineHeight(24));
  XCTAssertEqualObjects(paragraphStyleAtIndex(restored, 2), paragraphStyleWithLineHeight(24));
}

- (void)testOmittingRecordsNothingForTextWithoutALineHeight
{
  // `setTextAndSelection` builds its string from the field's default attributes, whose line height
  // is already omitted.
  NSAttributedString *fromCommand = [[NSAttributedString alloc] initWithString:@"ab"
                                                                    attributes:attributesWithLineHeight(0)];

  NSAttributedString *restored = RCTAttributedStringByRestoringLineHeight(
      RCTAttributedStringByOmittingLineHeight(fromCommand, paragraphStyleWithLineHeight(24)),
      paragraphStyleWithLineHeight(24));
  XCTAssertEqual(paragraphStyleAtIndex(restored, 0).minimumLineHeight, 24);
  XCTAssertEqual(paragraphStyleAtIndex(restored, 0).maximumLineHeight, 24);
}

- (void)testSingleLineParagraphStyleReplacesOnlyModesThatWrap
{
  NSMutableParagraphStyle *paragraphStyle = [NSMutableParagraphStyle new];
  paragraphStyle.alignment = NSTextAlignmentRight;

  for (NSNumber *lineBreakMode in @[ @(NSLineBreakByWordWrapping), @(NSLineBreakByCharWrapping) ]) {
    paragraphStyle.lineBreakMode = (NSLineBreakMode)lineBreakMode.integerValue;
    NSParagraphStyle *singleLine = RCTSingleLineParagraphStyle(paragraphStyle);
    XCTAssertEqual(singleLine.lineBreakMode, NSLineBreakByTruncatingTail);
    XCTAssertEqual(singleLine.alignment, NSTextAlignmentRight);
  }

  for (NSNumber *lineBreakMode in @[
         @(NSLineBreakByClipping),
         @(NSLineBreakByTruncatingHead),
         @(NSLineBreakByTruncatingMiddle),
         @(NSLineBreakByTruncatingTail)
       ]) {
    paragraphStyle.lineBreakMode = (NSLineBreakMode)lineBreakMode.integerValue;
    XCTAssertEqualObjects(RCTSingleLineParagraphStyle(paragraphStyle), paragraphStyle);
  }
}

- (void)testAttributedStringWithSingleLineParagraphStylesReplacesEachRunsStyle
{
  NSMutableParagraphStyle *wrapping = [NSMutableParagraphStyle new];
  wrapping.alignment = NSTextAlignmentCenter;
  NSMutableParagraphStyle *clipping = [NSMutableParagraphStyle new];
  clipping.lineBreakMode = NSLineBreakByClipping;
  NSMutableAttributedString *original = [[NSMutableAttributedString alloc] initWithString:@"ab"];
  [original
      appendAttributedString:[[NSAttributedString alloc] initWithString:@"cd"
                                                             attributes:@{NSParagraphStyleAttributeName : wrapping}]];
  [original
      appendAttributedString:[[NSAttributedString alloc] initWithString:@"ef"
                                                             attributes:@{NSParagraphStyleAttributeName : clipping}]];

  NSAttributedString *singleLine = RCTAttributedStringWithSingleLineParagraphStyles(original);

  XCTAssertEqualObjects(singleLine.string, @"abcdef");
  // Text with no paragraph style gets none: the field gives it its own, which keeps to one line
  XCTAssertNil([singleLine attribute:NSParagraphStyleAttributeName atIndex:0 effectiveRange:NULL]);
  NSParagraphStyle *replaced = [singleLine attribute:NSParagraphStyleAttributeName atIndex:2 effectiveRange:NULL];
  XCTAssertEqual(replaced.lineBreakMode, NSLineBreakByTruncatingTail);
  XCTAssertEqual(replaced.alignment, NSTextAlignmentCenter);
  XCTAssertEqualObjects([singleLine attribute:NSParagraphStyleAttributeName atIndex:4 effectiveRange:NULL], clipping);
}

@end
