/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <react/renderer/attributedstring/AttributedString.h>
#import <react/renderer/attributedstring/ParagraphAttributes.h>
#import <react/renderer/textlayoutmanager/RCTAttributedTextUtils.h>
#import <react/renderer/textlayoutmanager/RCTTextLayoutManager.h>

using namespace facebook::react;

static const RCTTextDataDetectorTypes kAllTypes =
    RCTTextDataDetectorTypePhoneNumber | RCTTextDataDetectorTypeLink | RCTTextDataDetectorTypeEmail;

static AttributedString RCTAttributedStringWithText(const std::string &text)
{
  auto fragment = AttributedString::Fragment{};
  fragment.string = text;
  fragment.textAttributes.fontSize = 14;
  auto attributedString = AttributedString{};
  attributedString.appendFragment(std::move(fragment));
  return attributedString;
}

@interface RCTTextDataDetectorTests : XCTestCase
@end

@implementation RCTTextDataDetectorTests {
  RCTTextLayoutManager *_layoutManager;
}

- (void)setUp
{
  [super setUp];
  _layoutManager = [RCTTextLayoutManager new];
}

// Returns the URL that each detected link opens when tapped in the middle.
- (NSArray<NSString *> *)_URLsInText:(const std::string &)text
                               types:(RCTTextDataDetectorTypes)types
                               frame:(CGRect)frame
                 paragraphAttributes:(ParagraphAttributes)paragraphAttributes
{
  auto attributedString = RCTAttributedStringWithText(text);
  NSMutableArray<NSString *> *urls = [NSMutableArray new];
  [_layoutManager
      enumerateDetectedURLsWithAttributedString:attributedString
                            paragraphAttributes:paragraphAttributes
                              dataDetectorTypes:types
                                          frame:frame
                                     usingBlock:^(CGRect rect, NSString *text, NSURL *detectedURL) {
                                       CGPoint point = CGPointMake(
                                           frame.origin.x + CGRectGetMidX(rect), frame.origin.y + CGRectGetMidY(rect));
                                       NSURL *url =
                                           [self->_layoutManager detectedURLWithAttributedString:attributedString
                                                                             paragraphAttributes:paragraphAttributes
                                                                               dataDetectorTypes:types
                                                                                           frame:frame
                                                                                         atPoint:point];
                                       XCTAssertEqualObjects(url, detectedURL);
                                       [urls addObject:url.absoluteString ?: @"nil"];
                                     }];
  return urls;
}

- (NSArray<NSString *> *)_URLsInText:(const std::string &)text types:(RCTTextDataDetectorTypes)types
{
  return [self _URLsInText:text types:types frame:CGRectMake(0, 0, 1000, 200) paragraphAttributes:{}];
}

- (void)testDetectsOnlyTheRequestedTypes
{
  std::string text = "Call 123-123-1234 or see https://example.com or mail a@example.com";
  XCTAssertEqualObjects([self _URLsInText:text types:RCTTextDataDetectorTypeNone], @[]);
  XCTAssertEqualObjects([self _URLsInText:text types:RCTTextDataDetectorTypePhoneNumber], @[ @"tel:1231231234" ]);
  XCTAssertEqualObjects([self _URLsInText:text types:RCTTextDataDetectorTypeLink], @[ @"https://example.com" ]);
  XCTAssertEqualObjects([self _URLsInText:text types:RCTTextDataDetectorTypeEmail], @[ @"mailto:a@example.com" ]);
  NSArray<NSString *> *expected = @[ @"tel:1231231234", @"https://example.com", @"mailto:a@example.com" ];
  XCTAssertEqualObjects([self _URLsInText:text types:kAllTypes], expected);
}

- (void)testPhoneExtensionIsNotDialedAsPartOfTheNumber
{
  XCTAssertEqualObjects(
      [self _URLsInText:"Call 123-123-1234 ext. 55 today" types:RCTTextDataDetectorTypePhoneNumber],
      @[ @"tel:1231231234" ]);
}

- (void)testOtherSchemesAreNotLinks
{
  std::string text = "myapp://path file:///etc/hosts ssh://user@example.com";
  XCTAssertEqualObjects([self _URLsInText:text types:RCTTextDataDetectorTypeLink], @[]);
  XCTAssertEqualObjects([self _URLsInText:text types:kAllTypes], @[]);
}

- (void)testPointsAreRelativeToTheFrame
{
  auto attributedString = RCTAttributedStringWithText("https://example.com");
  ParagraphAttributes paragraphAttributes;
  CGRect frame = CGRectMake(40, 40, 300, 100);
  XCTAssertNotNil([_layoutManager detectedURLWithAttributedString:attributedString
                                              paragraphAttributes:paragraphAttributes
                                                dataDetectorTypes:RCTTextDataDetectorTypeLink
                                                            frame:frame
                                                          atPoint:CGPointMake(50, 45)]);
  // Inside the text if the frame were at the origin, but in the padding here.
  XCTAssertNil([_layoutManager detectedURLWithAttributedString:attributedString
                                           paragraphAttributes:paragraphAttributes
                                             dataDetectorTypes:RCTTextDataDetectorTypeLink
                                                         frame:frame
                                                       atPoint:CGPointMake(10, 5)]);
  // Past the end of the text.
  XCTAssertNil([_layoutManager detectedURLWithAttributedString:attributedString
                                           paragraphAttributes:paragraphAttributes
                                             dataDetectorTypes:RCTTextDataDetectorTypeLink
                                                         frame:frame
                                                       atPoint:CGPointMake(330, 45)]);
}

- (void)testLinksHiddenByTruncationAreNotReported
{
  ParagraphAttributes paragraphAttributes;
  paragraphAttributes.maximumNumberOfLines = 1;
  paragraphAttributes.ellipsizeMode = EllipsizeMode::Tail;
  std::string text = "https://first.example.com and a long run of words that will not fit https://hidden.example.com";
  NSArray<NSString *> *urls = [self _URLsInText:text
                                          types:RCTTextDataDetectorTypeLink
                                          frame:CGRectMake(0, 0, 300, 20)
                            paragraphAttributes:paragraphAttributes];
  XCTAssertEqualObjects(urls, @[ @"https://first.example.com" ]);
}

- (void)testLinksAfterAHeadOrMiddleEllipsisAreReported
{
  std::string text = "https://first.example.com and a long run of words that will not fit https://last.example.com";
  for (EllipsizeMode mode : {EllipsizeMode::Head, EllipsizeMode::Middle}) {
    ParagraphAttributes paragraphAttributes;
    paragraphAttributes.maximumNumberOfLines = 1;
    paragraphAttributes.ellipsizeMode = mode;
    NSArray<NSString *> *urls = [self _URLsInText:text
                                            types:RCTTextDataDetectorTypeLink
                                            frame:CGRectMake(0, 0, 300, 20)
                              paragraphAttributes:paragraphAttributes];
    XCTAssertTrue([urls containsObject:@"https://last.example.com"], @"%@", urls);
  }
}

- (void)testTextWithoutCandidatesHasNoData
{
  XCTAssertEqualObjects([self _URLsInText:"Hello there, how are you" types:kAllTypes], @[]);
  XCTAssertEqualObjects([self _URLsInText:"Room 12" types:RCTTextDataDetectorTypePhoneNumber], @[]);
  XCTAssertEqualObjects(
      [self _URLsInText:"Visit example.com" types:RCTTextDataDetectorTypeLink], @[ @"https://example.com" ]);
}

- (void)testNestedTextWithItsOwnRoleIsLeftAlone
{
  auto attributedString = AttributedString{};
  auto plain = AttributedString::Fragment{};
  plain.string = "See https://plain.example.com or ";
  plain.textAttributes.fontSize = 14;
  attributedString.appendFragment(std::move(plain));
  auto link = AttributedString::Fragment{};
  link.string = "https://custom.example.com";
  link.textAttributes.fontSize = 14;
  link.textAttributes.accessibilityRole = AccessibilityRole::Link;
  attributedString.appendFragment(std::move(link));

  NSMutableArray<NSURL *> *urls = [NSMutableArray new];
  [_layoutManager enumerateDetectedURLsWithAttributedString:attributedString
                                        paragraphAttributes:{}
                                          dataDetectorTypes:RCTTextDataDetectorTypeLink
                                                      frame:CGRectMake(0, 0, 1000, 200)
                                                 usingBlock:^(CGRect rect, NSString *text, NSURL *url) {
                                                   [urls addObject:url];
                                                 }];
  XCTAssertEqualObjects(urls, @[ [NSURL URLWithString:@"https://plain.example.com"] ]);
}

- (void)testPressableRootTextIsDetected
{
  // `Text` with `onPress` gets the `link` role, which nested Text inherits.
  auto rootAttributes = TextAttributes{};
  rootAttributes.fontSize = 14;
  rootAttributes.accessibilityRole = AccessibilityRole::Link;
  auto attributedString = AttributedString{};
  auto fragment = AttributedString::Fragment{};
  fragment.string = "See https://example.com";
  fragment.textAttributes = rootAttributes;
  attributedString.appendFragment(std::move(fragment));
  attributedString.setBaseTextAttributes(rootAttributes);

  NSMutableArray<NSURL *> *urls = [NSMutableArray new];
  [_layoutManager enumerateDetectedURLsWithAttributedString:attributedString
                                        paragraphAttributes:{}
                                          dataDetectorTypes:RCTTextDataDetectorTypeLink
                                                      frame:CGRectMake(0, 0, 1000, 200)
                                                 usingBlock:^(CGRect rect, NSString *text, NSURL *url) {
                                                   [urls addObject:url];
                                                 }];
  XCTAssertEqualObjects(urls, @[ [NSURL URLWithString:@"https://example.com"] ]);
}

- (void)testEllipsisAtTheStartOrInTheMiddleHidesLinks
{
  auto attributedString = RCTAttributedStringWithText(
      "https://first.example.com and a long run of words that will not fit https://last.example.com");
  CGRect frame = CGRectMake(0, 0, 300, 20);

  ParagraphAttributes head;
  head.maximumNumberOfLines = 1;
  head.ellipsizeMode = EllipsizeMode::Head;
  XCTAssertEqualObjects(
      [self _URLsInText:"https://first.example.com and a long run of words that will not fit https://last.example.com"
                        types:RCTTextDataDetectorTypeLink
                        frame:frame
          paragraphAttributes:head],
      @[ @"https://last.example.com" ]);
  // The ellipsis is drawn in place of the hidden first link.
  XCTAssertNil([_layoutManager detectedURLWithAttributedString:attributedString
                                           paragraphAttributes:head
                                             dataDetectorTypes:RCTTextDataDetectorTypeLink
                                                         frame:frame
                                                       atPoint:CGPointMake(5, 8)]);

  ParagraphAttributes middle;
  middle.maximumNumberOfLines = 1;
  middle.ellipsizeMode = EllipsizeMode::Middle;
  __block CGRect firstLinkRect = CGRectNull;
  [_layoutManager enumerateDetectedURLsWithAttributedString:attributedString
                                        paragraphAttributes:middle
                                          dataDetectorTypes:RCTTextDataDetectorTypeLink
                                                      frame:frame
                                                 usingBlock:^(CGRect rect, NSString *text, NSURL *url) {
                                                   if ([url.host isEqualToString:@"first.example.com"]) {
                                                     firstLinkRect = rect;
                                                   }
                                                 }];
  XCTAssertFalse(CGRectIsNull(firstLinkRect));
  // Just past the visible part of the first link is the ellipsis, which hides its end.
  XCTAssertNil([_layoutManager detectedURLWithAttributedString:attributedString
                                           paragraphAttributes:middle
                                             dataDetectorTypes:RCTTextDataDetectorTypeLink
                                                         frame:frame
                                                       atPoint:CGPointMake(CGRectGetMaxX(firstLinkRect) + 3, 8)]);
}

- (void)testEllipsisIsFoundWhenTheHiddenTextStartsWithAnEmojiOrAnEllipsis
{
  for (const std::string &start : {std::string("\U0001F600 "), std::string("\u2026 ")}) {
    std::string text =
        start + "https://first.example.com and a long run of words that will not fit https://last.example.com";
    ParagraphAttributes head;
    head.maximumNumberOfLines = 1;
    head.ellipsizeMode = EllipsizeMode::Head;
    CGRect frame = CGRectMake(0, 0, 300, 20);
    XCTAssertEqualObjects(
        [self _URLsInText:text types:RCTTextDataDetectorTypeLink frame:frame paragraphAttributes:head],
        @[ @"https://last.example.com" ]);
    XCTAssertNil([_layoutManager detectedURLWithAttributedString:RCTAttributedStringWithText(text)
                                             paragraphAttributes:head
                                               dataDetectorTypes:RCTTextDataDetectorTypeLink
                                                           frame:frame
                                                         atPoint:CGPointMake(5, 8)]);
  }
}

- (void)testEllipsisInTheTextIsNotTruncation
{
  ParagraphAttributes head;
  head.maximumNumberOfLines = 1;
  head.ellipsizeMode = EllipsizeMode::Head;
  XCTAssertEqualObjects(
      [self _URLsInText:"\u2026 https://example.com"
                        types:RCTTextDataDetectorTypeLink
                        frame:CGRectMake(0, 0, 300, 20)
          paragraphAttributes:head],
      @[ @"https://example.com" ]);
}

@end
