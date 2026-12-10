/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTParagraphComponentView.h"
#import "RCTParagraphComponentAccessibilityProvider.h"

#import <MobileCoreServices/UTCoreTypes.h>
#import <react/featureflags/ReactNativeFeatureFlags.h>
#import <react/renderer/components/text/ParagraphComponentDescriptor.h>
#import <react/renderer/components/text/ParagraphProps.h>
#import <react/renderer/components/text/ParagraphState.h>
#import <react/renderer/components/text/RawTextComponentDescriptor.h>
#import <react/renderer/components/text/TextComponentDescriptor.h>
#import <react/renderer/textlayoutmanager/RCTAttributedTextUtils.h>
#import <react/renderer/textlayoutmanager/RCTTextLayoutManager.h>
#import <react/renderer/textlayoutmanager/TextLayoutManager.h>
#import <react/utils/ManagedObjectWrapper.h>

#import "RCTConversions.h"
#import "RCTFabricComponentsPlugins.h"

using namespace facebook::react;

@interface RCTTextLayoutManager (RCTParagraphComponentViewPrivate)

- (CGRect)drawingFrameForAttributedString:(const facebook::react::AttributedString &)attributedString
                      paragraphAttributes:(facebook::react::ParagraphAttributes)paragraphAttributes
                                    frame:(CGRect)frame
                           containerFrame:(CGRect *)containerFrame;

- (NSTextStorage *)laidOutTextStorageForAttributedString:(const facebook::react::AttributedString &)attributedString
                                     paragraphAttributes:(facebook::react::ParagraphAttributes)paragraphAttributes
                                                   frame:(CGRect)frame;

@end

static BOOL RCTAttributedStringHasAttachments(const AttributedString &attributedString)
{
  for (const auto &fragment : attributedString.getFragments()) {
    if (fragment.isAttachment()) {
      return YES;
    }
  }
  return NO;
}

// ParagraphTextView is an auxiliary view we set as contentView so the drawing
// can happen on top of the layers manipulated by RCTViewComponentView (the parent view)
@interface RCTParagraphTextView : UIView

@property (nonatomic) ParagraphShadowNode::ConcreteState::Shared state;
@property (nonatomic) ParagraphAttributes paragraphAttributes;
@property (nonatomic) LayoutMetrics layoutMetrics;
@property (nonatomic) CGRect drawingFrame;

@end

#if !TARGET_OS_TV
// The paragraph view adopts `UITextInput` (non-editable) so that `UITextInteraction` can give selectable text the
// system selection UI: word selection, handles, loupe, highlight, and the standard edit menu.
@interface RCTParagraphComponentView () <UITextInput>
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

@end

@interface RCTParagraphTextSelectionRect : UITextSelectionRect
@end

@implementation RCTParagraphTextSelectionRect {
  CGRect _rect;
  BOOL _containsStart;
  BOOL _containsEnd;
}

- (instancetype)initWithRect:(CGRect)rect containsStart:(BOOL)containsStart containsEnd:(BOOL)containsEnd
{
  if (self = [super init]) {
    _rect = rect;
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
  return NSWritingDirectionNatural;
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
#else
@interface RCTParagraphComponentView ()
@end
#endif

@implementation RCTParagraphComponentView {
  ParagraphAttributes _paragraphAttributes;
  RCTParagraphComponentAccessibilityProvider *_accessibilityProvider;
  RCTParagraphTextView *_textView;
  CGRect _textLayoutFrame;
#if !TARGET_OS_TV
  UITextInteraction *_textInteraction;
  id<UITextInputTokenizer> _tokenizer;
  // Laid out like the drawn text; built on first use while the text is selectable.
  NSTextStorage *_selectionTextStorage;
  // `location` is `NSNotFound` when nothing is selected.
  NSRange _selectedRange;
  UIView *_emptyInputView;
#endif
}

- (instancetype)initWithFrame:(CGRect)frame
{
  if (self = [super initWithFrame:frame]) {
    _props = ParagraphShadowNode::defaultSharedProps();

    self.opaque = NO;
    _textView = [RCTParagraphTextView new];
    _textView.backgroundColor = UIColor.clearColor;
    _textView.drawingFrame = self.bounds;
    self.contentView = _textView;
#if !TARGET_OS_TV
    _selectedRange = NSMakeRange(NSNotFound, 0);
#endif
  }

  return self;
}

- (NSString *)description
{
  NSString *superDescription = [super description];

  // Cutting the last `>` character.
  if (superDescription.length > 0 && [superDescription characterAtIndex:superDescription.length - 1] == '>') {
    superDescription = [superDescription substringToIndex:superDescription.length - 1];
  }

  return [NSString stringWithFormat:@"%@; attributedText = %@>", superDescription, self.attributedText];
}

- (NSAttributedString *_Nullable)attributedText
{
  if (!_textView.state) {
    return nil;
  }

  return RCTNSAttributedStringFromAttributedString(_textView.state->getData().attributedString);
}

#pragma mark - RCTComponentViewProtocol

+ (ComponentDescriptorProvider)componentDescriptorProvider
{
  return concreteComponentDescriptorProvider<ParagraphComponentDescriptor>();
}

+ (std::vector<facebook::react::ComponentDescriptorProvider>)supplementalComponentDescriptorProviders
{
  return {
      concreteComponentDescriptorProvider<RawTextComponentDescriptor>(),
      concreteComponentDescriptorProvider<TextComponentDescriptor>()};
}

- (void)updateProps:(const Props::Shared &)props oldProps:(const Props::Shared &)oldProps
{
  const auto &oldParagraphProps = static_cast<const ParagraphProps &>(*_props);
  const auto &newParagraphProps = static_cast<const ParagraphProps &>(*props);

  _paragraphAttributes = newParagraphProps.paragraphAttributes;
  _textView.paragraphAttributes = _paragraphAttributes;

  if (newParagraphProps.isSelectable != oldParagraphProps.isSelectable) {
    if (newParagraphProps.isSelectable) {
      [self enableContextMenu];
    } else {
      [self disableContextMenu];
    }
  }

  [super updateProps:props oldProps:oldProps];
}

- (void)updateState:(const State::Shared &)state oldState:(const State::Shared &)oldState
{
  auto newState = std::static_pointer_cast<const ParagraphShadowNode::ConcreteState>(state);
  // A relayout yields a new state even for unchanged text (the attributed
  // string records fragment layout metrics); redraw only when content or
  // paragraph attributes changed. Attachments are sized from those metrics.
  BOOL needsDisplay = YES;
  if (newState && _textView.state) {
    const auto &newData = newState->getData();
    // Compare with the state the view last drew, which recycling can make differ from `oldState`.
    const auto &oldData = _textView.state->getData();
    needsDisplay = !newData.attributedString.isContentEqual(oldData.attributedString) ||
        newData.paragraphAttributes != oldData.paragraphAttributes ||
        RCTAttributedStringHasAttachments(newData.attributedString);
  }
  _textView.state = newState;
  if (needsDisplay) {
    [_textView setNeedsDisplay];
#if !TARGET_OS_TV
    [self _textContentDidChange];
#endif
  }

  // If the attributed string has changed, we need to notify the accessibility system that something changed,
  // otherwise it may hold on to stale values (this happens most often when an element is updated async)
  // https://github.com/react/react-native/issues/58145
  if (state && oldState) {
    const auto &newData = std::static_pointer_cast<const ParagraphShadowNode::ConcreteState>(state)->getData();
    const auto &oldData = std::static_pointer_cast<const ParagraphShadowNode::ConcreteState>(oldState)->getData();
    if (!newData.attributedString.isContentEqual(oldData.attributedString)) {
      // Changes inside a hidden subtree must not interrupt VoiceOver on visible content.
      UIView *view = self;
      while (view != nil) {
        if (view.accessibilityElementsHidden) {
          return;
        }
        view = view.superview;
      }
      UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification, nil);
    }
  }
}

- (void)updateLayoutMetrics:(const LayoutMetrics &)layoutMetrics
           oldLayoutMetrics:(const LayoutMetrics &)oldLayoutMetrics
{
  // Drawing depends on size, content frame and scale, not on position.
  BOOL needsDisplay = _layoutMetrics.frame.size != layoutMetrics.frame.size ||
      _layoutMetrics.getContentFrame() != layoutMetrics.getContentFrame() ||
      _layoutMetrics.pointScaleFactor != layoutMetrics.pointScaleFactor;

  // Using stored `_layoutMetrics` as `oldLayoutMetrics` here to avoid
  // re-applying individual sub-values which weren't changed.
  [super updateLayoutMetrics:layoutMetrics oldLayoutMetrics:_layoutMetrics];
  _textView.layoutMetrics = _layoutMetrics;
  if (needsDisplay) {
    [_textView setNeedsDisplay];
  }
}

- (void)finalizeUpdates:(RNComponentViewUpdateMask)updateMask
{
  [super finalizeUpdates:updateMask];
  if ((updateMask & (RNComponentViewUpdateMaskState | RNComponentViewUpdateMaskLayoutMetrics)) != 0) {
    [self _updateTextViewFrame];
#if !TARGET_OS_TV
    [self _textLayoutDidChange];
#endif
  }
}

- (void)prepareForRecycle
{
  [super prepareForRecycle];
  _textView.state = nullptr;
  _accessibilityProvider = nil;
#if !TARGET_OS_TV
  [self _clearSelection];
  _selectionTextStorage = nil;
  if (self.isFirstResponder) {
    [self resignFirstResponder];
  }
#endif
}

- (void)_updateTextViewFrame
{
  CGRect textViewFrame = self.bounds;
  CGRect drawingFrame = RCTCGRectFromRect(_layoutMetrics.getContentFrame());

  // Lay out the text in the size the paragraph has in the shadow tree rather than in the current frame, which
  // LayoutAnimation interpolates. Otherwise, line breaks change on every frame and words jump between lines.
  // The text view clips the text to the current bounds.
  if (_textView.state) {
    drawingFrame.size = RCTCGSizeFromSize(_textView.state->getData().layoutSize);
  }

  if (ReactNativeFeatureFlags::enableIOSCompressedTextFrameAdjustment() && _textView.state &&
      drawingFrame.size.height > 0) {
    const auto &stateData = _textView.state->getData();
    auto textLayoutManager = stateData.layoutManager.lock();
    if (textLayoutManager) {
      RCTTextLayoutManager *nativeTextLayoutManager =
          (RCTTextLayoutManager *)unwrapManagedObject(textLayoutManager->getNativeTextLayoutManager());
      CGRect drawingContainerFrame = drawingFrame;
      drawingFrame = [nativeTextLayoutManager drawingFrameForAttributedString:stateData.attributedString
                                                          paragraphAttributes:_paragraphAttributes
                                                                        frame:drawingFrame
                                                               containerFrame:&drawingContainerFrame];
      textViewFrame = CGRectUnion(textViewFrame, drawingContainerFrame);
    }
  }

  _textLayoutFrame = drawingFrame;
  _textView.frame = textViewFrame;
  _textView.drawingFrame = CGRectOffset(drawingFrame, -textViewFrame.origin.x, -textViewFrame.origin.y);
}

#pragma mark - Accessibility

- (NSString *)accessibilityLabel
{
  NSString *label = super.accessibilityLabel;
  if ([label length] > 0) {
    return label;
  }
  return self.attributedText.string;
}

- (NSString *)accessibilityLabelForCoopting
{
  return self.accessibilityLabel;
}

- (BOOL)isAccessibilityElement
{
  // All accessibility functionality of the component is implemented in `accessibilityElements` method below.
  // Hence to avoid calling all other methods from `UIAccessibilityContainer` protocol (most of them have default
  // implementations), we return here `NO`.
  return NO;
}

- (NSArray *)accessibilityElements
{
  const auto &paragraphProps = static_cast<const ParagraphProps &>(*_props);

  // If the component is not `accessible`, we return an empty array.
  // We do this because logically all nested <Text> components represent the content of the <Paragraph> component;
  // in other words, all nested <Text> components individually have no sense without the <Paragraph>.
  if (!_textView.state || !paragraphProps.accessible) {
    return [NSArray new];
  }

  auto &data = _textView.state->getData();

  if (![_accessibilityProvider isUpToDate:data.attributedString]) {
    auto textLayoutManager = data.layoutManager.lock();
    if (textLayoutManager) {
      RCTTextLayoutManager *nativeTextLayoutManager =
          (RCTTextLayoutManager *)unwrapManagedObject(textLayoutManager->getNativeTextLayoutManager());
      CGRect frame = _textLayoutFrame;
      _accessibilityProvider =
          [[RCTParagraphComponentAccessibilityProvider alloc] initWithString:data.attributedString
                                                               layoutManager:nativeTextLayoutManager
                                                         paragraphAttributes:data.paragraphAttributes
                                                                       frame:frame
                                                                        view:self];
    }
  }

  NSArray<UIAccessibilityElement *> *elements = _accessibilityProvider.accessibilityElements;
  if ([elements count] > 0) {
    elements[0].isAccessibilityElement =
        elements[0].accessibilityTraits & UIAccessibilityTraitLink || ![self isAccessibilityCoopted];
  }
  return elements;
}

- (BOOL)isAccessibilityCoopted
{
  UIView *ancestor = self.superview;
  NSMutableSet<UIView *> *cooptingCandidates = [NSMutableSet new];
  while (ancestor) {
    if ([ancestor isKindOfClass:[RCTViewComponentView class]]) {
      if ([((RCTViewComponentView *)ancestor) accessibilityLabelForCoopting]) {
        // We found a label above us. That would be coopted before we would be
        return NO;
      } else if ([((RCTViewComponentView *)ancestor) wantsToCooptLabel]) {
        // We found an view that is looking to coopt a label below it
        [cooptingCandidates addObject:ancestor];
      }

      NSArray *elements = ancestor.accessibilityElements;
      if ([elements count] > 0 && [cooptingCandidates count] > 0) {
        for (NSObject *element in elements) {
          if ([element isKindOfClass:[UIView class]] && [cooptingCandidates containsObject:((UIView *)element)]) {
            return YES;
          }
        }
      }
    } else if (![ancestor isKindOfClass:[RCTViewComponentView class]] && ancestor.accessibilityLabel) {
      // Same as above, for UIView case. Cannot call this on RCTViewComponentView
      // as it is recursive and quite expensive.
      return NO;
    }
    ancestor = ancestor.superview;
  }

  return NO;
}

- (UIAccessibilityTraits)accessibilityTraits
{
  return [super accessibilityTraits] | UIAccessibilityTraitStaticText;
}

#pragma mark - RCTTouchableComponentViewProtocol

- (SharedTouchEventEmitter)touchEventEmitterAtPoint:(CGPoint)point
{
  const auto &state = _textView.state;
  if (!state) {
    return _eventEmitter;
  }

  const auto &stateData = state->getData();
  auto textLayoutManager = stateData.layoutManager.lock();

  if (!textLayoutManager) {
    return _eventEmitter;
  }

  RCTTextLayoutManager *nativeTextLayoutManager =
      (RCTTextLayoutManager *)unwrapManagedObject(textLayoutManager->getNativeTextLayoutManager());
  CGRect frame = _textLayoutFrame;

  auto eventEmitter = [nativeTextLayoutManager getEventEmitterWithAttributeString:stateData.attributedString
                                                              paragraphAttributes:_paragraphAttributes
                                                                            frame:frame
                                                                          atPoint:point];

  if (!eventEmitter) {
    return _eventEmitter;
  }

  assert(std::dynamic_pointer_cast<const TouchEventEmitter>(eventEmitter));
  return std::static_pointer_cast<const TouchEventEmitter>(eventEmitter);
}

#pragma mark - Text Selection

#if !TARGET_OS_TV
- (void)enableContextMenu
{
  _textInteraction = [UITextInteraction textInteractionForMode:UITextInteractionModeNonEditable];
  _textInteraction.textInput = self;
  [self addInteraction:_textInteraction];
}

- (void)disableContextMenu
{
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

- (void)_textContentDidChange
{
  _selectionTextStorage = nil;
  [self _clearSelection];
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
  if (_selectionTextStorage == nil && _textView.state) {
    const auto &stateData = _textView.state->getData();
    auto textLayoutManager = stateData.layoutManager.lock();
    if (textLayoutManager) {
      RCTTextLayoutManager *nativeTextLayoutManager =
          (RCTTextLayoutManager *)unwrapManagedObject(textLayoutManager->getNativeTextLayoutManager());
      _selectionTextStorage = [nativeTextLayoutManager laidOutTextStorageForAttributedString:stateData.attributedString
                                                                         paragraphAttributes:_paragraphAttributes
                                                                                       frame:_textLayoutFrame];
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

#pragma mark - UIResponder

- (BOOL)canBecomeFirstResponder
{
  const auto &paragraphProps = static_cast<const ParagraphProps &>(*_props);
  return paragraphProps.isSelectable;
}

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
  if (@available(iOS 18.0, *)) {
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
  _selectedRange = selectedTextRange ? [self _clampedRange:selectedTextRange] : NSMakeRange(NSNotFound, 0);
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
    _tokenizer = [[UITextInputStringTokenizer alloc] initWithTextInput:self];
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
  NSUInteger offset = MIN(RCTParagraphTextOffset(position), [self _textLength]);
  switch (direction) {
    case UITextLayoutDirectionLeft:
    case UITextLayoutDirectionUp:
      return [RCTParagraphTextRange rangeWithRange:NSMakeRange(0, offset)];
    case UITextLayoutDirectionRight:
    case UITextLayoutDirectionDown:
      return [RCTParagraphTextRange rangeWithRange:NSMakeRange(offset, [self _textLength] - offset)];
  }
  return nil;
}

- (NSWritingDirection)baseWritingDirectionForPosition:(UITextPosition *)position
                                          inDirection:(UITextStorageDirection)direction
{
  return NSWritingDirectionNatural;
}

- (void)setBaseWritingDirection:(NSWritingDirection)writingDirection forRange:(UITextRange *)range
{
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
  NSUInteger length = textStorage.length;
  if (length == 0) {
    return CGRectZero;
  }

  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;
  NSUInteger offset = MIN(RCTParagraphTextOffset(position), length);

  // The caret goes before the character at `offset`, or after the last character at the end of the text.
  BOOL atEnd = offset == length;
  NSUInteger glyphIndex = [layoutManager glyphIndexForCharacterAtIndex:atEnd ? length - 1 : offset];
  CGRect lineRect = [layoutManager lineFragmentRectForGlyphAtIndex:glyphIndex effectiveRange:nullptr];
  CGFloat x;
  if (atEnd) {
    CGRect glyphRect = [layoutManager boundingRectForGlyphRange:NSMakeRange(glyphIndex, 1)
                                                inTextContainer:textContainer];
    x = CGRectGetMaxX(glyphRect);
  } else {
    x = lineRect.origin.x + [layoutManager locationForGlyphAtIndex:glyphIndex].x;
  }

  CGRect caretRect = CGRectMake(x, lineRect.origin.y, 2, lineRect.size.height);
  return CGRectOffset(caretRect, _textLayoutFrame.origin.x, _textLayoutFrame.origin.y);
}

- (NSArray<UITextSelectionRect *> *)selectionRectsForRange:(UITextRange *)range
{
  NSTextStorage *textStorage = [self _selectionTextStorage];
  if (textStorage == nil) {
    return @[];
  }

  NSRange characterRange = [self _clampedRange:range];
  if (characterRange.length == 0) {
    return @[];
  }

  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;
  NSRange glyphRange = [layoutManager glyphRangeForCharacterRange:characterRange actualCharacterRange:nullptr];

  NSMutableArray<NSValue *> *rects = [NSMutableArray new];
  CGPoint origin = _textLayoutFrame.origin;
  [layoutManager
      enumerateEnclosingRectsForGlyphRange:glyphRange
                  withinSelectedGlyphRange:glyphRange
                           inTextContainer:textContainer
                                usingBlock:^(CGRect rect, __unused BOOL *stop) {
                                  [rects addObject:[NSValue valueWithCGRect:CGRectOffset(rect, origin.x, origin.y)]];
                                }];

  NSMutableArray<UITextSelectionRect *> *selectionRects = [NSMutableArray arrayWithCapacity:rects.count];
  [rects enumerateObjectsUsingBlock:^(NSValue *rect, NSUInteger index, __unused BOOL *stop) {
    [selectionRects addObject:[[RCTParagraphTextSelectionRect alloc] initWithRect:rect.CGRectValue
                                                                    containsStart:index == 0
                                                                      containsEnd:index == rects.count - 1]];
  }];
  return selectionRects;
}

- (NSUInteger)_characterIndexForPoint:(CGPoint)point fraction:(CGFloat *)fraction
{
  NSTextStorage *textStorage = [self _selectionTextStorage];
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;
  CGPoint containerPoint = CGPointMake(point.x - _textLayoutFrame.origin.x, point.y - _textLayoutFrame.origin.y);
  return [layoutManager characterIndexForPoint:containerPoint
                               inTextContainer:textContainer
      fractionOfDistanceBetweenInsertionPoints:fraction];
}

- (nullable UITextPosition *)closestPositionToPoint:(CGPoint)point
{
  NSTextStorage *textStorage = [self _selectionTextStorage];
  NSUInteger length = textStorage.length;
  if (length == 0) {
    return [RCTParagraphTextPosition positionWithOffset:0];
  }

  CGFloat fraction = 0;
  NSUInteger index = [self _characterIndexForPoint:point fraction:&fraction];
  if (index < length && fraction > 0.5) {
    index = NSMaxRange([textStorage.string rangeOfComposedCharacterSequenceAtIndex:index]);
  }
  return [RCTParagraphTextPosition positionWithOffset:MIN(index, length)];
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
  if (textStorage.length == 0) {
    return nil;
  }

  NSUInteger index = MIN([self _characterIndexForPoint:point fraction:nullptr], textStorage.length - 1);
  return [RCTParagraphTextRange rangeWithRange:[textStorage.string rangeOfComposedCharacterSequenceAtIndex:index]];
}
#else
- (void)enableContextMenu
{
}

- (void)disableContextMenu
{
}
#endif

@end

Class<RCTComponentViewProtocol> RCTParagraphCls(void)
{
  return RCTParagraphComponentView.class;
}

@implementation RCTParagraphTextView {
  CAShapeLayer *_highlightLayer;
}

- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event
{
  return nil;
}

- (void)drawRect:(CGRect)rect
{
  if (!_state) {
    return;
  }

  const auto &stateData = _state->getData();
  auto textLayoutManager = stateData.layoutManager.lock();
  if (!textLayoutManager) {
    return;
  }

  RCTTextLayoutManager *nativeTextLayoutManager =
      (RCTTextLayoutManager *)unwrapManagedObject(textLayoutManager->getNativeTextLayoutManager());

  CGRect frame = _drawingFrame;

  [nativeTextLayoutManager drawAttributedString:stateData.attributedString
                            paragraphAttributes:_paragraphAttributes
                                          frame:frame
                              drawHighlightPath:^(UIBezierPath *highlightPath) {
                                if (highlightPath) {
                                  if (!self->_highlightLayer) {
                                    self->_highlightLayer = [CAShapeLayer layer];
                                    self->_highlightLayer.fillColor = [UIColor colorWithWhite:0 alpha:0.25].CGColor;
                                    [self.layer addSublayer:self->_highlightLayer];
                                  }
                                  self->_highlightLayer.position = frame.origin;
                                  self->_highlightLayer.path = highlightPath.CGPath;
                                } else {
                                  [self->_highlightLayer removeFromSuperlayer];
                                  self->_highlightLayer = nil;
                                }
                              }];
}

@end
