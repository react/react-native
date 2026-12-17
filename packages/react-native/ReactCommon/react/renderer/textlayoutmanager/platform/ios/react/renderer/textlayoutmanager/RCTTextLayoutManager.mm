/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTTextLayoutManager.h"

#import <array>
#import <cmath>
#import <list>
#import <mutex>
#import <optional>
#import <unordered_map>

#import "RCTAttributedTextUtils.h"

#import <React/NSTextStorage+FontScaling.h>
#import <React/RCTUtils.h>
#import <react/featureflags/ReactNativeFeatureFlags.h>
#import <react/renderer/textlayoutmanager/TextMeasurementRounding.h>
#import <react/utils/ManagedObjectWrapper.h>
#import <react/utils/SimpleThreadSafeCache.h>
#import <react/utils/hash_combine.h>

using namespace facebook::react;

/*
 * The text storage that `RCTTextLayoutManager` lays text out with.
 *
 * `NSTextStorage` posts `NSTextStorageWillProcessEditingNotification` and `NSTextStorageDidProcessEditingNotification`
 * to the default notification center for every edit, including the one that gives it its text. The thread that posts
 * a notification waits for every observer that asked for delivery on the main queue. Text is measured on the
 * JavaScript thread, and the main thread blocks on the JavaScript thread while it flushes an event synchronously, so
 * one such observer anywhere in the app can make the two threads wait for each other.
 *
 * This storage posts no notification and calls no delegate when it processes an edit. It invalidates the attributes
 * of the edited range and tells its layout managers about the edit. `RCTTextLayoutManager` sets no text storage
 * delegate.
 */
@interface RCTNonNotifyingTextStorage : NSTextStorage
@end

@implementation RCTNonNotifyingTextStorage {
  NSMutableAttributedString *_contents;
}

- (instancetype)init
{
  if (self = [super init]) {
    _contents = [NSMutableAttributedString new];
  }
  return self;
}

- (instancetype)initWithAttributedString:(NSAttributedString *)attributedString
{
  if (self = [self init]) {
    [self replaceCharactersInRange:NSMakeRange(0, 0) withAttributedString:attributedString];
  }
  return self;
}

- (NSString *)string
{
  return _contents.string;
}

- (NSDictionary<NSAttributedStringKey, id> *)attributesAtIndex:(NSUInteger)location effectiveRange:(NSRangePointer)range
{
  return [_contents attributesAtIndex:location effectiveRange:range];
}

- (void)replaceCharactersInRange:(NSRange)range withString:(NSString *)string
{
  [_contents replaceCharactersInRange:range withString:string];
  [self edited:NSTextStorageEditedCharacters
               range:range
      changeInLength:(NSInteger)string.length - (NSInteger)range.length];
}

- (void)replaceCharactersInRange:(NSRange)range withAttributedString:(NSAttributedString *)attributedString
{
  [_contents replaceCharactersInRange:range withAttributedString:attributedString];
  [self edited:NSTextStorageEditedCharacters | NSTextStorageEditedAttributes
               range:range
      changeInLength:(NSInteger)attributedString.length - (NSInteger)range.length];
}

- (void)setAttributes:(NSDictionary<NSAttributedStringKey, id> *)attributes range:(NSRange)range
{
  [_contents setAttributes:attributes range:range];
  [self edited:NSTextStorageEditedAttributes range:range changeInLength:0];
}

- (void)addAttribute:(NSAttributedStringKey)name value:(id)value range:(NSRange)range
{
  [_contents addAttribute:name value:value range:range];
  [self edited:NSTextStorageEditedAttributes range:range changeInLength:0];
}

- (void)removeAttribute:(NSAttributedStringKey)name range:(NSRange)range
{
  [_contents removeAttribute:name range:range];
  [self edited:NSTextStorageEditedAttributes range:range changeInLength:0];
}

- (void)processEditing
{
  NSRange editedRange = self.editedRange;
  [self invalidateAttributesInRange:editedRange];

  for (NSLayoutManager *layoutManager in self.layoutManagers) {
    [layoutManager processEditingForTextStorage:self
                                         edited:self.editedMask
                                          range:editedRange
                                 changeInLength:self.changeInLength
                               invalidatedRange:self.editedRange];
  }
}

@end

namespace {

/*
 * The bounds of the glyphs of text laid out in a frame of `frameSize`, as drawingFrameForAttributedString: needs them.
 */
struct RCTTextGlyphBounds {
  CGSize frameSize;
  CGRect glyphBounds;
};

/*
 * Laid-out text storages waiting to be drawn. Each one is handed out once, so that only one thread uses a text
 * storage at a time, and the oldest are evicted first.
 */
class RCTTextLayoutPool {
 public:
  void add(
      const AttributedString &attributedString,
      const ParagraphAttributes &paragraphAttributes,
      CGSize size,
      NSTextStorage *textStorage,
      std::optional<RCTTextGlyphBounds> glyphBounds = std::nullopt)
  {
    Entry entry{
        .hash = hash_combine(attributedString, paragraphAttributes),
        .attributedString = attributedString,
        .paragraphAttributes = paragraphAttributes,
        .size = size,
        .textStorage = textStorage,
        .glyphBounds = glyphBounds};

    std::lock_guard<std::mutex> lock(mutex_);
    entries_.push_back(std::move(entry));
    index_.emplace(entries_.back().hash, std::prev(entries_.end()));
    if (entries_.size() > kCapacity) {
      erase(entries_.begin());
    }
  }

  NSTextStorage *_Nullable take(
      const AttributedString &attributedString,
      const ParagraphAttributes &paragraphAttributes,
      CGSize size,
      CGFloat tolerance)
  {
    auto hash = hash_combine(attributedString, paragraphAttributes);

    std::lock_guard<std::mutex> lock(mutex_);
    auto [begin, end] = index_.equal_range(hash);
    for (auto it = begin; it != end; ++it) {
      const auto &entry = *it->second;
      if (std::fabs(entry.size.width - size.width) <= tolerance &&
          std::fabs(entry.size.height - size.height) <= tolerance && entry.paragraphAttributes == paragraphAttributes &&
          entry.attributedString == attributedString) {
        NSTextStorage *textStorage = entry.textStorage;
        erase(it->second);
        return textStorage;
      }
    }
    return nil;
  }

  /*
   * Returns the glyph bounds stored with a text storage for a frame of `frameSize`, and leaves the text storage in
   * the pool.
   */
  std::optional<CGRect> glyphBounds(
      const AttributedString &attributedString,
      const ParagraphAttributes &paragraphAttributes,
      CGSize frameSize)
  {
    auto hash = hash_combine(attributedString, paragraphAttributes);

    std::lock_guard<std::mutex> lock(mutex_);
    auto [begin, end] = index_.equal_range(hash);
    for (auto it = begin; it != end; ++it) {
      const auto &entry = *it->second;
      if (entry.glyphBounds && CGSizeEqualToSize(entry.glyphBounds->frameSize, frameSize) &&
          entry.paragraphAttributes == paragraphAttributes && entry.attributedString == attributedString) {
        return entry.glyphBounds->glyphBounds;
      }
    }
    return std::nullopt;
  }

 private:
  static constexpr size_t kCapacity = 512;

  struct Entry {
    size_t hash;
    AttributedString attributedString;
    ParagraphAttributes paragraphAttributes;
    CGSize size;
    NSTextStorage *textStorage;
    std::optional<RCTTextGlyphBounds> glyphBounds;
  };

  void erase(std::list<Entry>::iterator entry)
  {
    auto [begin, end] = index_.equal_range(entry->hash);
    for (auto it = begin; it != end; ++it) {
      if (it->second == entry) {
        index_.erase(it);
        break;
      }
    }
    entries_.erase(entry);
  }

  std::mutex mutex_;
  std::list<Entry> entries_;
  std::unordered_multimap<size_t, std::list<Entry>::iterator> index_;
};

} // namespace

@interface RCTTextLayoutManager () <NSLayoutManagerDelegate>
@end

@implementation RCTTextLayoutManager {
  SimpleThreadSafeCache<AttributedString, std::shared_ptr<void>, 256> _cache;
  RCTTextLayoutPool _measuredLayouts;
  RCTTextLayoutPool _preparedLayouts;
}

static NSLineBreakMode RCTNSLineBreakModeFromEllipsizeMode(EllipsizeMode ellipsizeMode)
{
  switch (ellipsizeMode) {
    case EllipsizeMode::Clip:
      return NSLineBreakByClipping;
    case EllipsizeMode::Head:
      return NSLineBreakByTruncatingHead;
    case EllipsizeMode::Tail:
      return NSLineBreakByTruncatingTail;
    case EllipsizeMode::Middle:
      return NSLineBreakByTruncatingMiddle;
  }
}

// Whether `value` (nil for none) is the value of `key` across the whole of `range`.
static BOOL RCTAttributedStringHasAttributeThroughoutRange(
    NSAttributedString *attributedString,
    NSAttributedStringKey key,
    id _Nullable value,
    NSRange range)
{
  NSRange effectiveRange;
  id current = [attributedString attribute:key
                                   atIndex:range.location
                     longestEffectiveRange:&effectiveRange
                                   inRange:range];
  return NSEqualRanges(effectiveRange, range) && (current == value || [current isEqual:value]);
}

// Text is laid out with an unbounded height, as during measurement, so that lines and attachments end up where
// measurement placed them. A container clamped to the frame height makes TextKit squeeze the remaining content into
// the last line that fits. The paragraph view clips the drawing to its bounds.
static CGSize RCTTextLayoutSizeForFrameSize(CGSize frameSize, const ParagraphAttributes &paragraphAttributes)
{
  if (paragraphAttributes.adjustsFontSizeToFit) {
    // Font scaling shrinks the text until it fits the frame height.
    return frameSize;
  }
  return CGSize{frameSize.width, CGFLOAT_MAX};
}

// Grows `frame` so that glyphs that a line height squeezes past their line fragments aren't clipped.
static CGRect RCTDrawingFrameForGlyphBounds(CGRect frame, CGRect glyphBounds, CGRect *containerFrame)
{
  if (containerFrame != nullptr) {
    *containerFrame = frame;
  }
  if (CGRectIsNull(glyphBounds)) {
    return frame;
  }

  CGFloat glyphHeight = CGRectGetMaxY(glyphBounds) - MIN(glyphBounds.origin.y, 0);
  CGFloat drawingHeight = MAX(frame.size.height, glyphHeight);
  CGFloat extraHeight = drawingHeight - frame.size.height;

  CGRect localContainerFrame = frame;
  localContainerFrame.origin.y -= extraHeight / 2.0;
  localContainerFrame.size.height = drawingHeight;
  if (containerFrame != nullptr) {
    *containerFrame = localContainerFrame;
  }

  CGRect drawingFrame = frame;
  drawingFrame.size.height = drawingHeight;
  drawingFrame.origin.y = localContainerFrame.origin.y;
  if (glyphBounds.origin.y < 0) {
    drawingFrame.origin.y += (drawingHeight - glyphBounds.size.height) / 2.0 - glyphBounds.origin.y;
  }
  return drawingFrame;
}

// Whether every line of the laid-out `textStorage` fits in a text container `height` tall.
static BOOL RCTTextStorageLinesFitHeight(NSTextStorage *textStorage, CGFloat height)
{
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSRange glyphRange = [layoutManager glyphRangeForTextContainer:layoutManager.textContainers.firstObject];
  if (glyphRange.length == 0) {
    return YES;
  }
  CGRect lastLineRect = [layoutManager lineFragmentRectForGlyphAtIndex:NSMaxRange(glyphRange) - 1 effectiveRange:nil];
  return CGRectGetMaxY(lastLineRect) <= height;
}

- (TextMeasurement)measureNSAttributedString:(NSAttributedString *)attributedString
                         paragraphAttributes:(ParagraphAttributes)paragraphAttributes
                               layoutContext:(TextLayoutContext)layoutContext
                           layoutConstraints:(LayoutConstraints)layoutConstraints
{
  if (attributedString.length == 0) {
    // This is not really an optimization because that should be checked much earlier on the call stack.
    // Sometimes, very irregularly, measuring an empty string crashes/freezes iOS internal text infrastructure.
    // This is our last line of defense.
    return {};
  }

  // Only the maximum width is read here. TextLayoutManager::measure relies on that: its cache key leaves out the
  // minimum size and the maximum height.
  CGSize maximumSize = CGSize{layoutConstraints.maximumSize.width, CGFLOAT_MAX};
  NSTextStorage *textStorage = [self _textStorageAndLayoutManagerWithAttributesString:attributedString
                                                                  paragraphAttributes:paragraphAttributes
                                                                                 size:maximumSize];

  return [self _measureTextStorage:textStorage paragraphAttributes:paragraphAttributes layoutContext:layoutContext];
}

- (TextMeasurement)measureAttributedString:(const AttributedString &)attributedString
                       paragraphAttributes:(ParagraphAttributes)paragraphAttributes
                             layoutContext:(TextLayoutContext)layoutContext
                         layoutConstraints:(LayoutConstraints)layoutConstraints
{
  NSAttributedString *nsAttributedString = [self _nsAttributedStringFromAttributedString:attributedString];
  if (!ReactNativeFeatureFlags::enableIOSPreparedTextLayout() || nsAttributedString.length == 0 ||
      paragraphAttributes.adjustsFontSizeToFit || !std::isfinite(layoutConstraints.maximumSize.width)) {
    return [self measureNSAttributedString:nsAttributedString
                       paragraphAttributes:paragraphAttributes
                             layoutContext:layoutContext
                         layoutConstraints:layoutConstraints];
  }

  // The same layout as measureNSAttributedString:, kept for prepareAttributedStringForDrawing:.
  CGSize size = CGSize{layoutConstraints.maximumSize.width, CGFLOAT_MAX};
  NSTextStorage *textStorage = [self _textStorageAndLayoutManagerWithAttributesString:nsAttributedString
                                                                  paragraphAttributes:paragraphAttributes
                                                                                 size:size];
  TextMeasurement measurement = [self _measureTextStorage:textStorage
                                      paragraphAttributes:paragraphAttributes
                                            layoutContext:layoutContext];
  _measuredLayouts.add(attributedString, paragraphAttributes, size, textStorage);
  return measurement;
}

- (void)prepareAttributedStringForDrawing:(const AttributedString &)attributedString
                      paragraphAttributes:(ParagraphAttributes)paragraphAttributes
                                     size:(CGSize)size
{
  if (size.width <= 0 || size.height <= 0) {
    return;
  }

  CGSize layoutSize = RCTTextLayoutSizeForFrameSize(size, paragraphAttributes);
  // Yoga rounds the frame to the pixel grid, so it can be a fraction of a point off the width text was measured at.
  NSTextStorage *textStorage = _measuredLayouts.take(attributedString, paragraphAttributes, layoutSize, 0.5);
  if (textStorage == nil) {
    NSAttributedString *nsAttributedString = [self _nsAttributedStringFromAttributedString:attributedString];
    if (nsAttributedString.length == 0) {
      return;
    }
    textStorage = [self _textStorageAndLayoutManagerWithAttributesString:nsAttributedString
                                                     paragraphAttributes:paragraphAttributes
                                                                    size:layoutSize];
    NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
    [layoutManager ensureLayoutForTextContainer:layoutManager.textContainers.firstObject];
  }

  std::optional<RCTTextGlyphBounds> glyphBounds;
  if (ReactNativeFeatureFlags::enableIOSCompressedTextFrameAdjustment()) {
    // The same glyph bounds that drawingFrameForAttributedString: gets from a layout in a frame of `size`. A layout
    // of unbounded height places the same lines when they all fit in that frame.
    CGRect bounds = [self _drawingGlyphBoundsForTextStorage:textStorage];
    if (!CGRectIsNull(bounds) && !CGSizeEqualToSize(layoutSize, size) &&
        !RCTTextStorageLinesFitHeight(textStorage, size.height)) {
      NSTextStorage *frameTextStorage = [self
          _textStorageAndLayoutManagerWithAttributesString:[self _nsAttributedStringFromAttributedString:attributedString]
                                       paragraphAttributes:paragraphAttributes
                                                      size:size];
      bounds = [self _drawingGlyphBoundsForTextStorage:frameTextStorage];
    }
    glyphBounds = RCTTextGlyphBounds{.frameSize = size, .glyphBounds = bounds};

    // The text is drawn in the grown frame, where font scaling can fit it differently.
    CGSize drawingSize = RCTDrawingFrameForGlyphBounds(CGRect{CGPointZero, size}, bounds, nullptr).size;
    CGSize drawingLayoutSize = RCTTextLayoutSizeForFrameSize(drawingSize, paragraphAttributes);
    if (!CGSizeEqualToSize(drawingLayoutSize, layoutSize)) {
      layoutSize = drawingLayoutSize;
      textStorage = [self
          _textStorageAndLayoutManagerWithAttributesString:[self _nsAttributedStringFromAttributedString:attributedString]
                                       paragraphAttributes:paragraphAttributes
                                                      size:layoutSize];
      NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
      [layoutManager ensureLayoutForTextContainer:layoutManager.textContainers.firstObject];
    }
  }

  _preparedLayouts.add(attributedString, paragraphAttributes, layoutSize, textStorage, glyphBounds);
}

- (CGRect)drawingFrameForAttributedString:(const AttributedString &)attributedString
                      paragraphAttributes:(ParagraphAttributes)paragraphAttributes
                                    frame:(CGRect)frame
                           containerFrame:(CGRect *)containerFrame
{
  if (containerFrame != nullptr) {
    *containerFrame = frame;
  }

  if (!ReactNativeFeatureFlags::enableIOSCompressedTextFrameAdjustment()) {
    return frame;
  }

  std::optional<CGRect> glyphBounds = ReactNativeFeatureFlags::enableIOSPreparedTextLayout()
      ? _preparedLayouts.glyphBounds(attributedString, paragraphAttributes, frame.size)
      : std::nullopt;
  if (!glyphBounds) {
    NSTextStorage *textStorage = [self
        _textStorageAndLayoutManagerWithAttributesString:[self _nsAttributedStringFromAttributedString:attributedString]
                                     paragraphAttributes:paragraphAttributes
                                                    size:frame.size];
    glyphBounds = [self _drawingGlyphBoundsForTextStorage:textStorage];
  }
  return RCTDrawingFrameForGlyphBounds(frame, *glyphBounds, containerFrame);
}

/*
 * The bounds of the laid-out glyphs, or CGRectNull when no paragraph limits its line height and the drawing frame
 * needs no adjustment.
 */
- (CGRect)_drawingGlyphBoundsForTextStorage:(NSTextStorage *)textStorage
{
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;
  [layoutManager ensureLayoutForTextContainer:textContainer];

  NSRange glyphRange = [layoutManager glyphRangeForTextContainer:textContainer];
  [self processTruncatedAttributedText:textStorage textContainer:textContainer layoutManager:layoutManager];

  __block CGFloat maximumLineHeight = 0;
  [textStorage enumerateAttribute:NSParagraphStyleAttributeName
                          inRange:NSMakeRange(0, textStorage.length)
                          options:NSAttributedStringEnumerationLongestEffectiveRangeNotRequired
                       usingBlock:^(NSParagraphStyle *paragraphStyle, __unused NSRange range, __unused BOOL *stop) {
                         if (paragraphStyle != nil) {
                           maximumLineHeight = MAX(paragraphStyle.maximumLineHeight, maximumLineHeight);
                         }
                       }];
  if (maximumLineHeight == 0 || glyphRange.length == 0) {
    return CGRectNull;
  }

  return [layoutManager boundingRectForGlyphRange:glyphRange inTextContainer:textContainer];
}

- (void)drawAttributedString:(const AttributedString &)attributedString
         paragraphAttributes:(ParagraphAttributes)paragraphAttributes
                       frame:(CGRect)frame
           drawHighlightPath:(void (^_Nullable)(UIBezierPath *highlightPath))block
{
  CGSize layoutSize = RCTTextLayoutSizeForFrameSize(frame.size, paragraphAttributes);
  NSTextStorage *textStorage = ReactNativeFeatureFlags::enableIOSPreparedTextLayout()
      ? _preparedLayouts.take(attributedString, paragraphAttributes, layoutSize, 0)
      : nil;
  if (textStorage == nil) {
    textStorage = [self
        _textStorageAndLayoutManagerWithAttributesString:[self _nsAttributedStringFromAttributedString:attributedString]
                                     paragraphAttributes:paragraphAttributes
                                                    size:layoutSize];
  }
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;

#if TARGET_OS_MACCATALYST
  CGContextRef context = UIGraphicsGetCurrentContext();
  CGContextSaveGState(context);
  CGContextSetShouldSmoothFonts(context, NO);
#endif

  NSRange glyphRange = [layoutManager glyphRangeForTextContainer:textContainer];

  [self processTruncatedAttributedText:textStorage textContainer:textContainer layoutManager:layoutManager];

  [layoutManager drawBackgroundForGlyphRange:glyphRange atPoint:frame.origin];
  [layoutManager drawGlyphsForGlyphRange:glyphRange atPoint:frame.origin];

#if TARGET_OS_MACCATALYST
  CGContextRestoreGState(context);
#endif

  // Custom decoration pass: enumerate `RCTCustomDecorationAttributeName`
  // ranges and paint each one ourselves. Covers wavy (no UIKit equivalent),
  // dotted, and dashed (UIKit's pattern bits don't match browser geometry).
  {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    if (ctx != nullptr) {
      NSRange charRange = [layoutManager characterRangeForGlyphRange:glyphRange actualGlyphRange:nullptr];
      [textStorage
          enumerateAttribute:RCTCustomDecorationAttributeName
                     inRange:charRange
                     options:0
                  usingBlock:^(NSDictionary *_Nullable attrs, NSRange attrRange, __unused BOOL *stop) {
                    if (attrs == nil) {
                      return;
                    }
                    NSArray<NSString *> *lines = attrs[@"lines"];
                    UIColor *strokeColor = attrs[@"color"];
                    NSString *style = attrs[@"style"];
                    UIFont *font = [textStorage attribute:NSFontAttributeName
                                                  atIndex:attrRange.location
                                           effectiveRange:nullptr];
                    if (font == nil || strokeColor == nil || style == nil) {
                      return;
                    }

                    CGFloat fontSize = font.pointSize;
                    // Thickness scales with the type size so the decoration
                    // remains visible at small sizes and proportionate at
                    // large ones. ~`fontSize / 12` plus a 1.5pt floor.
                    CGFloat thickness = MAX(fontSize / 12.0f, 1.5f);
                    CGFloat wavyWavelength = 1.0f + 2.0f * std::round(2.0f * thickness + 0.5f);
                    CGFloat wavyCpDistance = 0.5f + std::round(3.0f * thickness + 0.5f);

                    NSRange targetGlyphRange = [layoutManager glyphRangeForCharacterRange:attrRange
                                                                     actualCharacterRange:nullptr];

                    CGContextSaveGState(ctx);
                    CGContextSetStrokeColorWithColor(ctx, strokeColor.CGColor);
                    CGContextSetLineWidth(ctx, thickness);
                    CGContextSetShouldAntialias(ctx, YES);

                    if ([style isEqualToString:@"dotted"]) {
                      const std::array<CGFloat, 2> dotIntervals = {0.0f, thickness * 2.0f};
                      CGContextSetLineDash(ctx, 0, dotIntervals.data(), dotIntervals.size());
                      CGContextSetLineCap(ctx, kCGLineCapRound);
                    } else if ([style isEqualToString:@"dashed"]) {
                      const std::array<CGFloat, 2> dashIntervals = {thickness * 2.0f, thickness};
                      CGContextSetLineDash(ctx, 0, dashIntervals.data(), dashIntervals.size());
                      CGContextSetLineCap(ctx, kCGLineCapButt);
                    } else {
                      CGContextSetLineCap(ctx, kCGLineCapRound);
                    }

                    [layoutManager
                        enumerateLineFragmentsForGlyphRange:targetGlyphRange
                                                 usingBlock:^(
                                                     CGRect lineRect,
                                                     __unused CGRect usedRect,
                                                     NSTextContainer *_Nonnull container,
                                                     NSRange lineGlyphRange,
                                                     __unused BOOL *_Nonnull innerStop) {
                                                   NSRange intersection =
                                                       NSIntersectionRange(targetGlyphRange, lineGlyphRange);
                                                   if (intersection.length == 0) {
                                                     return;
                                                   }
                                                   CGRect firstGlyphRect = [layoutManager
                                                       boundingRectForGlyphRange:NSMakeRange(intersection.location, 1)
                                                                 inTextContainer:container];
                                                   CGRect lastGlyphRect = [layoutManager
                                                       boundingRectForGlyphRange:NSMakeRange(
                                                                                     NSMaxRange(intersection) - 1, 1)
                                                                 inTextContainer:container];
                                                   CGFloat x1 = firstGlyphRect.origin.x + frame.origin.x;
                                                   CGFloat x2 = CGRectGetMaxX(lastGlyphRect) + frame.origin.x;
                                                   CGFloat baseline =
                                                       lineRect.origin.y + font.ascender + frame.origin.y;

                                                   for (NSString *line in lines) {
                                                     CGFloat y = 0.0f;
                                                     if ([line isEqualToString:@"underline"]) {
                                                       if ([style isEqualToString:@"wavy"]) {
                                                         y = baseline + 1.0f;
                                                       } else {
                                                         y = baseline + thickness + 1.0f;
                                                       }
                                                     } else {
                                                       y = baseline - (font.ascender + font.descender) / 2.0f + 1.0f;
                                                     }
                                                     if ([style isEqualToString:@"wavy"]) {
                                                       CGContextSaveGState(ctx);
                                                       CGContextClipToRect(
                                                           ctx,
                                                           CGRectMake(
                                                               x1,
                                                               y - wavyCpDistance - thickness,
                                                               x2 - x1,
                                                               2 * wavyCpDistance + 2 * thickness));
                                                       CGContextBeginPath(ctx);
                                                       CGContextMoveToPoint(ctx, x1, y);
                                                       CGFloat step = wavyWavelength / 2.0f;
                                                       CGFloat wx = x1;
                                                       while (wx < x2) {
                                                         CGFloat midX = wx + step;
                                                         CGContextAddCurveToPoint(
                                                             ctx,
                                                             midX,
                                                             y + wavyCpDistance,
                                                             midX,
                                                             y - wavyCpDistance,
                                                             wx + wavyWavelength,
                                                             y);
                                                         wx += wavyWavelength;
                                                       }
                                                       CGContextStrokePath(ctx);
                                                       CGContextRestoreGState(ctx);
                                                     } else {
                                                       CGContextBeginPath(ctx);
                                                       CGContextMoveToPoint(ctx, x1, y);
                                                       CGContextAddLineToPoint(ctx, x2, y);
                                                       CGContextStrokePath(ctx);
                                                     }
                                                   }
                                                 }];

                    CGContextRestoreGState(ctx);
                  }];
    }
  }

  if (block != nil) {
    __block UIBezierPath *highlightPath = nil;
    NSRange characterRange = [layoutManager characterRangeForGlyphRange:glyphRange actualGlyphRange:NULL];

    [textStorage
        enumerateAttribute:RCTAttributedStringIsHighlightedAttributeName
                   inRange:characterRange
                   options:0
                usingBlock:^(NSNumber *value, NSRange range, __unused BOOL *stop) {
                  if (!value.boolValue) {
                    return;
                  }

                  [layoutManager
                      enumerateEnclosingRectsForGlyphRange:range
                                  withinSelectedGlyphRange:range
                                           inTextContainer:textContainer
                                                usingBlock:^(CGRect enclosingRect, __unused BOOL *anotherStop) {
                                                  UIBezierPath *path = [UIBezierPath
                                                      bezierPathWithRoundedRect:CGRectInset(enclosingRect, -2, -2)
                                                                   cornerRadius:2];
                                                  if (highlightPath != nullptr) {
                                                    [highlightPath appendPath:path];
                                                  } else {
                                                    highlightPath = path;
                                                  }
                                                }];
                }];

    block(highlightPath);
  }

  if (ReactNativeFeatureFlags::enableIOSPreparedTextLayout()) {
    // Tearing down a text storage is about a fifth of a draw, and nothing on the main thread needs it any more.
    static dispatch_queue_t releaseQueue = dispatch_queue_create(
        "com.facebook.react.TextLayoutRelease",
        dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL_WITH_AUTORELEASE_POOL, QOS_CLASS_UTILITY, 0));
    __block NSTextStorage *releasedTextStorage = textStorage;
    textStorage = nil;
    layoutManager = nil;
    textContainer = nil;
    dispatch_async(releaseQueue, ^{
      releasedTextStorage = nil;
    });
  }
}

- (void)processTruncatedAttributedText:(NSTextStorage *)textStorage
                         textContainer:(NSTextContainer *)textContainer
                         layoutManager:(NSLayoutManager *)layoutManager
{
  if (textContainer.maximumNumberOfLines > 0) {
    [layoutManager ensureLayoutForTextContainer:textContainer];
    NSRange glyphRange = [layoutManager glyphRangeForTextContainer:textContainer];
    __block int line = 0;
    [layoutManager
        enumerateLineFragmentsForGlyphRange:glyphRange
                                 usingBlock:^(
                                     CGRect rect,
                                     CGRect usedRect,
                                     NSTextContainer *_Nonnull _,
                                     NSRange lineGlyphRange,
                                     BOOL *_Nonnull stop) {
                                   if (line == textContainer.maximumNumberOfLines - 1) {
                                     NSRange truncatedRange = [layoutManager
                                         truncatedGlyphRangeInLineFragmentForGlyphAtIndex:lineGlyphRange.location];
                                     if (truncatedRange.location != NSNotFound) {
                                       NSRange characterRange =
                                           [layoutManager characterRangeForGlyphRange:truncatedRange
                                                                     actualGlyphRange:nil];
                                       if (characterRange.location > 0 && characterRange.length > 0) {
                                         // Give the truncated range the colors of the text before it. Editing the
                                         // text storage throws its layout away, so skip colors that already match.
                                         for (NSAttributedStringKey key in
                                              @[ NSForegroundColorAttributeName, NSBackgroundColorAttributeName ]) {
                                           id attribute = [textStorage attribute:key
                                                                         atIndex:characterRange.location - 1
                                                                  effectiveRange:nil];
                                           if (RCTAttributedStringHasAttributeThroughoutRange(
                                                   textStorage, key, attribute, characterRange)) {
                                             continue;
                                           }
                                           [textStorage removeAttribute:key range:characterRange];
                                           if (attribute != nullptr) {
                                             [textStorage addAttribute:key value:attribute range:characterRange];
                                           }
                                         }
                                       }
                                     }
                                   }
                                   line++;
                                 }];
  }
}

- (LinesMeasurements)getLinesForAttributedString:(const facebook::react::AttributedString &)attributedString
                             paragraphAttributes:(facebook::react::ParagraphAttributes)paragraphAttributes
                                            size:(CGSize)size
{
  NSTextStorage *textStorage = [self
      _textStorageAndLayoutManagerWithAttributesString:[self _nsAttributedStringFromAttributedString:attributedString]
                                   paragraphAttributes:paragraphAttributes
                                                  size:size];
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;

  NSRange glyphRange = [layoutManager glyphRangeForTextContainer:textContainer];

  std::vector<LineMeasurement> paragraphLines{};
  auto blockParagraphLines = &paragraphLines;

  [layoutManager
      enumerateLineFragmentsForGlyphRange:glyphRange
                               usingBlock:^(
                                   CGRect overallRect,
                                   CGRect usedRect,
                                   NSTextContainer *_Nonnull usedTextContainer,
                                   NSRange lineGlyphRange,
                                   BOOL *_Nonnull stop) {
                                 NSRange range = [layoutManager characterRangeForGlyphRange:lineGlyphRange
                                                                           actualGlyphRange:nil];
                                 NSString *renderedString = [textStorage.string substringWithRange:range];
                                 UIFont *font =
                                     [[textStorage attributedSubstringFromRange:range] attribute:NSFontAttributeName
                                                                                         atIndex:0
                                                                                  effectiveRange:nil];
                                 auto rect = facebook::react::Rect{
                                     .origin = facebook::react::Point{.x = usedRect.origin.x, .y = usedRect.origin.y},
                                     .size = facebook::react::Size{
                                         .width = usedRect.size.width, .height = usedRect.size.height}};

                                 CGFloat baseline = [layoutManager locationForGlyphAtIndex:range.location].y;
                                 NSData *renderedData = [renderedString dataUsingEncoding:NSUTF8StringEncoding];
                                 auto line = LineMeasurement{
                                     std::string(
                                         renderedData != nil ? static_cast<const char *>(renderedData.bytes) : "",
                                         renderedData != nil ? renderedData.length : 0),
                                     rect,
                                     overallRect.size.height - baseline,
                                     font.capHeight,
                                     baseline,
                                     font.xHeight};
                                 blockParagraphLines->push_back(line);
                               }];
  return paragraphLines;
}

- (CGFloat)_maximumFontSizeInAttributedString:(NSAttributedString *)attributedString
{
  __block CGFloat maximumFontSize = 0.0;
  [attributedString enumerateAttribute:NSFontAttributeName
                               inRange:NSMakeRange(0, attributedString.length)
                               options:NSAttributedStringEnumerationLongestEffectiveRangeNotRequired
                            usingBlock:^(id _Nullable value, NSRange range, BOOL *_Nonnull stop) {
                              CGFloat fontSize = ((UIFont *)value).pointSize;
                              if (fontSize > maximumFontSize) {
                                maximumFontSize = fontSize;
                              }
                            }];

  return maximumFontSize;
}

- (NSTextStorage *)_textStorageAndLayoutManagerWithAttributesString:(NSAttributedString *)attributedString
                                                paragraphAttributes:(ParagraphAttributes)paragraphAttributes
                                                               size:(CGSize)size
{
  NSTextContainer *textContainer = [[NSTextContainer alloc] initWithSize:size];

  textContainer.lineFragmentPadding = 0.0; // Note, the default value is 5.
  textContainer.lineBreakMode = paragraphAttributes.maximumNumberOfLines > 0
      ? RCTNSLineBreakModeFromEllipsizeMode(paragraphAttributes.ellipsizeMode)
      : NSLineBreakByClipping;
  textContainer.maximumNumberOfLines = paragraphAttributes.maximumNumberOfLines;

  NSLayoutManager *layoutManager = [NSLayoutManager new];
  layoutManager.usesFontLeading = NO;
  if (ReactNativeFeatureFlags::fixTextInlineViewLineHeight() &&
      [attributedString containsAttachmentsInRange:NSMakeRange(0, attributedString.length)]) {
    layoutManager.delegate = self;
  }
  [layoutManager addTextContainer:textContainer];

  NSTextStorage *textStorage = ReactNativeFeatureFlags::enableIOSTextStorageWithoutNotifications()
      ? [[RCTNonNotifyingTextStorage alloc] initWithAttributedString:attributedString]
      : [[NSTextStorage alloc] initWithAttributedString:attributedString];

  RCTApplyBaselineOffset(textStorage);

  [textStorage addLayoutManager:layoutManager];

  if (paragraphAttributes.adjustsFontSizeToFit) {
    CGFloat maximumFontSize = [self _maximumFontSizeInAttributedString:attributedString];
    CGFloat minimumFontSize = 4.0;
    if (!isnan(paragraphAttributes.minimumFontSize)) {
      minimumFontSize = paragraphAttributes.minimumFontSize;
    } else if (!isnan(paragraphAttributes.minimumFontScale)) {
      minimumFontSize = MAX(paragraphAttributes.minimumFontScale * maximumFontSize, 4.0);
    }
    [textStorage scaleFontSizeToFitSize:size minimumFontSize:minimumFontSize maximumFontSize:maximumFontSize];
  }

  return textStorage;
}

#pragma mark - NSLayoutManagerDelegate

- (BOOL)layoutManager:(NSLayoutManager *)layoutManager
    shouldSetLineFragmentRect:(inout CGRect *)lineFragmentRect
         lineFragmentUsedRect:(inout CGRect *)lineFragmentUsedRect
               baselineOffset:(inout CGFloat *)baselineOffset
              inTextContainer:(NSTextContainer *)textContainer
                forGlyphRange:(NSRange)glyphRange
{
  NSTextStorage *textStorage = layoutManager.textStorage;
  NSRange characterRange = [layoutManager characterRangeForGlyphRange:glyphRange actualGlyphRange:nil];

  // Tallest space any attachment on this line needs above the baseline, counting the NSBaselineOffset lift that
  // RCTApplyBaselineOffset gives the text.
  __block CGFloat requiredAscent = 0;
  [textStorage enumerateAttribute:NSAttachmentAttributeName
                          inRange:characterRange
                          options:0
                       usingBlock:^(NSTextAttachment *attachment, NSRange range, __unused BOOL *stop) {
                         if (attachment == nil) {
                           return;
                         }
                         CGFloat baselineShift = [[textStorage attribute:NSBaselineOffsetAttributeName
                                                                 atIndex:range.location
                                                          effectiveRange:nil] doubleValue];
                         requiredAscent = MAX(attachment.bounds.size.height + baselineShift, requiredAscent);
                       }];

  // maximumLineHeight (from lineHeight) caps the line even when an attachment is taller.
  // Inline views aren't subject to lineHeight, so add the missing height above the baseline.
  CGFloat missingHeight = requiredAscent - *baselineOffset;
  if (missingHeight <= 0) {
    return NO;
  }

  lineFragmentRect->size.height += missingHeight;
  lineFragmentUsedRect->size.height += missingHeight;
  *baselineOffset += missingHeight;
  return YES;
}

- (std::shared_ptr<const EventEmitter>)getEventEmitterWithAttributeString:(const AttributedString &)attributedString
                                                      paragraphAttributes:(ParagraphAttributes)paragraphAttributes
                                                                    frame:(CGRect)frame
                                                                  atPoint:(CGPoint)point
{
  NSTextStorage *textStorage = [self
      _textStorageAndLayoutManagerWithAttributesString:[self _nsAttributedStringFromAttributedString:attributedString]
                                   paragraphAttributes:paragraphAttributes
                                                  size:RCTTextLayoutSizeForFrameSize(frame.size, paragraphAttributes)];
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;

  CGFloat fraction;
  NSUInteger characterIndex = [layoutManager characterIndexForPoint:point
                                                    inTextContainer:textContainer
                           fractionOfDistanceBetweenInsertionPoints:&fraction];

  // If the point is not before (fraction == 0.0) the first character and not
  // after (fraction == 1.0) the last character, then the attribute is valid.
  if (textStorage.length > 0 && (fraction > 0 || characterIndex > 0) &&
      (fraction < 1 || characterIndex < textStorage.length - 1)) {
    NSData *eventEmitterWrapper = (NSData *)[textStorage attribute:RCTAttributedStringEventEmitterKey
                                                           atIndex:characterIndex
                                                    effectiveRange:NULL];
    return RCTUnwrapEventEmitter(eventEmitterWrapper);
  }

  return nil;
}

- (void)getRectWithAttributedString:(const AttributedString &)attributedString
                paragraphAttributes:(ParagraphAttributes)paragraphAttributes
                 enumerateAttribute:(NSString *)enumerateAttribute
                              frame:(CGRect)frame
                         usingBlock:(RCTTextLayoutFragmentEnumerationBlock)block
{
  NSTextStorage *textStorage = [self
      _textStorageAndLayoutManagerWithAttributesString:[self _nsAttributedStringFromAttributedString:attributedString]
                                   paragraphAttributes:paragraphAttributes
                                                  size:RCTTextLayoutSizeForFrameSize(frame.size, paragraphAttributes)];

  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;
  [layoutManager ensureLayoutForTextContainer:textContainer];

  NSRange glyphRange = [layoutManager glyphRangeForTextContainer:textContainer];
  NSRange characterRange = [layoutManager characterRangeForGlyphRange:glyphRange actualGlyphRange:NULL];

  [textStorage enumerateAttribute:enumerateAttribute
                          inRange:characterRange
                          options:0
                       usingBlock:^(NSString *value, NSRange range, BOOL *pause) {
                         if (value == nullptr) {
                           return;
                         }

                         [layoutManager
                             enumerateEnclosingRectsForGlyphRange:range
                                         withinSelectedGlyphRange:range
                                                  inTextContainer:textContainer
                                                       usingBlock:^(CGRect enclosingRect, BOOL *_Nonnull stop) {
                                                         block(
                                                             enclosingRect,
                                                             [textStorage attributedSubstringFromRange:range].string,
                                                             value);
                                                         *stop = YES;
                                                       }];
                       }];
}

#pragma mark - Private

- (NSAttributedString *)_nsAttributedStringFromAttributedString:(const AttributedString &)attributedString
{
  auto sharedNSAttributedString = _cache.get(attributedString, [&]() {
    return wrapManagedObject(RCTNSAttributedStringFromAttributedString(attributedString));
  });

  return unwrapManagedObject(sharedNSAttributedString);
}

- (TextMeasurement)_measureTextStorage:(NSTextStorage *)textStorage
                   paragraphAttributes:(ParagraphAttributes)paragraphAttributes
                         layoutContext:(TextLayoutContext)layoutContext
{
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;
  [layoutManager ensureLayoutForTextContainer:textContainer];

  NSRange glyphRange = [layoutManager glyphRangeForTextContainer:textContainer];
  __block BOOL textDidWrap = NO;
  __block NSUInteger linesEnumerated = 0;
  __block CGFloat enumeratedLinesHeight = 0;
  [layoutManager
      enumerateLineFragmentsForGlyphRange:glyphRange
                               usingBlock:^(
                                   CGRect overallRect,
                                   CGRect usedRect,
                                   NSTextContainer *_Nonnull usedTextContainer,
                                   NSRange lineGlyphRange,
                                   BOOL *_Nonnull stop) {
                                 NSRange range = [layoutManager characterRangeForGlyphRange:lineGlyphRange
                                                                           actualGlyphRange:nil];
                                 NSUInteger lastCharacterIndex = range.location + range.length - 1;
                                 BOOL endsWithNewLine =
                                     [textStorage.string characterAtIndex:lastCharacterIndex] == '\n';
                                 if (!endsWithNewLine && textStorage.string.length > lastCharacterIndex + 1) {
                                   textDidWrap = YES;
                                 }
                                 if (linesEnumerated++ < paragraphAttributes.maximumNumberOfLines) {
                                   enumeratedLinesHeight = usedRect.origin.y + usedRect.size.height;
                                 }
                                 if (textDidWrap &&
                                     (paragraphAttributes.maximumNumberOfLines == 0 ||
                                      linesEnumerated >= paragraphAttributes.maximumNumberOfLines)) {
                                   *stop = YES;
                                 }
                               }];

  CGRect usedBounds = [layoutManager usedRectForTextContainer:textContainer];
  CGSize size = usedBounds.size;

  if (textDidWrap && paragraphAttributes.textWidthMode == TextWidthMode::Auto) {
    size.width = textContainer.size.width;
  }

  if (paragraphAttributes.maximumNumberOfLines != 0) {
    // If maximumNumberOfLines is set, we cannot rely on setting it on the NSTextContainer
    // due to an edge case where it returns wrong height:
    // When maximumNumberOfLines is set to N and the N+1 line is empty, the measured height
    // is N+1 lines (incorrect). Adding any characted to the N+1 line, making it non-empty
    // casuses the measured height to be N lines (correct).
    if (linesEnumerated < paragraphAttributes.maximumNumberOfLines) {
      enumeratedLinesHeight += layoutManager.extraLineFragmentUsedRect.size.height;
    }
    size.height = enumeratedLinesHeight;
  }

  facebook::react::Size roundedSize = facebook::react::internal_roundTextMeasurementToPixelGrid(
      {.width = static_cast<facebook::react::Float>(size.width),
       .height = static_cast<facebook::react::Float>(size.height)},
      layoutContext.pointScaleFactor);
  size = CGSize{roundedSize.width, roundedSize.height};

  NSRange visibleGlyphRange = [layoutManager glyphRangeForTextContainer:textContainer];

  __block auto attachments = TextMeasurement::Attachments{};

  [textStorage
      enumerateAttribute:NSAttachmentAttributeName
                 inRange:NSMakeRange(0, textStorage.length)
                 options:0
              usingBlock:^(NSTextAttachment *attachment, NSRange range, BOOL *stop) {
                if (attachment == nullptr) {
                  return;
                }

                NSRange attachmentGlyphRange = [layoutManager glyphRangeForCharacterRange:range
                                                                     actualCharacterRange:NULL];
                NSRange truncatedRange =
                    [layoutManager truncatedGlyphRangeInLineFragmentForGlyphAtIndex:attachmentGlyphRange.location];

                // Attachment on a line that did not fit (e.g. on the 4th line when the container is limited to 3 lines)
                BOOL isOutsideVisibleRange = !NSLocationInRange(attachmentGlyphRange.location, visibleGlyphRange);
                // Attachment in the ellipsis range of the last visible line (line truncated with "..." and the
                // attachment falls in that portion)
                BOOL isInTruncatedRange =
                    truncatedRange.location != NSNotFound && attachmentGlyphRange.location >= truncatedRange.location;

                if (isOutsideVisibleRange || isInTruncatedRange) {
                  attachments.push_back(TextMeasurement::Attachment{.isClipped = true});
                } else {
                  CGSize attachmentSize = attachment.bounds.size;
                  CGRect glyphRect = [layoutManager boundingRectForGlyphRange:range inTextContainer:textContainer];

                  CGRect lineFragmentRect = [layoutManager lineFragmentRectForGlyphAtIndex:attachmentGlyphRange.location
                                                                            effectiveRange:nil];
                  CGFloat baseline = lineFragmentRect.origin.y +
                      [layoutManager locationForGlyphAtIndex:attachmentGlyphRange.location].y;
                  CGRect frame = {
                      .origin = {glyphRect.origin.x, baseline - attachmentSize.height}, .size = attachmentSize};

                  auto rect = facebook::react::Rect{
                      .origin = facebook::react::Point{.x = frame.origin.x, .y = frame.origin.y},
                      .size = facebook::react::Size{.width = frame.size.width, .height = frame.size.height}};

                  attachments.push_back(TextMeasurement::Attachment{.frame = rect, .isClipped = false});
                }
              }];

  return TextMeasurement{.size = {.width = size.width, .height = size.height}, .attachments = attachments};
}

@end
