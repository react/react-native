/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTPartialSelectionParagraphComponentView.h"

#if !TARGET_OS_TV

#import "RCTParagraphComponentView+Internal.h"
#import "RCTSurfacePointerHandler.h"
#import "RCTSurfaceTouchHandler.h"

#import <MobileCoreServices/UTCoreTypes.h>
#import <react/renderer/components/text/ParagraphProps.h>
#import <react/renderer/components/text/ParagraphShadowNode.h>
#import <react/renderer/components/text/SelectableParagraphComponentDescriptor.h>
#import <react/renderer/textlayoutmanager/RCTTextLayoutManager.h>
#import <react/renderer/textlayoutmanager/TextLayoutManager.h>
#import <react/utils/ManagedObjectWrapper.h>

#include <algorithm>
#include <vector>

using namespace facebook::react;

@interface RCTTextLayoutManager (RCTPartialSelectionParagraphComponentView)

- (NSTextStorage *)laidOutTextStorageForAttributedString:(const facebook::react::AttributedString &)attributedString
                                     paragraphAttributes:(facebook::react::ParagraphAttributes)paragraphAttributes
                                                   frame:(CGRect)frame;

@end

@interface RCTParagraphTextPosition : UITextPosition

@property (nonatomic, readonly) NSUInteger offset;

+ (instancetype)positionWithOffset:(NSUInteger)offset;

@end

@implementation RCTParagraphTextPosition

+ (instancetype)positionWithOffset:(NSUInteger)offset
{
  RCTParagraphTextPosition *position = [self new];
  position->_offset = offset;
  return position;
}

- (BOOL)isEqual:(id)object
{
  return
      [object isKindOfClass:[RCTParagraphTextPosition class]] && ((RCTParagraphTextPosition *)object).offset == _offset;
}

- (NSUInteger)hash
{
  return _offset;
}

@end

@interface RCTParagraphTextRange : UITextRange

@property (nonatomic, readonly) NSRange range;

+ (instancetype)rangeWithRange:(NSRange)range;

@end

@implementation RCTParagraphTextRange

+ (instancetype)rangeWithRange:(NSRange)range
{
  RCTParagraphTextRange *textRange = [self new];
  textRange->_range = range;
  return textRange;
}

- (UITextPosition *)start
{
  return [RCTParagraphTextPosition positionWithOffset:_range.location];
}

- (UITextPosition *)end
{
  return [RCTParagraphTextPosition positionWithOffset:NSMaxRange(_range)];
}

- (BOOL)isEmpty
{
  return _range.length == 0;
}

- (BOOL)isEqual:(id)object
{
  return [object isKindOfClass:[RCTParagraphTextRange class]] &&
      NSEqualRanges(((RCTParagraphTextRange *)object).range, _range);
}

- (NSUInteger)hash
{
  return _range.location ^ (_range.length << 16);
}

@end

@interface RCTParagraphTextSelectionRect : UITextSelectionRect
@end

@implementation RCTParagraphTextSelectionRect {
  CGRect _rect;
  NSWritingDirection _writingDirection;
  BOOL _containsStart;
  BOOL _containsEnd;
}

- (instancetype)initWithRect:(CGRect)rect
            writingDirection:(NSWritingDirection)writingDirection
               containsStart:(BOOL)containsStart
                 containsEnd:(BOOL)containsEnd
{
  if (self = [super init]) {
    _rect = rect;
    _writingDirection = writingDirection;
    _containsStart = containsStart;
    _containsEnd = containsEnd;
  }
  return self;
}

- (CGRect)rect
{
  return _rect;
}

- (NSWritingDirection)writingDirection
{
  return _writingDirection;
}

- (BOOL)containsStart
{
  return _containsStart;
}

- (BOOL)containsEnd
{
  return _containsEnd;
}

- (BOOL)isVertical
{
  return NO;
}

@end

static NSUInteger RCTParagraphTextOffset(UITextPosition *position)
{
  return ((RCTParagraphTextPosition *)position).offset;
}

// The view adopts `UITextInput` (non-editable) so that `UITextInteraction` can give selectable text the system
// selection UI: word selection, handles, loupe, highlight, and the standard edit menu.
@interface RCTPartialSelectionParagraphComponentView () <UITextInput>

// The visible characters of the line that has the character before (backward) or after (forward) the offset, without
// the line break that ends the line. `location` is `NSNotFound` when no text is visible.
- (NSRange)_lineRangeAtOffset:(NSUInteger)offset backward:(BOOL)backward;

@end

// `UITextInputStringTokenizer` finds lines from the geometry of the text input, which gives wrong lines for this view.
// Give lines from the text layout instead.
@interface RCTParagraphTextTokenizer : UITextInputStringTokenizer

- (instancetype)initWithParagraphView:(RCTPartialSelectionParagraphComponentView *)paragraphView;

@end

@implementation RCTParagraphTextTokenizer {
  __weak RCTPartialSelectionParagraphComponentView *_paragraphView;
}

- (instancetype)initWithParagraphView:(RCTPartialSelectionParagraphComponentView *)paragraphView
{
  if (self = [super initWithTextInput:paragraphView]) {
    _paragraphView = paragraphView;
  }
  return self;
}

static BOOL RCTTextDirectionIsBackward(UITextDirection direction)
{
  return direction == UITextStorageDirectionBackward || direction == UITextLayoutDirectionLeft ||
      direction == UITextLayoutDirectionUp;
}

- (BOOL)isPosition:(UITextPosition *)position
        atBoundary:(UITextGranularity)granularity
       inDirection:(UITextDirection)direction
{
  if (granularity != UITextGranularityLine) {
    return [super isPosition:position atBoundary:granularity inDirection:direction];
  }
  NSUInteger offset = RCTParagraphTextOffset(position);
  BOOL backward = RCTTextDirectionIsBackward(direction);
  NSRange lineRange = [_paragraphView _lineRangeAtOffset:offset backward:!backward];
  if (lineRange.location == NSNotFound) {
    return NO;
  }
  return backward ? lineRange.location == offset : NSMaxRange(lineRange) == offset;
}

- (BOOL)isPosition:(UITextPosition *)position
    withinTextUnit:(UITextGranularity)granularity
       inDirection:(UITextDirection)direction
{
  if (granularity != UITextGranularityLine) {
    return [super isPosition:position withinTextUnit:granularity inDirection:direction];
  }
  NSUInteger offset = RCTParagraphTextOffset(position);
  BOOL backward = RCTTextDirectionIsBackward(direction);
  NSRange lineRange = [_paragraphView _lineRangeAtOffset:offset backward:backward];
  if (lineRange.location == NSNotFound) {
    return NO;
  }
  return backward ? offset > lineRange.location && offset <= NSMaxRange(lineRange)
                  : offset >= lineRange.location && offset < NSMaxRange(lineRange);
}

- (nullable UITextPosition *)positionFromPosition:(UITextPosition *)position
                                       toBoundary:(UITextGranularity)granularity
                                      inDirection:(UITextDirection)direction
{
  if (granularity != UITextGranularityLine) {
    return [super positionFromPosition:position toBoundary:granularity inDirection:direction];
  }
  NSUInteger offset = RCTParagraphTextOffset(position);
  BOOL backward = RCTTextDirectionIsBackward(direction);
  NSRange lineRange = [_paragraphView _lineRangeAtOffset:offset backward:backward];
  if (lineRange.location == NSNotFound) {
    return nil;
  }
  NSUInteger boundary = backward ? lineRange.location : NSMaxRange(lineRange);
  if (boundary == offset && !backward) {
    // The position is before the line break at the end of its line: go to the end of the next line.
    boundary = NSMaxRange([_paragraphView _lineRangeAtOffset:offset + 1 backward:NO]);
  }
  if (boundary == offset) {
    return nil;
  }
  return [RCTParagraphTextPosition positionWithOffset:boundary];
}

- (nullable UITextRange *)rangeEnclosingPosition:(UITextPosition *)position
                                 withGranularity:(UITextGranularity)granularity
                                     inDirection:(UITextDirection)direction
{
  if (granularity != UITextGranularityLine) {
    return [super rangeEnclosingPosition:position withGranularity:granularity inDirection:direction];
  }
  NSRange lineRange = [_paragraphView _lineRangeAtOffset:RCTParagraphTextOffset(position)
                                                backward:RCTTextDirectionIsBackward(direction)];
  if (lineRange.location == NSNotFound) {
    return nil;
  }
  return [RCTParagraphTextRange rangeWithRange:lineRange];
}

@end

@implementation RCTPartialSelectionParagraphComponentView {
  ParagraphShadowNode::ConcreteState::Shared _state;
  BOOL _textInteractionEnabled;
  UITextInteraction *_textInteraction;
  id<UITextInputTokenizer> _tokenizer;
  // Laid out like the drawn text; built on first use while the text is selectable.
  NSTextStorage *_selectionTextStorage;
  // `location` is `NSNotFound` when nothing is selected.
  NSRange _selectedRange;
  UIView *_emptyInputView;
}

- (instancetype)initWithFrame:(CGRect)frame
{
  if (self = [super initWithFrame:frame]) {
    _selectedRange = NSMakeRange(NSNotFound, 0);
  }
  return self;
}

#pragma mark - RCTComponentViewProtocol

- (void)updateState:(const State::Shared &)state oldState:(const State::Shared &)oldState
{
  auto newState = std::static_pointer_cast<const ParagraphShadowNode::ConcreteState>(state);
  // A relayout yields a new state also for unchanged text. Keep the selection unless the text changed.
  BOOL contentChanged = YES;
  if (newState && _state) {
    const auto &newData = newState->getData();
    const auto &oldData = _state->getData();
    contentChanged = !newData.attributedString.isContentEqual(oldData.attributedString) ||
        newData.paragraphAttributes != oldData.paragraphAttributes;
  }
  if (contentChanged) {
    // Clear the selection while the view still has the text it belongs to.
    [self _clearSelection];
  }
  _state = newState;
  [super updateState:state oldState:oldState];
  if (contentChanged) {
    _selectionTextStorage = nil;
  }
}

- (void)finalizeUpdates:(RNComponentViewUpdateMask)updateMask
{
  [super finalizeUpdates:updateMask];
  if ((updateMask & (RNComponentViewUpdateMaskState | RNComponentViewUpdateMaskLayoutMetrics)) != 0) {
    [self _textLayoutDidChange];
  }
}

- (void)prepareForRecycle
{
  [self _clearSelection];
  [super prepareForRecycle];
  _state = nullptr;
  _selectionTextStorage = nil;
  if (self.isFirstResponder) {
    [self resignFirstResponder];
  }
}

#pragma mark - Text Selection

- (void)enableContextMenu
{
  // Add the text interaction on the first touch: it is expensive to make, and most selectable text is never selected.
  _textInteractionEnabled = YES;
}

- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event
{
  UIView *hitView = [super hitTest:point withEvent:event];
  // UIKit hit-tests a touch before it collects the gesture recognizers for the touch, so an interaction added here
  // gets the touch.
  if (hitView == self && event != nil && _textInteractionEnabled && _textInteraction == nil) {
    _textInteraction = [UITextInteraction textInteractionForMode:UITextInteractionModeNonEditable];
    _textInteraction.textInput = self;
    [self addInteraction:_textInteraction];
  }
  return hitView;
}

- (void)disableContextMenu
{
  _textInteractionEnabled = NO;
  [self _clearSelection];
  if (_textInteraction) {
    [self removeInteraction:_textInteraction];
    _textInteraction = nil;
  }
  _selectionTextStorage = nil;
  if (self.isFirstResponder) {
    [self resignFirstResponder];
  }
}

- (void)_textLayoutDidChange
{
  _selectionTextStorage = nil;
  if (_selectedRange.location != NSNotFound) {
    // Ask the selection UI to fetch the new geometry.
    [self.inputDelegate selectionWillChange:self];
    [self.inputDelegate selectionDidChange:self];
  }
}

- (void)_clearSelection
{
  if (_selectedRange.location == NSNotFound) {
    return;
  }
  [self.inputDelegate selectionWillChange:self];
  _selectedRange = NSMakeRange(NSNotFound, 0);
  [self.inputDelegate selectionDidChange:self];
}

- (nullable NSTextStorage *)_selectionTextStorage
{
  if (_selectionTextStorage == nil && _state) {
    const auto &stateData = _state->getData();
    auto textLayoutManager = stateData.layoutManager.lock();
    if (textLayoutManager) {
      RCTTextLayoutManager *nativeTextLayoutManager =
          (RCTTextLayoutManager *)unwrapManagedObject(textLayoutManager->getNativeTextLayoutManager());
      _selectionTextStorage = [nativeTextLayoutManager
          laidOutTextStorageForAttributedString:stateData.attributedString
                            paragraphAttributes:static_cast<const ParagraphProps &>(*_props).paragraphAttributes
                                          frame:self.textLayoutFrame];
    }
  }
  return _selectionTextStorage;
}

- (NSUInteger)_textLength
{
  return [self _selectionTextStorage].length;
}

- (NSRange)_clampedRange:(UITextRange *)textRange
{
  NSUInteger length = [self _textLength];
  NSUInteger start = MIN(RCTParagraphTextOffset(textRange.start), length);
  NSUInteger end = MIN(MAX(RCTParagraphTextOffset(textRange.end), start), length);
  return NSMakeRange(start, end - start);
}

// The glyphs that draw: `numberOfLines` and the frame height leave the rest of the text out, and the last line can
// hide a tail behind an ellipsis.
- (NSRange)_visibleGlyphRangeInLayoutManager:(NSLayoutManager *)layoutManager
{
  NSRange glyphRange = [layoutManager glyphRangeForTextContainer:layoutManager.textContainers.firstObject];
  if (glyphRange.length > 0) {
    NSRange lastLineGlyphRange;
    [layoutManager lineFragmentRectForGlyphAtIndex:NSMaxRange(glyphRange) - 1 effectiveRange:&lastLineGlyphRange];
    NSRange truncatedGlyphRange =
        [layoutManager truncatedGlyphRangeInLineFragmentForGlyphAtIndex:lastLineGlyphRange.location];
    if (truncatedGlyphRange.location != NSNotFound && truncatedGlyphRange.location >= glyphRange.location) {
      glyphRange.length = truncatedGlyphRange.location - glyphRange.location;
    } else {
      // With `ellipsizeMode="clip"`, the last line does not wrap and can be wider than the text container. Leave out
      // the glyphs after the edge of a left-to-right line.
      NSTextContainer *textContainer = layoutManager.textContainers.firstObject;
      NSUInteger lastGlyphIndex = NSMaxRange(glyphRange) - 1;
      CGRect lineRect = [layoutManager lineFragmentRectForGlyphAtIndex:lastGlyphIndex effectiveRange:nullptr];
      CGFloat lastGlyphX = lineRect.origin.x + [layoutManager locationForGlyphAtIndex:lastGlyphIndex].x;
      NSUInteger lineStart = [layoutManager characterIndexForGlyphAtIndex:lastLineGlyphRange.location];
      if (lastGlyphX >= textContainer.size.width &&
          [self _baseWritingDirectionAtCharacterIndex:lineStart] != NSWritingDirectionRightToLeft) {
        NSUInteger lastVisibleGlyphIndex =
            [layoutManager glyphIndexForPoint:CGPointMake(textContainer.size.width - 0.5, CGRectGetMidY(lineRect))
                              inTextContainer:textContainer];
        if (lastVisibleGlyphIndex >= glyphRange.location && lastVisibleGlyphIndex < lastGlyphIndex) {
          glyphRange.length = lastVisibleGlyphIndex + 1 - glyphRange.location;
        }
      }
    }
  }
  if (glyphRange.length > 0 && NSMaxRange(glyphRange) < layoutManager.numberOfGlyphs) {
    // The line break before hidden text does not draw: leave it out, so that the selection ends at the visible text.
    NSString *string = layoutManager.textStorage.string;
    NSUInteger characterIndex = [layoutManager characterIndexForGlyphAtIndex:NSMaxRange(glyphRange) - 1];
    if ([NSCharacterSet.newlineCharacterSet characterIsMember:[string characterAtIndex:characterIndex]]) {
      glyphRange.length--;
    }
  }
  return glyphRange;
}

// The text offset after the last visible character.
- (NSUInteger)_visibleTextEndInLayoutManager:(NSLayoutManager *)layoutManager
{
  NSRange glyphRange = [self _visibleGlyphRangeInLayoutManager:layoutManager];
  return NSMaxRange([layoutManager characterRangeForGlyphRange:glyphRange actualGlyphRange:nullptr]);
}

- (NSRange)_lineRangeAtOffset:(NSUInteger)offset backward:(BOOL)backward
{
  NSTextStorage *textStorage = [self _selectionTextStorage];
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSUInteger visibleEnd = layoutManager != nil ? [self _visibleTextEndInLayoutManager:layoutManager] : 0;
  if (visibleEnd == 0) {
    return NSMakeRange(NSNotFound, 0);
  }
  NSUInteger characterIndex = MIN(backward && offset > 0 ? offset - 1 : offset, visibleEnd - 1);
  NSRange lineGlyphRange;
  [layoutManager lineFragmentRectForGlyphAtIndex:[layoutManager glyphIndexForCharacterAtIndex:characterIndex]
                                  effectiveRange:&lineGlyphRange];
  NSRange lineRange = NSIntersectionRange(
      [layoutManager characterRangeForGlyphRange:lineGlyphRange actualGlyphRange:nullptr], NSMakeRange(0, visibleEnd));
  if (lineRange.length > 0 &&
      [NSCharacterSet.newlineCharacterSet
          characterIsMember:[textStorage.string characterAtIndex:NSMaxRange(lineRange) - 1]]) {
    lineRange.length--;
  }
  return lineRange;
}

static BOOL RCTGlyphIsRightToLeft(NSLayoutManager *layoutManager, NSUInteger glyphIndex)
{
  unsigned char bidiLevel = 0;
  [layoutManager getGlyphsInRange:NSMakeRange(glyphIndex, 1)
                           glyphs:nullptr
                       properties:nullptr
                 characterIndexes:nullptr
                       bidiLevels:&bidiLevel];
  return (bidiLevel & 1) != 0;
}

static NSWritingDirection RCTGlyphWritingDirection(NSLayoutManager *layoutManager, NSUInteger glyphIndex)
{
  return RCTGlyphIsRightToLeft(layoutManager, glyphIndex) ? NSWritingDirectionRightToLeft
                                                          : NSWritingDirectionLeftToRight;
}

// The typographic rect of one glyph, in text container coordinates. Do not use `boundingRectForGlyphRange:` for this:
// it gives the ink bounds, which in a line with mixed scripts can be much wider than the glyph.
static CGRect RCTGlyphRect(NSLayoutManager *layoutManager, NSUInteger glyphIndex)
{
  __block CGRect glyphRect = CGRectNull;
  [layoutManager enumerateEnclosingRectsForGlyphRange:NSMakeRange(glyphIndex, 1)
                             withinSelectedGlyphRange:NSMakeRange(NSNotFound, 0)
                                      inTextContainer:layoutManager.textContainers.firstObject
                                           usingBlock:^(CGRect rect, __unused BOOL *stop) {
                                             glyphRect = CGRectUnion(glyphRect, rect);
                                           }];
  if (CGRectIsNull(glyphRect)) {
    CGRect lineRect = [layoutManager lineFragmentRectForGlyphAtIndex:glyphIndex effectiveRange:nullptr];
    CGPoint location = [layoutManager locationForGlyphAtIndex:glyphIndex];
    glyphRect = CGRectMake(lineRect.origin.x + location.x, lineRect.origin.y, 0, lineRect.size.height);
  }
  return glyphRect;
}

#pragma mark - UIResponder

- (BOOL)resignFirstResponder
{
  BOOL resigned = [super resignFirstResponder];
  if (resigned) {
    [self _clearSelection];
  }
  return resigned;
}

- (BOOL)canPerformAction:(SEL)action withSender:(id)sender
{
  const auto &paragraphProps = static_cast<const ParagraphProps &>(*_props);
  if (!paragraphProps.isSelectable) {
    return [self.nextResponder canPerformAction:action withSender:sender];
  }

  if (action == @selector(copy:)) {
    return _selectedRange.location != NSNotFound && _selectedRange.length > 0;
  }
  if (action == @selector(selectAll:)) {
    NSUInteger length = [self _textLength];
    return length > 0 && (_selectedRange.location == NSNotFound || _selectedRange.length < length);
  }
  if (action == @selector(cut:) || action == @selector(paste:) || action == @selector(delete:) ||
      action == @selector(select:)) {
    return NO;
  }
  return [super canPerformAction:action withSender:sender];
}

- (void)copy:(id)sender
{
  NSTextStorage *textStorage = [self _selectionTextStorage];
  if (textStorage == nil || _selectedRange.location == NSNotFound || _selectedRange.length == 0) {
    return;
  }

  NSRange range = NSIntersectionRange(_selectedRange, NSMakeRange(0, textStorage.length));
  NSAttributedString *attributedText = [self.attributedText attributedSubstringFromRange:range];

  NSMutableDictionary *item = [NSMutableDictionary new];

  NSData *rtf = [attributedText dataFromRange:NSMakeRange(0, attributedText.length)
                           documentAttributes:@{NSDocumentTypeDocumentAttribute : NSRTFDTextDocumentType}
                                        error:nil];

  if (rtf) {
    [item setObject:rtf forKey:(id)kUTTypeFlatRTFD];
  }

  [item setObject:attributedText.string forKey:(id)kUTTypeUTF8PlainText];

  UIPasteboard *pasteboard = [UIPasteboard generalPasteboard];
  pasteboard.items = @[ item ];
}

- (void)selectAll:(id)sender
{
  NSUInteger length = [self _textLength];
  if (length == 0) {
    return;
  }
  [self.inputDelegate selectionWillChange:self];
  _selectedRange = NSMakeRange(0, length);
  [self.inputDelegate selectionDidChange:self];
}

#pragma mark - UIKeyInput

- (BOOL)hasText
{
  return [self _textLength] > 0;
}

- (void)insertText:(NSString *)text
{
}

- (void)deleteBackward
{
}

#pragma mark - UITextInput

@synthesize inputDelegate = _inputDelegate;
@synthesize markedTextStyle = _markedTextStyle;

- (BOOL)isEditable
{
  return NO;
}

- (nullable UIView *)inputView
{
  if (@available(iOS 18.0, visionOS 2.0, *)) {
    // UIKit reads `isEditable` and shows no keyboard.
    return [super inputView];
  }
  // Earlier versions do not read `isEditable`. An empty input view makes sure that no keyboard shows.
  if (_emptyInputView == nil) {
    _emptyInputView = [UIView new];
  }
  return _emptyInputView;
}

- (UIView *)textInputView
{
  return self;
}

- (nullable NSString *)textInRange:(UITextRange *)range
{
  NSTextStorage *textStorage = [self _selectionTextStorage];
  if (textStorage == nil) {
    return nil;
  }
  return [textStorage.string substringWithRange:[self _clampedRange:range]];
}

- (void)replaceRange:(UITextRange *)range withText:(NSString *)text
{
}

- (nullable UITextRange *)selectedTextRange
{
  if (_selectedRange.location == NSNotFound) {
    return nil;
  }
  return [RCTParagraphTextRange rangeWithRange:_selectedRange];
}

- (void)setSelectedTextRange:(nullable UITextRange *)selectedTextRange
{
  BOOL hadSelection = _selectedRange.location != NSNotFound && _selectedRange.length > 0;
  _selectedRange = selectedTextRange ? [self _clampedRange:selectedTextRange] : NSMakeRange(NSNotFound, 0);
  if (!hadSelection && _selectedRange.location != NSNotFound && _selectedRange.length > 0) {
    [self _cancelReactTouches];
  }
}

// The touch that starts a selection must not also press the text: cancel the touches and pointers that React Native
// tracks, as a gesture outside of React Native does.
- (void)_cancelReactTouches
{
  for (UIView *view = self; view != nil; view = view.superview) {
    for (UIGestureRecognizer *gestureRecognizer in view.gestureRecognizers) {
      if ([gestureRecognizer isKindOfClass:[RCTSurfaceTouchHandler class]] ||
          [gestureRecognizer isKindOfClass:[RCTSurfacePointerHandler class]]) {
        if (gestureRecognizer.enabled) {
          gestureRecognizer.enabled = NO;
          gestureRecognizer.enabled = YES;
        }
      }
    }
  }
}

- (nullable UITextRange *)markedTextRange
{
  return nil;
}

- (void)setMarkedText:(nullable NSString *)markedText selectedRange:(NSRange)selectedRange
{
}

- (void)unmarkText
{
}

- (UITextPosition *)beginningOfDocument
{
  return [RCTParagraphTextPosition positionWithOffset:0];
}

- (UITextPosition *)endOfDocument
{
  return [RCTParagraphTextPosition positionWithOffset:[self _textLength]];
}

- (nullable UITextRange *)textRangeFromPosition:(UITextPosition *)fromPosition toPosition:(UITextPosition *)toPosition
{
  NSUInteger from = RCTParagraphTextOffset(fromPosition);
  NSUInteger to = RCTParagraphTextOffset(toPosition);
  return [RCTParagraphTextRange rangeWithRange:NSMakeRange(MIN(from, to), MAX(from, to) - MIN(from, to))];
}

- (nullable UITextPosition *)positionFromPosition:(UITextPosition *)position offset:(NSInteger)offset
{
  NSInteger newOffset = (NSInteger)RCTParagraphTextOffset(position) + offset;
  if (newOffset < 0 || newOffset > (NSInteger)[self _textLength]) {
    return nil;
  }
  return [RCTParagraphTextPosition positionWithOffset:newOffset];
}

- (nullable UITextPosition *)positionFromPosition:(UITextPosition *)position
                                      inDirection:(UITextLayoutDirection)direction
                                           offset:(NSInteger)offset
{
  switch (direction) {
    case UITextLayoutDirectionRight:
      return [self positionFromPosition:position offset:offset];
    case UITextLayoutDirectionLeft:
      return [self positionFromPosition:position offset:-offset];
    case UITextLayoutDirectionUp:
    case UITextLayoutDirectionDown: {
      CGRect caretRect = [self caretRectForPosition:position];
      CGFloat lineHeight = MAX(caretRect.size.height, 1);
      CGFloat distance = lineHeight * offset;
      CGPoint point = CGPointMake(
          CGRectGetMidX(caretRect),
          direction == UITextLayoutDirectionUp ? CGRectGetMidY(caretRect) - distance
                                               : CGRectGetMidY(caretRect) + distance);
      return [self closestPositionToPoint:point];
    }
  }
  return nil;
}

- (NSComparisonResult)comparePosition:(UITextPosition *)position toPosition:(UITextPosition *)other
{
  NSUInteger offset = RCTParagraphTextOffset(position);
  NSUInteger otherOffset = RCTParagraphTextOffset(other);
  if (offset < otherOffset) {
    return NSOrderedAscending;
  }
  if (offset > otherOffset) {
    return NSOrderedDescending;
  }
  return NSOrderedSame;
}

- (NSInteger)offsetFromPosition:(UITextPosition *)from toPosition:(UITextPosition *)toPosition
{
  return (NSInteger)RCTParagraphTextOffset(toPosition) - (NSInteger)RCTParagraphTextOffset(from);
}

- (id<UITextInputTokenizer>)tokenizer
{
  if (_tokenizer == nil) {
    _tokenizer = [[RCTParagraphTextTokenizer alloc] initWithParagraphView:self];
  }
  return _tokenizer;
}

- (nullable UITextPosition *)positionWithinRange:(UITextRange *)range
                             farthestInDirection:(UITextLayoutDirection)direction
{
  switch (direction) {
    case UITextLayoutDirectionLeft:
    case UITextLayoutDirectionUp:
      return range.start;
    case UITextLayoutDirectionRight:
    case UITextLayoutDirectionDown:
      return range.end;
  }
  return nil;
}

- (nullable UITextRange *)characterRangeByExtendingPosition:(UITextPosition *)position
                                                inDirection:(UITextLayoutDirection)direction
{
  // As UITextView does, give the character before or after the position.
  NSString *string = [self _selectionTextStorage].string;
  NSUInteger offset = MIN(RCTParagraphTextOffset(position), string.length);
  switch (direction) {
    case UITextLayoutDirectionLeft:
    case UITextLayoutDirectionUp:
      if (offset == 0) {
        return [RCTParagraphTextRange rangeWithRange:NSMakeRange(0, 0)];
      }
      return [RCTParagraphTextRange rangeWithRange:[string rangeOfComposedCharacterSequenceAtIndex:offset - 1]];
    case UITextLayoutDirectionRight:
    case UITextLayoutDirectionDown:
      if (offset == string.length) {
        return [RCTParagraphTextRange rangeWithRange:NSMakeRange(offset, 0)];
      }
      return [RCTParagraphTextRange rangeWithRange:[string rangeOfComposedCharacterSequenceAtIndex:offset]];
  }
  return nil;
}

- (NSWritingDirection)baseWritingDirectionForPosition:(UITextPosition *)position
                                          inDirection:(UITextStorageDirection)direction
{
  NSUInteger length = [self _textLength];
  if (length == 0) {
    return NSWritingDirectionNatural;
  }
  NSUInteger index = RCTParagraphTextOffset(position);
  if (direction == UITextStorageDirectionBackward && index > 0) {
    index--;
  }
  return [self _baseWritingDirectionAtCharacterIndex:MIN(index, length - 1)];
}

- (void)setBaseWritingDirection:(NSWritingDirection)writingDirection forRange:(UITextRange *)range
{
}

- (NSWritingDirection)_baseWritingDirectionAtCharacterIndex:(NSUInteger)index
{
  NSTextStorage *textStorage = [self _selectionTextStorage];
  NSParagraphStyle *paragraphStyle = [textStorage attribute:NSParagraphStyleAttributeName
                                                    atIndex:index
                                             effectiveRange:nullptr];
  if (paragraphStyle != nil && paragraphStyle.baseWritingDirection != NSWritingDirectionNatural) {
    return paragraphStyle.baseWritingDirection;
  }

  // A natural paragraph takes the direction of its first strong character. No character in a paragraph has a bidi
  // level lower than the level of the paragraph, so the lowest level gives the direction. Leave out the line break
  // that ends the paragraph: TextKit gives it level 0 also in a right-to-left paragraph.
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSUInteger paragraphStart = 0;
  NSUInteger paragraphContentsEnd = 0;
  [textStorage.string getParagraphStart:&paragraphStart
                                    end:nullptr
                            contentsEnd:&paragraphContentsEnd
                               forRange:NSMakeRange(index, 0)];
  NSRange paragraphRange = NSMakeRange(paragraphStart, paragraphContentsEnd - paragraphStart);
  NSRange glyphRange = [layoutManager glyphRangeForCharacterRange:paragraphRange actualCharacterRange:nullptr];
  std::vector<unsigned char> bidiLevels(glyphRange.length);
  NSUInteger glyphCount = [layoutManager getGlyphsInRange:glyphRange
                                                   glyphs:nullptr
                                               properties:nullptr
                                         characterIndexes:nullptr
                                               bidiLevels:bidiLevels.data()];
  if (glyphCount == 0) {
    return NSWritingDirectionLeftToRight;
  }
  unsigned char lowestLevel = *std::min_element(bidiLevels.begin(), bidiLevels.begin() + glyphCount);
  return (lowestLevel & 1) != 0 ? NSWritingDirectionRightToLeft : NSWritingDirectionLeftToRight;
}

#pragma mark - UITextInput Geometry

- (CGRect)firstRectForRange:(UITextRange *)range
{
  NSArray<UITextSelectionRect *> *selectionRects = [self selectionRectsForRange:range];
  if (selectionRects.count == 0) {
    return [self caretRectForPosition:range.start];
  }
  return selectionRects.firstObject.rect;
}

- (CGRect)caretRectForPosition:(UITextPosition *)position
{
  NSTextStorage *textStorage = [self _selectionTextStorage];
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSUInteger visibleEnd = layoutManager != nil ? [self _visibleTextEndInLayoutManager:layoutManager] : 0;
  if (visibleEnd == 0) {
    return CGRectZero;
  }

  // A position in text that does not draw gets the caret at the end of the visible text.
  NSUInteger offset = MIN(RCTParagraphTextOffset(position), visibleEnd);
  BOOL atEnd = offset == visibleEnd;
  CGRect caretRect;
  if (atEnd && visibleEnd == textStorage.length && !CGRectIsEmpty(layoutManager.extraLineFragmentRect)) {
    // The text ends with a line break, so the end is on the empty last line. Its used rect has the aligned position.
    CGRect lineRect = layoutManager.extraLineFragmentRect;
    caretRect =
        CGRectMake(layoutManager.extraLineFragmentUsedRect.origin.x, lineRect.origin.y, 2, lineRect.size.height);
  } else {
    // The caret goes on the leading side of the character at `offset`, or on the trailing side of the last
    // visible character.
    NSUInteger glyphIndex = [layoutManager glyphIndexForCharacterAtIndex:atEnd ? visibleEnd - 1 : offset];
    CGRect lineRect = [layoutManager lineFragmentRectForGlyphAtIndex:glyphIndex effectiveRange:nullptr];
    CGRect glyphRect = RCTGlyphRect(layoutManager, glyphIndex);
    BOOL rightToLeft = RCTGlyphIsRightToLeft(layoutManager, glyphIndex);
    CGFloat x = atEnd != rightToLeft ? CGRectGetMaxX(glyphRect) : CGRectGetMinX(glyphRect);
    caretRect = CGRectMake(x, lineRect.origin.y, 2, lineRect.size.height);
  }
  return CGRectOffset(caretRect, self.textLayoutFrame.origin.x, self.textLayoutFrame.origin.y);
}

- (NSArray<UITextSelectionRect *> *)selectionRectsForRange:(UITextRange *)range
{
  NSTextStorage *textStorage = [self _selectionTextStorage];
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  if (layoutManager == nil) {
    return @[];
  }

  NSRange characterRange = [self _clampedRange:range];
  if (characterRange.length == 0) {
    return @[];
  }

  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;
  NSRange glyphRange = NSIntersectionRange(
      [layoutManager glyphRangeForCharacterRange:characterRange actualCharacterRange:nullptr],
      [self _visibleGlyphRangeInLayoutManager:layoutManager]);
  if (glyphRange.length == 0) {
    return @[];
  }

  // Get the rects line by line: for a range across lines, TextKit merges the rects of full lines into one. With the
  // full selection as the selected range, a line that the selection continues after highlights to its end, as in
  // UITextView.
  NSMutableArray<NSValue *> *lineGlyphRanges = [NSMutableArray new];
  [layoutManager enumerateLineFragmentsForGlyphRange:glyphRange
                                          usingBlock:^(
                                              __unused CGRect lineRect,
                                              __unused CGRect usedRect,
                                              __unused NSTextContainer *container,
                                              NSRange lineGlyphRange,
                                              __unused BOOL *stop) {
                                            NSRange lineSelection = NSIntersectionRange(lineGlyphRange, glyphRange);
                                            if (lineSelection.length > 0) {
                                              [lineGlyphRanges addObject:[NSValue valueWithRange:lineSelection]];
                                            }
                                          }];

  CGPoint origin = self.textLayoutFrame.origin;
  NSMutableArray<NSValue *> *rects = [NSMutableArray new];
  NSMutableArray<NSNumber *> *lineDirections = [NSMutableArray new];
  for (NSValue *lineGlyphRange in lineGlyphRanges) {
    NSRange lineSelection = lineGlyphRange.rangeValue;
    NSWritingDirection lineDirection = [self
        _baseWritingDirectionAtCharacterIndex:[layoutManager characterIndexForGlyphAtIndex:lineSelection.location]];
    [layoutManager
        enumerateEnclosingRectsForGlyphRange:lineSelection
                    withinSelectedGlyphRange:glyphRange
                             inTextContainer:textContainer
                                  usingBlock:^(CGRect rect, __unused BOOL *stop) {
                                    [rects addObject:[NSValue valueWithCGRect:CGRectOffset(rect, origin.x, origin.y)]];
                                    [lineDirections addObject:@(lineDirection)];
                                  }];
  }
  if (rects.count == 0) {
    return @[];
  }

  // As UITextView does, give the highlight in rects that contain no start or end, and the start and the end in
  // zero-width rects at the caret positions. UIKit puts the selection handles on those. The caret handles bidirectional
  // text, text that does not draw, and the empty line after a final line break.
  NSMutableArray<UITextSelectionRect *> *selectionRects = [NSMutableArray arrayWithCapacity:rects.count + 2];
  for (NSUInteger index = 0; index < rects.count; index++) {
    [selectionRects addObject:[[RCTParagraphTextSelectionRect alloc]
                                      initWithRect:rects[index].CGRectValue
                                  writingDirection:(NSWritingDirection)lineDirections[index].integerValue
                                     containsStart:NO
                                       containsEnd:NO]];
  }
  CGRect startCaretRect =
      [self caretRectForPosition:[RCTParagraphTextPosition positionWithOffset:characterRange.location]];
  CGRect endCaretRect =
      [self caretRectForPosition:[RCTParagraphTextPosition positionWithOffset:NSMaxRange(characterRange)]];
  NSUInteger lastGlyphIndex = NSMaxRange(glyphRange) - 1;
  NSUInteger lastCharacterIndex = [layoutManager characterIndexForGlyphAtIndex:lastGlyphIndex];
  BOOL endsWithLineBreak =
      [NSCharacterSet.newlineCharacterSet characterIsMember:[textStorage.string characterAtIndex:lastCharacterIndex]];
  if (!endsWithLineBreak && NSMaxRange(characterRange) < [self _visibleTextEndInLayoutManager:layoutManager]) {
    // The caret goes before the character after the range. In bidirectional text, that character can be far from the
    // range on the same line. Then put the end on the trailing side of the last selected glyph. When the next
    // character is on the next line, keep the end there, as UITextView does.
    NSRange lastLineGlyphRange;
    CGRect lineRect = [layoutManager lineFragmentRectForGlyphAtIndex:lastGlyphIndex effectiveRange:&lastLineGlyphRange];
    NSUInteger nextGlyphIndex = [layoutManager glyphIndexForCharacterAtIndex:NSMaxRange(characterRange)];
    if (NSLocationInRange(nextGlyphIndex, lastLineGlyphRange)) {
      CGRect glyphRect = RCTGlyphRect(layoutManager, lastGlyphIndex);
      CGFloat x =
          RCTGlyphIsRightToLeft(layoutManager, lastGlyphIndex) ? CGRectGetMinX(glyphRect) : CGRectGetMaxX(glyphRect);
      endCaretRect = CGRectMake(x + origin.x, lineRect.origin.y + origin.y, 0, lineRect.size.height);
    }
  }
  startCaretRect.size.width = 0;
  endCaretRect.size.width = 0;
  [selectionRects addObject:[[RCTParagraphTextSelectionRect alloc]
                                    initWithRect:startCaretRect
                                writingDirection:RCTGlyphWritingDirection(layoutManager, glyphRange.location)
                                   containsStart:YES
                                     containsEnd:NO]];
  [selectionRects addObject:[[RCTParagraphTextSelectionRect alloc]
                                    initWithRect:endCaretRect
                                writingDirection:RCTGlyphWritingDirection(layoutManager, lastGlyphIndex)
                                   containsStart:NO
                                     containsEnd:YES]];
  return selectionRects;
}

- (NSUInteger)_characterIndexForPoint:(CGPoint)point fraction:(CGFloat *)fraction
{
  NSTextStorage *textStorage = [self _selectionTextStorage];
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;
  CGPoint containerPoint =
      CGPointMake(point.x - self.textLayoutFrame.origin.x, point.y - self.textLayoutFrame.origin.y);
  return [layoutManager characterIndexForPoint:containerPoint
                               inTextContainer:textContainer
      fractionOfDistanceBetweenInsertionPoints:fraction];
}

- (nullable UITextPosition *)closestPositionToPoint:(CGPoint)point
{
  NSTextStorage *textStorage = [self _selectionTextStorage];
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSUInteger visibleEnd = layoutManager != nil ? [self _visibleTextEndInLayoutManager:layoutManager] : 0;
  if (visibleEnd == 0) {
    return [RCTParagraphTextPosition positionWithOffset:0];
  }

  CGFloat fraction = 0;
  NSUInteger index = [self _characterIndexForPoint:point fraction:&fraction];
  if (index < visibleEnd && fraction > 0.5) {
    index = NSMaxRange([textStorage.string rangeOfComposedCharacterSequenceAtIndex:index]);
  }
  return [RCTParagraphTextPosition positionWithOffset:MIN(index, visibleEnd)];
}

- (nullable UITextPosition *)closestPositionToPoint:(CGPoint)point withinRange:(UITextRange *)range
{
  NSRange characterRange = [self _clampedRange:range];
  NSUInteger offset = RCTParagraphTextOffset([self closestPositionToPoint:point]);
  offset = MIN(MAX(offset, characterRange.location), NSMaxRange(characterRange));
  return [RCTParagraphTextPosition positionWithOffset:offset];
}

- (nullable UITextRange *)characterRangeAtPoint:(CGPoint)point
{
  NSTextStorage *textStorage = [self _selectionTextStorage];
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSUInteger visibleEnd = layoutManager != nil ? [self _visibleTextEndInLayoutManager:layoutManager] : 0;
  if (visibleEnd == 0) {
    return nil;
  }

  NSUInteger index = MIN([self _characterIndexForPoint:point fraction:nullptr], visibleEnd - 1);
  return [RCTParagraphTextRange rangeWithRange:[textStorage.string rangeOfComposedCharacterSequenceAtIndex:index]];
}

@end

@implementation RCTPartialSelectionSelectableParagraphComponentView

+ (ComponentDescriptorProvider)componentDescriptorProvider
{
  return concreteComponentDescriptorProvider<SelectableParagraphComponentDescriptor>();
}

@end

#endif // !TARGET_OS_TV
