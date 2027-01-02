/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTTextLayoutManager.h"

#import <CoreText/CoreText.h>

#import <array>
#import <cmath>

#import "RCTAttributedTextUtils.h"

#import <React/NSTextStorage+FontScaling.h>
#import <React/RCTUtils.h>
#import <react/featureflags/ReactNativeFeatureFlags.h>
#import <react/renderer/textlayoutmanager/TextMeasurementRounding.h>
#import <react/utils/ManagedObjectWrapper.h>
#import <react/utils/SimpleThreadSafeCache.h>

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

@interface RCTTextLayoutManager () <NSLayoutManagerDelegate>
@end

static NSString *const RCTDetectedURLAttributeName = @"RCTDetectedURL";

static NSURL *_Nullable RCTPhoneURLFromNumber(NSString *number)
{
  // NSDataDetector appends an extension after `;` or `,`. Dial the number itself.
  NSRange extension = [number rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@";,"]];
  if (extension.location != NSNotFound) {
    number = [number substringToIndex:extension.location];
  }
  NSCharacterSet *removed = [[NSCharacterSet characterSetWithCharactersInString:@"+0123456789"] invertedSet];
  number = [[number componentsSeparatedByCharactersInSet:removed] componentsJoinedByString:@""];
  return number.length > 0 ? [NSURL URLWithString:[@"tel:" stringByAppendingString:number]] : nil;
}

static NSURL *_Nullable RCTURLFromTextCheckingResult(NSTextCheckingResult *result, RCTTextDataDetectorTypes types)
{
  if (result.resultType == NSTextCheckingTypePhoneNumber) {
    return (types & RCTTextDataDetectorTypePhoneNumber) != 0 ? RCTPhoneURLFromNumber(result.phoneNumber) : nil;
  }
  // NSDataDetector reports email addresses as mailto: links. It also matches any other scheme, which must not make
  // text in the app open arbitrary deep links.
  NSString *scheme = result.URL.scheme.lowercaseString;
  if ([scheme isEqualToString:@"mailto"]) {
    return (types & RCTTextDataDetectorTypeEmail) != 0 ? result.URL : nil;
  }
  if ([scheme isEqualToString:@"http"] || [scheme isEqualToString:@"https"]) {
    return (types & RCTTextDataDetectorTypeLink) != 0 ? result.URL : nil;
  }
  return nil;
}

// A cheap check that skips NSDataDetector for text that can't contain what it looks for. A phone number needs a few
// digits, and a link or an email address needs a dot, a colon or an at sign.
static NSTextCheckingTypes RCTCheckingTypesForString(NSString *string, RCTTextDataDetectorTypes types)
{
  NSTextCheckingTypes checkingTypes = 0;
  if ((types & RCTTextDataDetectorTypePhoneNumber) != 0) {
    NSCharacterSet *digits = NSCharacterSet.decimalDigitCharacterSet;
    NSUInteger numberOfDigits = 0;
    NSRange searchRange = NSMakeRange(0, string.length);
    while (numberOfDigits < 3) {
      NSRange found = [string rangeOfCharacterFromSet:digits options:0 range:searchRange];
      if (found.location == NSNotFound) {
        break;
      }
      numberOfDigits++;
      searchRange = NSMakeRange(NSMaxRange(found), string.length - NSMaxRange(found));
    }
    if (numberOfDigits >= 3) {
      checkingTypes |= NSTextCheckingTypePhoneNumber;
    }
  }
  if ((types & (RCTTextDataDetectorTypeLink | RCTTextDataDetectorTypeEmail)) != 0) {
    static NSCharacterSet *linkCharacters;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
      // Includes the full-width and ideographic full stops, which NSDataDetector accepts in domain names.
      linkCharacters = [NSCharacterSet characterSetWithCharactersInString:@".:@。．｡"];
    });
    if ([string rangeOfCharacterFromSet:linkCharacters].location != NSNotFound) {
      checkingTypes |= NSTextCheckingTypeLink;
    }
  }
  return checkingTypes;
}

static NSDataDetector *RCTDataDetectorForCheckingTypes(NSTextCheckingTypes checkingTypes)
{
  static NSDataDetector *linkDetector;
  static NSDataDetector *phoneNumberDetector;
  static NSDataDetector *linkAndPhoneNumberDetector;
  static dispatch_once_t onceToken;
  dispatch_once(&onceToken, ^{
    linkDetector = [NSDataDetector dataDetectorWithTypes:NSTextCheckingTypeLink error:NULL];
    phoneNumberDetector = [NSDataDetector dataDetectorWithTypes:NSTextCheckingTypePhoneNumber error:NULL];
    linkAndPhoneNumberDetector =
        [NSDataDetector dataDetectorWithTypes:NSTextCheckingTypeLink | NSTextCheckingTypePhoneNumber error:NULL];
  });
  if (checkingTypes == NSTextCheckingTypeLink) {
    return linkDetector;
  }
  if (checkingTypes == NSTextCheckingTypePhoneNumber) {
    return phoneNumberDetector;
  }
  return linkAndPhoneNumberDetector;
}

// Whether nested Text in the range has a role of its own. Nested Text inherits the role of the Text around it, and
// pressable Text gets the `link` role, so only a role that differs from the root's counts.
static BOOL
RCTRangeHasOwnAccessibilityRole(NSAttributedString *attributedString, NSRange range, NSString *_Nullable rootRole)
{
  __block BOOL hasOwnRole = NO;
  [attributedString enumerateAttribute:RCTTextAttributesAccessibilityRoleAttributeName
                               inRange:range
                               options:NSAttributedStringEnumerationLongestEffectiveRangeNotRequired
                            usingBlock:^(NSString *role, __unused NSRange roleRange, BOOL *stop) {
                              if (role != nil && ![role isEqualToString:rootRole]) {
                                hasOwnRole = YES;
                                *stop = YES;
                              }
                            }];
  return hasOwnRole;
}

// Returns the string with the detected data marked by `RCTDetectedURLAttributeName` and underlined, or the string
// itself when nothing is found. Runs on the text that is displayed, after `textTransform`. The attributes don't change
// the layout, so measuring doesn't need them. The link color is added when drawing, since it follows the view's tint.
static NSAttributedString *RCTAttributedStringWithDetectedData(
    NSAttributedString *attributedString,
    RCTTextDataDetectorTypes types,
    NSString *_Nullable rootRole)
{
  NSString *string = attributedString.string;
  NSTextCheckingTypes checkingTypes = RCTCheckingTypesForString(string, types);
  if (checkingTypes == 0) {
    return attributedString;
  }

  __block NSMutableAttributedString *result = nil;
  [RCTDataDetectorForCheckingTypes(checkingTypes)
      enumerateMatchesInString:string
                       options:0
                         range:NSMakeRange(0, string.length)
                    usingBlock:^(NSTextCheckingResult *match, __unused NSMatchingFlags flags, __unused BOOL *stop) {
                      NSURL *url = RCTURLFromTextCheckingResult(match, types);
                      // Nested Text with its own role, such as a button, keeps its behavior.
                      if (url == nil || RCTRangeHasOwnAccessibilityRole(attributedString, match.range, rootRole)) {
                        return;
                      }
                      if (result == nil) {
                        result = [attributedString mutableCopy];
                      }
                      [result addAttributes:@{
                        RCTDetectedURLAttributeName : url,
                        NSUnderlineStyleAttributeName : @(NSUnderlineStyleSingle),
                      }
                                      range:match.range];
                    }];
  return result ?: attributedString;
}

static NSAttributedString *RCTAttributedStringWithLinkColor(NSAttributedString *attributedString, UIColor *linkColor)
{
  __block NSMutableAttributedString *result = nil;
  [attributedString enumerateAttribute:RCTDetectedURLAttributeName
                               inRange:NSMakeRange(0, attributedString.length)
                               options:0
                            usingBlock:^(id value, NSRange range, __unused BOOL *stop) {
                              if (value == nil) {
                                return;
                              }
                              if (result == nil) {
                                result = [attributedString mutableCopy];
                              }
                              [result addAttribute:NSForegroundColorAttributeName value:linkColor range:range];
                            }];
  return result ?: attributedString;
}

// Glyphs that an ellipsis replaces are still laid out. Returns them, or `NSNotFound` when the text isn't truncated.
// TextKit only truncates the last line, at its start, middle or end depending on `ellipsizeMode`.
static NSRange RCTTruncatedGlyphRange(NSLayoutManager *layoutManager, NSTextContainer *textContainer)
{
  NSRange glyphRange = [layoutManager glyphRangeForTextContainer:textContainer];
  if (glyphRange.length == 0) {
    return NSMakeRange(NSNotFound, 0);
  }
  NSUInteger lastGlyphIndex = NSMaxRange(glyphRange) - 1;
  NSRange truncatedGlyphRange = [layoutManager truncatedGlyphRangeInLineFragmentForGlyphAtIndex:lastGlyphIndex];
  if (truncatedGlyphRange.location != NSNotFound ||
      (textContainer.lineBreakMode != NSLineBreakByTruncatingHead &&
       textContainer.lineBreakMode != NSLineBreakByTruncatingMiddle)) {
    return truncatedGlyphRange;
  }

  // TextKit only reports truncation at the end. At the start or in the middle, it draws the ellipsis glyph in place of
  // the first hidden glyph and makes the others null glyphs, so look for that on the last line. When the first hidden
  // character's font has no ellipsis, such as an emoji's, the glyph is an invalid one instead.
  NSRange lineGlyphRange;
  [layoutManager lineFragmentRectForGlyphAtIndex:lastGlyphIndex effectiveRange:&lineGlyphRange];
  NSTextStorage *textStorage = layoutManager.textStorage;
  NSString *string = textStorage.string;
  const unichar ellipsis = 0x2026;
  UIFont *lastFont = nil;
  CGGlyph ellipsisGlyph = 0;
  for (NSUInteger glyphIndex = lineGlyphRange.location; glyphIndex < NSMaxRange(lineGlyphRange); glyphIndex++) {
    if ([layoutManager propertyForGlyphAtIndex:glyphIndex] == NSGlyphPropertyNull) {
      continue;
    }
    BOOL nextGlyphIsNull = glyphIndex + 1 < NSMaxRange(lineGlyphRange) &&
        [layoutManager propertyForGlyphAtIndex:glyphIndex + 1] == NSGlyphPropertyNull;
    CGGlyph glyph = [layoutManager CGGlyphAtIndex:glyphIndex];
    BOOL isEllipsis;
    if (glyph == kCGFontIndexInvalid) {
      isEllipsis = nextGlyphIsNull;
    } else {
      NSUInteger characterIndex = [layoutManager characterIndexForGlyphAtIndex:glyphIndex];
      UIFont *font = [textStorage attribute:NSFontAttributeName atIndex:characterIndex effectiveRange:NULL];
      if (font != lastFont) {
        lastFont = font;
        ellipsisGlyph = 0;
        if (font != nil) {
          CTFontGetGlyphsForCharacters((__bridge CTFontRef)font, &ellipsis, &ellipsisGlyph, 1);
        }
      }
      // An ellipsis in the text itself isn't followed by hidden glyphs.
      isEllipsis = ellipsisGlyph != 0 && glyph == ellipsisGlyph &&
          ([string characterAtIndex:characterIndex] != ellipsis || nextGlyphIsNull);
    }
    if (!isEllipsis) {
      continue;
    }
    NSUInteger end = glyphIndex + 1;
    while (end < NSMaxRange(lineGlyphRange) && [layoutManager propertyForGlyphAtIndex:end] == NSGlyphPropertyNull) {
      end++;
    }
    return NSMakeRange(glyphIndex, end - glyphIndex);
  }
  return NSMakeRange(NSNotFound, 0);
}

// At the start or in the middle, the ellipsis takes the attributes of the first hidden character, which can be part of
// a link. Give it the text's own color and underline instead, so it doesn't look like a link it can't open.
static void RCTRemoveDetectedDataStyleFromEllipsis(
    NSTextStorage *textStorage,
    NSLayoutManager *layoutManager,
    NSTextContainer *textContainer,
    NSAttributedString *attributedStringWithoutDetectedData)
{
  if (textContainer.lineBreakMode != NSLineBreakByTruncatingHead &&
      textContainer.lineBreakMode != NSLineBreakByTruncatingMiddle) {
    return;
  }
  NSRange truncatedGlyphRange = RCTTruncatedGlyphRange(layoutManager, textContainer);
  if (truncatedGlyphRange.location == NSNotFound) {
    return;
  }
  NSRange characterRange = [layoutManager characterRangeForGlyphRange:truncatedGlyphRange actualGlyphRange:NULL];
  if ([textStorage attribute:RCTDetectedURLAttributeName atIndex:characterRange.location effectiveRange:NULL] == nil) {
    return;
  }
  [textStorage beginEditing];
  for (NSAttributedStringKey key in @[ NSForegroundColorAttributeName, NSUnderlineStyleAttributeName ]) {
    [textStorage removeAttribute:key range:characterRange];
    [attributedStringWithoutDetectedData enumerateAttribute:key
                                                    inRange:characterRange
                                                    options:0
                                                 usingBlock:^(id value, NSRange range, __unused BOOL *stop) {
                                                   if (value != nil) {
                                                     [textStorage addAttribute:key value:value range:range];
                                                   }
                                                 }];
  }
  [textStorage endEditing];
}

static BOOL RCTGlyphIsVisible(NSUInteger glyphIndex, NSRange glyphRange, NSRange truncatedGlyphRange)
{
  return NSLocationInRange(glyphIndex, glyphRange) &&
      (truncatedGlyphRange.location == NSNotFound || !NSLocationInRange(glyphIndex, truncatedGlyphRange));
}

@implementation RCTTextLayoutManager {
  SimpleThreadSafeCache<AttributedString, std::shared_ptr<void>, 256> _cache;
  SimpleThreadSafeCache<AttributedString, std::shared_ptr<void>, 256> _detectedDataCache;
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
  return [self measureNSAttributedString:[self _nsAttributedStringFromAttributedString:attributedString]
                     paragraphAttributes:paragraphAttributes
                           layoutContext:layoutContext
                       layoutConstraints:layoutConstraints];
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

  NSTextStorage *textStorage = [self
      _textStorageAndLayoutManagerWithAttributesString:[self _nsAttributedStringFromAttributedString:attributedString]
                                   paragraphAttributes:paragraphAttributes
                                                  size:frame.size];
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
    return frame;
  }

  CGRect glyphBounds = [layoutManager boundingRectForGlyphRange:glyphRange inTextContainer:textContainer];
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

- (void)drawAttributedString:(const AttributedString &)attributedString
         paragraphAttributes:(ParagraphAttributes)paragraphAttributes
                       frame:(CGRect)frame
           drawHighlightPath:(void (^_Nullable)(UIBezierPath *highlightPath))block
{
  [self drawAttributedString:attributedString
         paragraphAttributes:paragraphAttributes
           dataDetectorTypes:RCTTextDataDetectorTypeNone
                   linkColor:nil
                       frame:frame
           drawHighlightPath:block];
}

- (void)drawAttributedString:(const AttributedString &)attributedString
         paragraphAttributes:(ParagraphAttributes)paragraphAttributes
           dataDetectorTypes:(RCTTextDataDetectorTypes)dataDetectorTypes
                   linkColor:(UIColor *)linkColor
                       frame:(CGRect)frame
           drawHighlightPath:(void (^_Nullable)(UIBezierPath *highlightPath))block
{
  NSAttributedString *nsAttributedString = [self _nsAttributedStringFromAttributedString:attributedString
                                                                       dataDetectorTypes:dataDetectorTypes];
  if (dataDetectorTypes != RCTTextDataDetectorTypeNone) {
    nsAttributedString = RCTAttributedStringWithLinkColor(nsAttributedString, linkColor ?: UIColor.linkColor);
  }
  NSTextStorage *textStorage = [self
      _textStorageAndLayoutManagerWithAttributesString:nsAttributedString
                                   paragraphAttributes:paragraphAttributes
                                                  size:RCTTextLayoutSizeForFrameSize(frame.size, paragraphAttributes)];
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;

#if TARGET_OS_MACCATALYST
  CGContextRef context = UIGraphicsGetCurrentContext();
  CGContextSaveGState(context);
  CGContextSetShouldSmoothFonts(context, NO);
#endif

  NSRange glyphRange = [layoutManager glyphRangeForTextContainer:textContainer];

  [self processTruncatedAttributedText:textStorage textContainer:textContainer layoutManager:layoutManager];
  if (dataDetectorTypes != RCTTextDataDetectorTypeNone) {
    RCTRemoveDetectedDataStyleFromEllipsis(
        textStorage, layoutManager, textContainer, [self _nsAttributedStringFromAttributedString:attributedString]);
  }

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

- (NSURL *)detectedURLWithAttributedString:(const AttributedString &)attributedString
                       paragraphAttributes:(ParagraphAttributes)paragraphAttributes
                         dataDetectorTypes:(RCTTextDataDetectorTypes)dataDetectorTypes
                                     frame:(CGRect)frame
                                   atPoint:(CGPoint)point
{
  NSAttributedString *nsAttributedString = [self _nsAttributedStringFromAttributedString:attributedString
                                                                       dataDetectorTypes:dataDetectorTypes];
  if (![self _attributedStringHasDetectedData:nsAttributedString]) {
    return nil;
  }
  NSTextStorage *textStorage = [self
      _textStorageAndLayoutManagerWithAttributesString:nsAttributedString
                                   paragraphAttributes:paragraphAttributes
                                                  size:RCTTextLayoutSizeForFrameSize(frame.size, paragraphAttributes)];
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;
  CGPoint pointInContainer = CGPointMake(point.x - frame.origin.x, point.y - frame.origin.y);

  // The glyph index is that of the nearest glyph, so check that the point is really on it.
  NSUInteger glyphIndex = [layoutManager glyphIndexForPoint:pointInContainer inTextContainer:textContainer];
  CGRect glyphRect = [layoutManager boundingRectForGlyphRange:NSMakeRange(glyphIndex, 1) inTextContainer:textContainer];
  if (!CGRectContainsPoint(glyphRect, pointInContainer) ||
      !RCTGlyphIsVisible(
          glyphIndex,
          [layoutManager glyphRangeForTextContainer:textContainer],
          RCTTruncatedGlyphRange(layoutManager, textContainer))) {
    return nil;
  }
  return [textStorage attribute:RCTDetectedURLAttributeName
                        atIndex:[layoutManager characterIndexForGlyphAtIndex:glyphIndex]
                 effectiveRange:NULL];
}

- (void)enumerateDetectedURLsWithAttributedString:(const AttributedString &)attributedString
                              paragraphAttributes:(ParagraphAttributes)paragraphAttributes
                                dataDetectorTypes:(RCTTextDataDetectorTypes)dataDetectorTypes
                                            frame:(CGRect)frame
                                       usingBlock:(RCTTextDetectedURLEnumerationBlock)block
{
  NSAttributedString *nsAttributedString = [self _nsAttributedStringFromAttributedString:attributedString
                                                                       dataDetectorTypes:dataDetectorTypes];
  if (![self _attributedStringHasDetectedData:nsAttributedString]) {
    return;
  }
  NSTextStorage *textStorage = [self
      _textStorageAndLayoutManagerWithAttributesString:nsAttributedString
                                   paragraphAttributes:paragraphAttributes
                                                  size:RCTTextLayoutSizeForFrameSize(frame.size, paragraphAttributes)];
  NSLayoutManager *layoutManager = textStorage.layoutManagers.firstObject;
  NSTextContainer *textContainer = layoutManager.textContainers.firstObject;
  [layoutManager ensureLayoutForTextContainer:textContainer];

  NSRange glyphRange = [layoutManager glyphRangeForTextContainer:textContainer];
  NSRange truncatedGlyphRange = RCTTruncatedGlyphRange(layoutManager, textContainer);
  NSRange characterRange = [layoutManager characterRangeForGlyphRange:glyphRange actualGlyphRange:NULL];

  [textStorage
      enumerateAttribute:RCTDetectedURLAttributeName
                 inRange:characterRange
                 options:0
              usingBlock:^(NSURL *url, NSRange range, __unused BOOL *stop) {
                if (url == nil) {
                  return;
                }
                NSRange linkGlyphRange = NSIntersectionRange(
                    [layoutManager glyphRangeForCharacterRange:range actualCharacterRange:NULL], glyphRange);
                // An ellipsis can hide the start, the end or the middle of the link. Report the visible parts.
                NSRange visibleParts[2] = {linkGlyphRange, NSMakeRange(NSNotFound, 0)};
                if (truncatedGlyphRange.location != NSNotFound &&
                    NSIntersectionRange(linkGlyphRange, truncatedGlyphRange).length > 0) {
                  visibleParts[0] = NSMakeRange(
                      linkGlyphRange.location,
                      MAX(linkGlyphRange.location, truncatedGlyphRange.location) - linkGlyphRange.location);
                  NSUInteger afterTruncation = MAX(NSMaxRange(truncatedGlyphRange), linkGlyphRange.location);
                  visibleParts[1] =
                      NSMakeRange(afterTruncation, MAX(NSMaxRange(linkGlyphRange), afterTruncation) - afterTruncation);
                }
                for (NSRange part : visibleParts) {
                  if (part.location == NSNotFound || part.length == 0) {
                    continue;
                  }
                  // A link that wraps reports its first line, like the rects of nested Text with a role.
                  __block CGRect rect = CGRectNull;
                  [layoutManager
                      enumerateEnclosingRectsForGlyphRange:part
                                  withinSelectedGlyphRange:part
                                           inTextContainer:textContainer
                                                usingBlock:^(CGRect enclosingRect, BOOL *_Nonnull stopRects) {
                                                  rect = enclosingRect;
                                                  *stopRects = YES;
                                                }];
                  if (CGRectIsNull(rect)) {
                    continue;
                  }
                  NSRange partCharacterRange = [layoutManager characterRangeForGlyphRange:part actualGlyphRange:NULL];
                  block(rect, [textStorage.string substringWithRange:partCharacterRange], url);
                }
              }];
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
                                              dataDetectorTypes:(RCTTextDataDetectorTypes)dataDetectorTypes
{
  NSAttributedString *nsAttributedString = [self _nsAttributedStringFromAttributedString:attributedString];
  if (dataDetectorTypes == RCTTextDataDetectorTypeNone || nsAttributedString.length == 0) {
    return nsAttributedString;
  }

  // Drawing, hit testing and accessibility all need the detected data, so it is found once per string and type.
  NSMutableDictionary<NSNumber *, NSAttributedString *> *stringsByTypes =
      unwrapManagedObject(_detectedDataCache.get(attributedString, []() {
        return wrapManagedObject([NSMutableDictionary<NSNumber *, NSAttributedString *> new]);
      }));
  @synchronized(stringsByTypes) {
    NSAttributedString *result = stringsByTypes[@(dataDetectorTypes)];
    if (result == nil) {
      NSString *rootRole = RCTNSTextAttributesFromTextAttributes(
          attributedString.getBaseTextAttributes())[RCTTextAttributesAccessibilityRoleAttributeName];
      result = RCTAttributedStringWithDetectedData(nsAttributedString, dataDetectorTypes, rootRole);
      stringsByTypes[@(dataDetectorTypes)] = result;
    }
    return result;
  }
}

- (BOOL)_attributedStringHasDetectedData:(NSAttributedString *)attributedString
{
  __block BOOL hasDetectedData = NO;
  [attributedString enumerateAttribute:RCTDetectedURLAttributeName
                               inRange:NSMakeRange(0, attributedString.length)
                               options:NSAttributedStringEnumerationLongestEffectiveRangeNotRequired
                            usingBlock:^(id value, __unused NSRange range, BOOL *stop) {
                              if (value != nil) {
                                hasDetectedData = YES;
                                *stop = YES;
                              }
                            }];
  return hasDetectedData;
}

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
