/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTComponentViewFactory.h>
#import <React/RCTPartialSelectionParagraphComponentView.h>
#import <XCTest/XCTest.h>
#import <react/renderer/components/root/RootShadowNode.h>
#import <react/renderer/components/text/ParagraphShadowNode.h>
#import <react/renderer/components/text/RawTextShadowNode.h>
#import <react/renderer/components/text/TextShadowNode.h>
#import <react/renderer/element/ComponentBuilder.h>
#import <react/renderer/element/Element.h>

using namespace facebook::react;

@interface RCTPartialSelectionParagraphComponentViewTests : XCTestCase
@end

@implementation RCTPartialSelectionParagraphComponentViewTests {
  std::shared_ptr<const ComponentDescriptorRegistry> _registry;
  std::shared_ptr<RootShadowNode> _rootShadowNode;
  std::shared_ptr<ParagraphShadowNode> _paragraphShadowNode;
}

- (void)setUp
{
  [super setUp];
  _registry = [[RCTComponentViewFactory currentComponentViewFactory]
      createComponentDescriptorRegistryWithParameters:{.eventDispatcher = {},
                                                       .contextContainer = nullptr,
                                                       .flavor = nullptr}];
}

- (std::shared_ptr<ParagraphShadowNode>)paragraphWithText:(const std::string &)text
                                                    width:(float)width
                                            numberOfLines:(int)numberOfLines
                                            ellipsizeMode:(EllipsizeMode)ellipsizeMode
{
  auto paragraphProps = std::make_shared<ParagraphProps>();
  paragraphProps->isSelectable = true;
  paragraphProps->paragraphAttributes.maximumNumberOfLines = numberOfLines;
  paragraphProps->paragraphAttributes.ellipsizeMode = ellipsizeMode;
  paragraphProps->yogaStyle.setDimension(
      facebook::yoga::Dimension::Width, facebook::yoga::StyleSizeLength::points(width));
  auto textProps = std::make_shared<TextProps>();
  textProps->textAttributes.fontSize = 16;
  auto rawTextProps = std::make_shared<RawTextProps>();
  rawTextProps->text = text;
  auto rootProps = std::make_shared<RootProps>();
  rootProps->layoutConstraints = {
      .minimumSize = {.width = 0, .height = 0}, .maximumSize = {.width = 1000, .height = 1000}};

  std::shared_ptr<ParagraphShadowNode> paragraph;
  ComponentBuilder builder{_registry};
  _rootShadowNode = builder.build(
      Element<RootShadowNode>().props(rootProps).children(
          {Element<ParagraphShadowNode>()
               .reference(paragraph)
               .props(paragraphProps)
               .children({Element<TextShadowNode>().props(textProps).children(
                   {Element<RawTextShadowNode>().props(rawTextProps)})})}));
  _rootShadowNode->layoutIfNeeded();
  return paragraph;
}

- (void)mountParagraph:(const std::shared_ptr<ParagraphShadowNode> &)paragraph
                inView:(RCTPartialSelectionParagraphComponentView *)view
              oldProps:(const Props::Shared &)oldProps
              oldState:(const State::Shared &)oldState
{
  [view updateProps:paragraph->getProps() oldProps:oldProps];
  [view updateState:paragraph->getState() oldState:oldState];
  [view updateLayoutMetrics:paragraph->getLayoutMetrics() oldLayoutMetrics:{}];
  [view finalizeUpdates:RNComponentViewUpdateMaskAll];
}

- (RCTPartialSelectionParagraphComponentView<UITextInput> *)viewWithText:(const std::string &)text
                                                                   width:(float)width
                                                           numberOfLines:(int)numberOfLines
                                                           ellipsizeMode:(EllipsizeMode)ellipsizeMode
{
  _paragraphShadowNode = [self paragraphWithText:text
                                           width:width
                                   numberOfLines:numberOfLines
                                   ellipsizeMode:ellipsizeMode];
  auto view = [RCTPartialSelectionParagraphComponentView new];
  [self mountParagraph:_paragraphShadowNode inView:view oldProps:nullptr oldState:nullptr];
  XCTAssertTrue([view conformsToProtocol:@protocol(UITextInput)]);
  return (RCTPartialSelectionParagraphComponentView<UITextInput> *)view;
}

static UITextRange *RCTTextRange(id<UITextInput> textInput, NSInteger start, NSInteger end)
{
  UITextPosition *beginning = textInput.beginningOfDocument;
  return [textInput textRangeFromPosition:[textInput positionFromPosition:beginning offset:start]
                               toPosition:[textInput positionFromPosition:beginning offset:end]];
}

static NSRange RCTNSRange(id<UITextInput> textInput, UITextRange *range)
{
  NSInteger start = [textInput offsetFromPosition:textInput.beginningOfDocument toPosition:range.start];
  NSInteger end = [textInput offsetFromPosition:textInput.beginningOfDocument toPosition:range.end];
  return NSMakeRange(start, end - start);
}

static NSArray<UITextSelectionRect *> *RCTHighlightRects(NSArray<UITextSelectionRect *> *selectionRects)
{
  return [selectionRects filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(
                                                                      UITextSelectionRect *rect, __unused id bindings) {
                           return !rect.containsStart && !rect.containsEnd;
                         }]];
}

static UITextSelectionRect *RCTRectContaining(NSArray<UITextSelectionRect *> *selectionRects, BOOL start)
{
  for (UITextSelectionRect *rect in selectionRects) {
    if (start ? rect.containsStart : rect.containsEnd) {
      return rect;
    }
  }
  return nil;
}

- (void)testSelectionStartsEmptyAndSelectAllSelectsTheText
{
  auto view = [self viewWithText:"Hello world" width:300 numberOfLines:0 ellipsizeMode:EllipsizeMode::Tail];
  XCTAssertNil(view.selectedTextRange);
  XCTAssertTrue([view canBecomeFirstResponder]);
  XCTAssertFalse([view canPerformAction:@selector(copy:) withSender:nil]);
  XCTAssertTrue([view canPerformAction:@selector(selectAll:) withSender:nil]);
  XCTAssertFalse([view canPerformAction:@selector(paste:) withSender:nil]);
  XCTAssertFalse([view canPerformAction:@selector(cut:) withSender:nil]);

  [view selectAll:nil];
  XCTAssertTrue(NSEqualRanges(RCTNSRange(view, view.selectedTextRange), NSMakeRange(0, 11)));
  XCTAssertTrue([view canPerformAction:@selector(copy:) withSender:nil]);
  XCTAssertFalse([view canPerformAction:@selector(selectAll:) withSender:nil]);
  XCTAssertEqualObjects([view textInRange:RCTTextRange(view, 6, 11)], @"world");
}

static BOOL RCTHasTextInteraction(UIView *view)
{
  for (id<UIInteraction> interaction in view.interactions) {
    if ([interaction isKindOfClass:[UITextInteraction class]]) {
      return YES;
    }
  }
  return NO;
}

- (void)testTextInteractionIsAddedOnTheFirstTouch
{
  auto view = [self viewWithText:"Hello world" width:300 numberOfLines:0 ellipsizeMode:EllipsizeMode::Tail];
  XCTAssertFalse(RCTHasTextInteraction(view));

  // A hit test without an event, as for accessibility, does not add it.
  CGPoint point = CGPointMake(5, 5);
  XCTAssertEqual([view hitTest:point withEvent:nil], view);
  XCTAssertFalse(RCTHasTextInteraction(view));

  XCTAssertEqual([view hitTest:point withEvent:[UIEvent new]], view);
  XCTAssertTrue(RCTHasTextInteraction(view));

  auto props = std::static_pointer_cast<const ParagraphProps>(_paragraphShadowNode->getProps());
  auto notSelectableProps = std::make_shared<ParagraphProps>(*props);
  notSelectableProps->isSelectable = false;
  [view updateProps:notSelectableProps oldProps:props];
  XCTAssertFalse(RCTHasTextInteraction(view));
  [view hitTest:point withEvent:[UIEvent new]];
  XCTAssertFalse(RCTHasTextInteraction(view));
}

- (void)testTheViewIsNotEditable
{
  auto view = [self viewWithText:"Hello world" width:300 numberOfLines:0 ellipsizeMode:EllipsizeMode::Tail];
  [view insertText:@"x"];
  [view replaceRange:RCTTextRange(view, 0, 5) withText:@"Bye"];
  [view deleteBackward];
  XCTAssertEqualObjects([view textInRange:RCTTextRange(view, 0, 11)], @"Hello world");
  // No keyboard shows: from iOS 18, UIKit reads `isEditable`; before, the view gives an empty input view.
  if (@available(iOS 18.0, *)) {
    XCTAssertFalse(view.isEditable);
  } else {
    XCTAssertNotNil(view.inputView);
  }
}

- (void)testSelectionRectsOfOneLine
{
  auto view = [self viewWithText:"Hello world" width:300 numberOfLines:0 ellipsizeMode:EllipsizeMode::Tail];
  NSArray<UITextSelectionRect *> *rects = [view selectionRectsForRange:RCTTextRange(view, 0, 5)];

  NSArray<UITextSelectionRect *> *highlightRects = RCTHighlightRects(rects);
  XCTAssertEqual(highlightRects.count, 1u);
  UITextSelectionRect *startRect = RCTRectContaining(rects, YES);
  UITextSelectionRect *endRect = RCTRectContaining(rects, NO);
  XCTAssertNotNil(startRect);
  XCTAssertNotNil(endRect);

  // The handles go on zero-width rects at the caret positions, as in UITextView.
  CGRect highlight = highlightRects.firstObject.rect;
  XCTAssertEqual(startRect.rect.size.width, 0);
  XCTAssertEqual(endRect.rect.size.width, 0);
  XCTAssertEqualWithAccuracy(startRect.rect.origin.x, CGRectGetMinX(highlight), 0.5);
  XCTAssertEqualWithAccuracy(endRect.rect.origin.x, CGRectGetMaxX(highlight), 0.5);
  XCTAssertEqualWithAccuracy(
      startRect.rect.origin.x, [view caretRectForPosition:RCTTextRange(view, 0, 0).start].origin.x, 0.5);
  XCTAssertEqualWithAccuracy(
      endRect.rect.origin.x, [view caretRectForPosition:RCTTextRange(view, 5, 5).start].origin.x, 0.5);
  XCTAssertEqualWithAccuracy(startRect.rect.size.height, highlight.size.height, 0.5);

  XCTAssertEqual([view selectionRectsForRange:RCTTextRange(view, 3, 3)].count, 0u);
}

- (void)testSelectionRectsAreOneLineTallOnEachLine
{
  auto view = [self viewWithText:"The quick brown fox jumps over the lazy dog again and again"
                           width:120
                   numberOfLines:0
                   ellipsizeMode:EllipsizeMode::Tail];
  NSInteger length = [view offsetFromPosition:view.beginningOfDocument toPosition:view.endOfDocument];
  NSArray<UITextSelectionRect *> *rects = [view selectionRectsForRange:RCTTextRange(view, 0, length)];
  NSArray<UITextSelectionRect *> *highlightRects = RCTHighlightRects(rects);
  XCTAssertGreaterThan(highlightRects.count, 2u);

  CGFloat lineHeight = highlightRects.firstObject.rect.size.height;
  CGFloat previousMaxY = 0;
  for (UITextSelectionRect *rect in highlightRects) {
    XCTAssertEqualWithAccuracy(rect.rect.size.height, lineHeight, 0.5);
    XCTAssertGreaterThanOrEqual(rect.rect.origin.y + 0.5, previousMaxY);
    previousMaxY = CGRectGetMaxY(rect.rect);
  }
  XCTAssertEqualWithAccuracy(RCTRectContaining(rects, YES).rect.size.height, lineHeight, 0.5);
  XCTAssertEqualWithAccuracy(RCTRectContaining(rects, NO).rect.size.height, lineHeight, 0.5);
  XCTAssertEqualWithAccuracy(
      CGRectGetMinY(RCTRectContaining(rects, NO).rect), CGRectGetMinY(highlightRects.lastObject.rect), 0.5);
}

- (void)checkPositionsStayInTheVisibleTextWithEllipsizeMode:(EllipsizeMode)ellipsizeMode
{
  auto view = [self viewWithText:"This long text is cut after one line and the rest does not draw"
                           width:120
                   numberOfLines:1
                   ellipsizeMode:ellipsizeMode];
  NSInteger length = [view offsetFromPosition:view.beginningOfDocument toPosition:view.endOfDocument];

  UITextPosition *farRight = [view closestPositionToPoint:CGPointMake(1000, 5)];
  NSInteger visibleEnd = [view offsetFromPosition:view.beginningOfDocument toPosition:farRight];
  XCTAssertGreaterThan(visibleEnd, 0);
  XCTAssertLessThan(visibleEnd, length);

  CGRect endCaret = [view caretRectForPosition:view.endOfDocument];
  XCTAssertLessThanOrEqual(CGRectGetMinX(endCaret), CGRectGetMaxX(view.bounds) + 0.5);

  NSArray<UITextSelectionRect *> *rects = [view selectionRectsForRange:RCTTextRange(view, 0, length)];
  XCTAssertEqual(RCTHighlightRects(rects).count, 1u);
  XCTAssertLessThanOrEqual(CGRectGetMaxX(RCTRectContaining(rects, NO).rect), CGRectGetMaxX(view.bounds) + 0.5);
}

- (void)testPositionsStayInTheVisibleTextOfTruncatedText
{
  [self checkPositionsStayInTheVisibleTextWithEllipsizeMode:EllipsizeMode::Tail];
}

- (void)testPositionsStayInTheVisibleTextOfClippedText
{
  [self checkPositionsStayInTheVisibleTextWithEllipsizeMode:EllipsizeMode::Clip];
}

- (void)testRightToLeftCaretsAndWritingDirection
{
  auto view = [self viewWithText:"שלום עולם" width:300 numberOfLines:0 ellipsizeMode:EllipsizeMode::Tail];
  XCTAssertEqual(
      [view baseWritingDirectionForPosition:view.beginningOfDocument inDirection:UITextStorageDirectionForward],
      NSWritingDirectionRightToLeft);

  // The first character of right-to-left text is on the right.
  CGRect startCaret = [view caretRectForPosition:view.beginningOfDocument];
  CGRect endCaret = [view caretRectForPosition:view.endOfDocument];
  XCTAssertGreaterThan(startCaret.origin.x, endCaret.origin.x);

  NSArray<UITextSelectionRect *> *rects = [view selectionRectsForRange:RCTTextRange(view, 0, 4)];
  UITextSelectionRect *startRect = RCTRectContaining(rects, YES);
  UITextSelectionRect *endRect = RCTRectContaining(rects, NO);
  XCTAssertGreaterThan(startRect.rect.origin.x, endRect.rect.origin.x);
  XCTAssertEqual(startRect.writingDirection, NSWritingDirectionRightToLeft);
}

- (void)testExtendingAPositionGivesOneCharacter
{
  auto view = [self viewWithText:"Hello world" width:300 numberOfLines:0 ellipsizeMode:EllipsizeMode::Tail];
  UITextPosition *position = RCTTextRange(view, 6, 6).start;
  UITextRange *left = [view characterRangeByExtendingPosition:position inDirection:UITextLayoutDirectionLeft];
  UITextRange *right = [view characterRangeByExtendingPosition:position inDirection:UITextLayoutDirectionRight];
  XCTAssertTrue(NSEqualRanges(RCTNSRange(view, left), NSMakeRange(5, 1)));
  XCTAssertTrue(NSEqualRanges(RCTNSRange(view, right), NSMakeRange(6, 1)));
  XCTAssertTrue(left.isEmpty == NO && right.isEmpty == NO);

  UITextRange *beforeStart = [view characterRangeByExtendingPosition:view.beginningOfDocument
                                                         inDirection:UITextLayoutDirectionLeft];
  XCTAssertTrue(beforeStart.isEmpty);
}

- (void)testTokenizerGivesLayoutLines
{
  auto view = [self viewWithText:"The quick brown fox jumps over the lazy dog again and again"
                           width:120
                   numberOfLines:0
                   ellipsizeMode:EllipsizeMode::Tail];
  id<UITextInputTokenizer> tokenizer = view.tokenizer;
  UITextPosition *start = view.beginningOfDocument;

  UITextRange *firstLine = [tokenizer rangeEnclosingPosition:[view positionFromPosition:start offset:2]
                                             withGranularity:UITextGranularityLine
                                                 inDirection:UITextStorageDirectionForward];
  NSRange firstLineRange = RCTNSRange(view, firstLine);
  XCTAssertEqual(firstLineRange.location, 0u);
  XCTAssertGreaterThan(firstLineRange.length, 0u);
  NSInteger length = [view offsetFromPosition:start toPosition:view.endOfDocument];
  XCTAssertLessThan((NSInteger)NSMaxRange(firstLineRange), length);

  // The line of the first character is the line that the first caret is on.
  CGRect lineStartCaret = [view caretRectForPosition:start];
  CGRect lineEndCaret = [view caretRectForPosition:[view positionFromPosition:start
                                                                       offset:NSMaxRange(firstLineRange) - 1]];
  XCTAssertEqualWithAccuracy(lineStartCaret.origin.y, lineEndCaret.origin.y, 0.5);

  UITextPosition *lineEnd = [tokenizer positionFromPosition:start
                                                 toBoundary:UITextGranularityLine
                                                inDirection:UITextStorageDirectionForward];
  XCTAssertEqual([view offsetFromPosition:start toPosition:lineEnd], (NSInteger)NSMaxRange(firstLineRange));
  XCTAssertTrue([tokenizer isPosition:lineEnd
                           atBoundary:UITextGranularityLine
                          inDirection:UITextStorageDirectionForward]);
  XCTAssertTrue([tokenizer isPosition:start
                           atBoundary:UITextGranularityLine
                          inDirection:UITextStorageDirectionBackward]);
  XCTAssertNil([tokenizer positionFromPosition:start
                                    toBoundary:UITextGranularityLine
                                   inDirection:UITextStorageDirectionBackward]);
}

- (void)testNewTextClearsTheSelectionAndRelayoutKeepsIt
{
  auto view = [self viewWithText:"Hello world" width:300 numberOfLines:0 ellipsizeMode:EllipsizeMode::Tail];
  auto oldParagraph = _paragraphShadowNode;
  view.selectedTextRange = RCTTextRange(view, 0, 5);
  XCTAssertNotNil(view.selectedTextRange);

  // The same text in another state keeps the selection.
  auto sameParagraph = [self paragraphWithText:"Hello world"
                                         width:200
                                 numberOfLines:0
                                 ellipsizeMode:EllipsizeMode::Tail];
  [self mountParagraph:sameParagraph inView:view oldProps:oldParagraph->getProps() oldState:oldParagraph->getState()];
  XCTAssertTrue(NSEqualRanges(RCTNSRange(view, view.selectedTextRange), NSMakeRange(0, 5)));

  auto newParagraph = [self paragraphWithText:"Goodbye" width:200 numberOfLines:0 ellipsizeMode:EllipsizeMode::Tail];
  [self mountParagraph:newParagraph inView:view oldProps:sameParagraph->getProps() oldState:sameParagraph->getState()];
  XCTAssertNil(view.selectedTextRange);
  XCTAssertEqualObjects([view textInRange:RCTTextRange(view, 0, 7)], @"Goodbye");
}

- (void)testRecyclingAndNotSelectableClearTheSelection
{
  auto view = [self viewWithText:"Hello world" width:300 numberOfLines:0 ellipsizeMode:EllipsizeMode::Tail];
  [view selectAll:nil];
  XCTAssertNotNil(view.selectedTextRange);

  auto props = std::static_pointer_cast<const ParagraphProps>(_paragraphShadowNode->getProps());
  auto notSelectableProps = std::make_shared<ParagraphProps>(*props);
  notSelectableProps->isSelectable = false;
  [view updateProps:notSelectableProps oldProps:props];
  XCTAssertNil(view.selectedTextRange);
  XCTAssertFalse([view canBecomeFirstResponder]);

  [view updateProps:props oldProps:notSelectableProps];
  [view selectAll:nil];
  [view prepareForRecycle];
  XCTAssertNil(view.selectedTextRange);
  XCTAssertNil(view.attributedText);
}

@end
