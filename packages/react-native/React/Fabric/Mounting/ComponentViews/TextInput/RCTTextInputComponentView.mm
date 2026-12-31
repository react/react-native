/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTTextInputComponentView.h"

#import <react/featureflags/ReactNativeFeatureFlags.h>
#import <react/renderer/components/iostextinput/TextInputComponentDescriptor.h>
#import <react/renderer/textlayoutmanager/RCTAttributedTextUtils.h>
#import <react/renderer/textlayoutmanager/TextLayoutManager.h>
#import <react/utils/FollyConvert.h>

#import <React/RCTBackedTextInputViewProtocol.h>
#import <React/RCTBridgeModuleDecorator.h>
#import <React/RCTLocalizedString.h>
#import <React/RCTLog.h>
#import <React/RCTScrollViewComponentView.h>
#import <React/RCTUITextField.h>
#import <React/RCTUITextView.h>
#import <React/RCTUtils.h>

#import "RCTConversions.h"
#import "RCTTextInputNativeCommands.h"
#import "RCTTextInputUtils.h"

#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <react/utils/ManagedObjectWrapper.h>
#import <limits>
#import "RCTFabricComponentsPlugins.h"

/** Native iOS text field bottom keyboard offset amount */
static const CGFloat kSingleLineKeyboardBottomOffset = 15.0;

using namespace facebook::react;

@protocol RCTBackedTextInputViewInternal <NSObject>
- (void)rct_invalidatePendingTextInputEdit;
- (void)rct_enqueueTextInputEditWithRange:(NSRange)range replacementText:(NSString *)replacementText;
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST && __IPHONE_OS_VERSION_MAX_ALLOWED >= 180400
- (void)rct_setHandlesInputSuggestions:(BOOL)handlesInputSuggestions;
#endif
@end

@interface RCTUITextField (Internal) <RCTBackedTextInputViewInternal>
@end

@interface RCTUITextView (Internal) <RCTBackedTextInputViewInternal>
@end

@interface RCTTextInputComponentView () <
    RCTBackedTextInputDelegate,
    RCTTextInputViewProtocol
#if !TARGET_OS_TV
    ,
    UIDropInteractionDelegate
#endif
    >

- (BOOL)enqueueMaxLengthCorrectionIfNeeded;

@end

static NSSet<NSNumber *> *returnKeyTypesSet;

#pragma mark - Paste helpers

// `RCTBlobManager` is in another library, so it is found at runtime.
@protocol RCTTextInputPasteBlobStore <NSObject>
- (NSString *)store:(NSData *)data;
@end

// Lowercase MIME type without parameters, such as `;charset=utf-8`.
static NSString *RCTBaseMIMEType(NSString *mimeType)
{
  NSString *baseType = [mimeType componentsSeparatedByString:@";"].firstObject;
  return [baseType stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet].lowercaseString;
}

static BOOL RCTMIMETypeMatchesPatterns(NSString *mimeType, NSArray<NSString *> *patterns)
{
  NSString *lowercaseMIMEType = RCTBaseMIMEType(mimeType);
  for (NSString *pattern in patterns) {
    NSString *lowercasePattern = RCTBaseMIMEType(pattern);
    if ([lowercasePattern isEqualToString:@"*/*"] || [lowercasePattern isEqualToString:lowercaseMIMEType]) {
      return YES;
    }
    if ([lowercasePattern hasSuffix:@"/*"] &&
        [lowercaseMIMEType hasPrefix:[lowercasePattern substringToIndex:lowercasePattern.length - 1]]) {
      return YES;
    }
  }
  return NO;
}

static NSString *_Nullable RCTAcceptedPasteFileMIMEType(NSString *pasteboardType, NSArray<NSString *> *patterns)
{
  NSString *preferredMIMEType = [UTType typeWithIdentifier:pasteboardType].preferredMIMEType;
  if (preferredMIMEType == nil) {
    return nil;
  }
  // Text is pasted as text. SVG, JSON and XML conform to `UTTypeText`, but they can be files.
  NSString *mimeType = RCTBaseMIMEType(preferredMIMEType);
  if ([mimeType hasPrefix:@"text/"] || !RCTMIMETypeMatchesPatterns(mimeType, patterns)) {
    return nil;
  }
  return mimeType;
}

// Like Android, an item with plain text is pasted as text, also when it has a file type, such as the
// web archive that Safari adds to copied text.
static BOOL RCTPasteboardItemHasPlainText(NSArray<NSString *> *itemTypes)
{
  for (NSString *pasteboardType in itemTypes) {
    if ([[UTType typeWithIdentifier:pasteboardType] conformsToType:UTTypePlainText]) {
      return YES;
    }
  }
  return NO;
}

static NSString *RCTPastedFileName(NSString *pasteboardType, NSString *mimeType)
{
  NSString *baseName = @"file";
  for (NSString *kind in @[ @"image", @"video", @"audio" ]) {
    if ([mimeType hasPrefix:[kind stringByAppendingString:@"/"]]) {
      baseName = kind;
      break;
    }
  }
  NSString *extension = [UTType typeWithIdentifier:pasteboardType].preferredFilenameExtension;
  return extension != nil ? [baseName stringByAppendingPathExtension:extension] : baseName;
}

@implementation RCTTextInputComponentView {
  TextInputShadowNode::ConcreteState::Shared _state;
  UIView<RCTBackedTextInputViewProtocol, RCTBackedTextInputViewInternal> *_backedTextInputView;
  NSUInteger _mostRecentEventCount;
  NSAttributedString *_lastStringStateWasUpdatedWith;

  /*
   * UIKit uses either UITextField or UITextView as its UIKit element for <TextInput>. UITextField is for single line
   * entry, UITextView is for multiline entry. There is a problem with order of events when user types a character. In
   * UITextField (single line text entry), typing a character first triggers `onChange` event and then
   * onSelectionChange. In UITextView (multi line text entry), typing a character first triggers `onSelectionChange` and
   * then onChange. JavaScript depends on `onChange` to be called before `onSelectionChange`. This flag keeps state so
   * if UITextView is backing text input view, inside `-[RCTTextInputComponentView textInputDidChangeSelection]` we make
   * sure to call `onChange` before `onSelectionChange` and ignore next `-[RCTTextInputComponentView
   * textInputDidChange]` call.
   */
  BOOL _ignoreNextTextInputCall;

  /*
   * A flag that when set to true, `_mostRecentEventCount` won't be incremented when `[self _updateState]`
   * and delegate methods `textInputDidChange` and `textInputDidChangeSelection` will exit early.
   *
   * Setting `_backedTextInputView.attributedText` triggers delegate methods `textInputDidChange` and
   * `textInputDidChangeSelection` for multiline text input only.
   * In multiline text input this is undesirable as we don't want to be sending events for changes that JS triggered.
   */
  BOOL _comingFromJS;
  BOOL _didMoveToWindow;

  /*
   * Newly initialized default typing attributes contain a no-op NSParagraphStyle and NSShadow. These cause inequality
   * between the AttributedString backing the input and those generated from state. We store these attributes to make
   * later comparison insensitive to them.
   */
  NSDictionary<NSAttributedStringKey, id> *_originalTypingAttributes;

  BOOL _hasInputAccessoryView;
  CGSize _previousContentSize;

  /*
   * Pastes whose files are still loading.
   */
  NSUInteger _pendingPasteLoads;

  /*
   * Completes when the last paste with a pending load is sent.
   */
  dispatch_group_t _lastPasteSent;
}

#pragma mark - UIView overrides

- (instancetype)initWithFrame:(CGRect)frame
{
  if (self = [super initWithFrame:frame]) {
    const auto &defaultProps = TextInputShadowNode::defaultSharedProps();
    _props = defaultProps;

    _backedTextInputView = defaultProps->multiline ? [RCTUITextView new] : [RCTUITextField new];
    _backedTextInputView.textInputDelegate = self;
    _ignoreNextTextInputCall = NO;
    _comingFromJS = NO;
    _didMoveToWindow = NO;
    _originalTypingAttributes = [_backedTextInputView.typingAttributes copy];
    _previousContentSize = CGSizeZero;

    [self addSubview:_backedTextInputView];
    [self initializeReturnKeyType];
  }

  return self;
}

- (void)updateEventEmitter:(const EventEmitter::Shared &)eventEmitter
{
  [super updateEventEmitter:eventEmitter];

  NSMutableDictionary<NSAttributedStringKey, id> *defaultAttributes =
      [_backedTextInputView.defaultTextAttributes mutableCopy];

  defaultAttributes[RCTAttributedStringEventEmitterKey] = RCTWrapEventEmitter(_eventEmitter);

  _backedTextInputView.defaultTextAttributes = defaultAttributes;
}

- (void)didMoveToWindow
{
  [super didMoveToWindow];

  if (self.window && !_didMoveToWindow) {
    const auto &props = static_cast<const TextInputProps &>(*_props);
    if (props.autoFocus) {
      [_backedTextInputView becomeFirstResponder];
      [self scrollCursorIntoView];
    }
    _didMoveToWindow = YES;
    [self initializeReturnKeyType];
  }

  [self _restoreTextSelection];
}

// TODO: replace with registerForTraitChanges once iOS 17.0 is the lowest supported version
- (void)traitCollectionDidChange:(UITraitCollection *)previousTraitCollection
{
  [super traitCollectionDidChange:previousTraitCollection];

  if (UITraitCollection.currentTraitCollection.preferredContentSizeCategory !=
      previousTraitCollection.preferredContentSizeCategory) {
    const auto &newTextInputProps = static_cast<const TextInputProps &>(*_props);
    _backedTextInputView.defaultTextAttributes =
        RCTNSTextAttributesFromTextAttributes(newTextInputProps.getEffectiveTextAttributes(RCTFontSizeMultiplier()));
  }
}

- (void)reactUpdateResponderOffsetForScrollView:(RCTScrollViewComponentView *)scrollView
{
  if (![self isDescendantOfView:scrollView.scrollView] || !_backedTextInputView.isFirstResponder) {
    // View is outside scroll view or it's not a first responder.
    scrollView.firstResponderViewOutsideScrollView = _backedTextInputView;
    return;
  }

  UITextRange *selectedTextRange = _backedTextInputView.selectedTextRange;
  UITextSelectionRect *selection = [_backedTextInputView selectionRectsForRange:selectedTextRange].firstObject;
  CGRect focusRect;
  if (selection == nil) {
    // No active selection or caret - fallback to entire input frame
    focusRect = self.bounds;
  } else {
    // Focus on text selection frame
    focusRect = selection.rect;
    BOOL isMultiline = _props ? static_cast<const TextInputProps &>(*_props).multiline
                              : [_backedTextInputView isKindOfClass:[UITextView class]];
    if (!isMultiline) {
      focusRect.size.height += kSingleLineKeyboardBottomOffset;
    }
  }
  scrollView.firstResponderFocus = [self convertRect:focusRect toView:nil];
}

#pragma mark - RCTViewComponentView overrides

- (NSObject *)accessibilityElement
{
  return _backedTextInputView;
}

#pragma mark - RCTComponentViewProtocol

+ (ComponentDescriptorProvider)componentDescriptorProvider
{
  return concreteComponentDescriptorProvider<TextInputComponentDescriptor>();
}

- (void)updateProps:(const Props::Shared &)props oldProps:(const Props::Shared &)oldProps
{
  const auto &oldTextInputProps = static_cast<const TextInputProps &>(*_props);
  const auto &newTextInputProps = static_cast<const TextInputProps &>(*props);

  // Traits:
  BOOL needsReloadInputViews = NO;

  if (newTextInputProps.multiline != oldTextInputProps.multiline) {
    [self _setMultiline:newTextInputProps.multiline];
  }

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST && __IPHONE_OS_VERSION_MAX_ALLOWED >= 180400
  if (@available(iOS 18.4, *)) {
    const auto &context = newTextInputProps.conversationContext;
    if (context != oldTextInputProps.conversationContext || (context && !oldProps)) {
      UIConversationContext *conversationContext =
          context ? RCTTextInputConversationContextFromJSON(convertFollyDynamicToId(*context)) : nil;
      _backedTextInputView.conversationContext = conversationContext;
      // The keyboard reads the context on open, so notify UIKit if the input is already focused.
      if (_backedTextInputView.isFirstResponder) {
        [_backedTextInputView.inputDelegate conversationContext:conversationContext didChange:_backedTextInputView];
      }
    }
    [_backedTextInputView rct_setHandlesInputSuggestions:newTextInputProps.onInsertInputSuggestion];
  }
#endif

  if (newTextInputProps.traits.autocapitalizationType != oldTextInputProps.traits.autocapitalizationType) {
    _backedTextInputView.autocapitalizationType =
        RCTUITextAutocapitalizationTypeFromAutocapitalizationType(newTextInputProps.traits.autocapitalizationType);
    needsReloadInputViews = YES;
  }

  if (newTextInputProps.traits.autoCorrect != oldTextInputProps.traits.autoCorrect) {
    _backedTextInputView.autocorrectionType =
        RCTUITextAutocorrectionTypeFromOptionalBool(newTextInputProps.traits.autoCorrect);
    needsReloadInputViews = YES;
  }

  if (newTextInputProps.traits.contextMenuHidden != oldTextInputProps.traits.contextMenuHidden) {
    _backedTextInputView.contextMenuHidden = newTextInputProps.traits.contextMenuHidden;
  }

  if (newTextInputProps.traits.editable != oldTextInputProps.traits.editable) {
    _backedTextInputView.editable = newTextInputProps.traits.editable;
  }

#if !TARGET_OS_TV
  if (newTextInputProps.multiline &&
      newTextInputProps.traits.dataDetectorTypes != oldTextInputProps.traits.dataDetectorTypes) {
    _backedTextInputView.dataDetectorTypes =
        RCTUITextViewDataDetectorTypesFromStringVector(newTextInputProps.traits.dataDetectorTypes);
  }
#endif

  if (newTextInputProps.traits.enablesReturnKeyAutomatically !=
      oldTextInputProps.traits.enablesReturnKeyAutomatically) {
    _backedTextInputView.enablesReturnKeyAutomatically = newTextInputProps.traits.enablesReturnKeyAutomatically;
  }

  if (newTextInputProps.traits.keyboardAppearance != oldTextInputProps.traits.keyboardAppearance) {
    _backedTextInputView.keyboardAppearance =
        RCTUIKeyboardAppearanceFromKeyboardAppearance(newTextInputProps.traits.keyboardAppearance);
  }

  if (newTextInputProps.traits.spellCheck != oldTextInputProps.traits.spellCheck) {
    _backedTextInputView.spellCheckingType =
        RCTUITextSpellCheckingTypeFromOptionalBool(newTextInputProps.traits.spellCheck);
    needsReloadInputViews = YES;
  }

  // Without the call to reloadInputViews, a change to the capitalization, autocorrection or spell checking of the
  // focused field (the first responder) doesn't reach the keyboard until the field loses and regains focus. One
  // reload covers all three when they change together.
  if (needsReloadInputViews && _backedTextInputView.isFirstResponder) {
    [_backedTextInputView reloadInputViews];
  }

  if (newTextInputProps.traits.caretHidden != oldTextInputProps.traits.caretHidden) {
    _backedTextInputView.caretHidden = newTextInputProps.traits.caretHidden;
  }

  if (newTextInputProps.traits.clearButtonMode != oldTextInputProps.traits.clearButtonMode) {
    _backedTextInputView.clearButtonMode =
        RCTUITextFieldViewModeFromTextInputAccessoryVisibilityMode(newTextInputProps.traits.clearButtonMode);
  }

  if (newTextInputProps.traits.scrollEnabled != oldTextInputProps.traits.scrollEnabled) {
    _backedTextInputView.scrollEnabled = newTextInputProps.traits.scrollEnabled;
  }

  if (newTextInputProps.traits.secureTextEntry != oldTextInputProps.traits.secureTextEntry) {
    _backedTextInputView.secureTextEntry = newTextInputProps.traits.secureTextEntry;
  }

  if (newTextInputProps.traits.keyboardType != oldTextInputProps.traits.keyboardType) {
    _backedTextInputView.keyboardType = RCTUIKeyboardTypeFromKeyboardType(newTextInputProps.traits.keyboardType);
    // Without the call to reloadInputViews, the keyboard will not change until the textInput field (the first
    // responder) loses and regains focus.
    if (_backedTextInputView.isFirstResponder) {
      [_backedTextInputView reloadInputViews];
    }
  }

  if (newTextInputProps.traits.returnKeyType != oldTextInputProps.traits.returnKeyType) {
    _backedTextInputView.returnKeyType = RCTUIReturnKeyTypeFromReturnKeyType(newTextInputProps.traits.returnKeyType);
    if (_backedTextInputView.isFirstResponder) {
      [_backedTextInputView reloadInputViews];
    }
  }

  if (newTextInputProps.traits.textContentType != oldTextInputProps.traits.textContentType) {
    _backedTextInputView.textContentType = RCTUITextContentTypeFromString(newTextInputProps.traits.textContentType);
  }

  if (newTextInputProps.traits.passwordRules != oldTextInputProps.traits.passwordRules) {
    _backedTextInputView.passwordRules = RCTUITextInputPasswordRulesFromString(newTextInputProps.traits.passwordRules);
  }

  if (newTextInputProps.traits.smartInsertDelete != oldTextInputProps.traits.smartInsertDelete) {
    _backedTextInputView.smartInsertDeleteType =
        RCTUITextSmartInsertDeleteTypeFromOptionalBool(newTextInputProps.traits.smartInsertDelete);
  }

  if (newTextInputProps.traits.showSoftInputOnFocus != oldTextInputProps.traits.showSoftInputOnFocus) {
    [self _setShowSoftInputOnFocus:newTextInputProps.traits.showSoftInputOnFocus];
  }

  // Traits `clearTextOnFocus` and `selectTextOnFocus` were omitted intentionally here
  // because they are being checked on-demand.

  // Other props:
  if (newTextInputProps.placeholder != oldTextInputProps.placeholder) {
    _backedTextInputView.placeholder = RCTNSStringFromString(newTextInputProps.placeholder);
  }

  if (newTextInputProps.placeholderTextColor != oldTextInputProps.placeholderTextColor) {
    _backedTextInputView.placeholderColor = RCTUIColorFromSharedColor(newTextInputProps.placeholderTextColor);
  }

  if (newTextInputProps.textAttributes != oldTextInputProps.textAttributes) {
    NSMutableDictionary<NSAttributedStringKey, id> *defaultAttributes =
        RCTNSTextAttributesFromTextAttributes(newTextInputProps.getEffectiveTextAttributes(RCTFontSizeMultiplier()));
    defaultAttributes[RCTAttributedStringEventEmitterKey] =
        _backedTextInputView.defaultTextAttributes[RCTAttributedStringEventEmitterKey];
    _backedTextInputView.defaultTextAttributes = defaultAttributes;
  }

  if (newTextInputProps.selectionColor != oldTextInputProps.selectionColor) {
    _backedTextInputView.tintColor = RCTUIColorFromSharedColor(newTextInputProps.selectionColor);
  }

  if (newTextInputProps.inputAccessoryViewID != oldTextInputProps.inputAccessoryViewID) {
    _backedTextInputView.inputAccessoryViewID = RCTNSStringFromString(newTextInputProps.inputAccessoryViewID);
  }

  if (newTextInputProps.inputAccessoryViewButtonLabel != oldTextInputProps.inputAccessoryViewButtonLabel) {
    _backedTextInputView.inputAccessoryViewButtonLabel =
        RCTNSStringFromString(newTextInputProps.inputAccessoryViewButtonLabel);
  }

  if (newTextInputProps.disableKeyboardShortcuts != oldTextInputProps.disableKeyboardShortcuts) {
    _backedTextInputView.disableKeyboardShortcuts = newTextInputProps.disableKeyboardShortcuts;
  }

  if (newTextInputProps.acceptPasteTypes != oldTextInputProps.acceptPasteTypes &&
      _backedTextInputView.isFirstResponder) {
    // The keyboard reads `supportsImagePaste` when it becomes active.
    [_backedTextInputView reloadInputViews];
  }

  if (newTextInputProps.acceptDragAndDropTypes != oldTextInputProps.acceptDragAndDropTypes) {
    if (!newTextInputProps.acceptDragAndDropTypes.has_value()) {
      _backedTextInputView.acceptDragAndDropTypes = nil;
    } else {
      auto &vector = newTextInputProps.acceptDragAndDropTypes.value();
      NSMutableArray<NSString *> *array = [NSMutableArray arrayWithCapacity:vector.size()];
      for (const std::string &str : vector) {
        [array addObject:[NSString stringWithUTF8String:str.c_str()]];
      }
      _backedTextInputView.acceptDragAndDropTypes = array;
    }
  }

  [super updateProps:props oldProps:oldProps];

  [self setDefaultInputAccessoryView];
}

- (void)updateState:(const State::Shared &)state oldState:(const State::Shared &)oldState
{
  _state = std::static_pointer_cast<const TextInputShadowNode::ConcreteState>(state);

  if (!_state) {
    assert(false && "State is `null` for <TextInput> component.");
    _backedTextInputView.attributedText = nil;
    return;
  }

  auto data = _state->getData();

  if (!oldState) {
    _mostRecentEventCount = _state->getData().mostRecentEventCount;
  }

  if (_mostRecentEventCount == _state->getData().mostRecentEventCount) {
    NSAttributedString *attributedString = RCTNSAttributedStringFromAttributedStringBox(data.attributedStringBox);
    if (![attributedString.string isEqualToString:_backedTextInputView.attributedText.string]) {
      [_backedTextInputView rct_invalidatePendingTextInputEdit];
    }
    _comingFromJS = YES;
    [self _setAttributedString:attributedString];
    _comingFromJS = NO;
  }
}

- (void)updateLayoutMetrics:(const LayoutMetrics &)layoutMetrics
           oldLayoutMetrics:(const LayoutMetrics &)oldLayoutMetrics
{
  [super updateLayoutMetrics:layoutMetrics oldLayoutMetrics:oldLayoutMetrics];

  _backedTextInputView.frame =
      UIEdgeInsetsInsetRect(self.bounds, RCTUIEdgeInsetsFromEdgeInsets(layoutMetrics.borderWidth));
  _backedTextInputView.textContainerInset =
      RCTUIEdgeInsetsFromEdgeInsets(layoutMetrics.contentInsets - layoutMetrics.borderWidth);

  if (!CGSizeEqualToSize(_previousContentSize, _backedTextInputView.contentSize) && _eventEmitter) {
    _previousContentSize = _backedTextInputView.contentSize;
    static_cast<const TextInputEventEmitter &>(*_eventEmitter).onContentSizeChange([self _textInputMetrics]);
  }
}

- (void)prepareForRecycle
{
  [super prepareForRecycle];
  [_backedTextInputView rct_invalidatePendingTextInputEdit];
  _state.reset();
  _backedTextInputView.attributedText = nil;
  _mostRecentEventCount = 0;
  _comingFromJS = NO;
  _lastStringStateWasUpdatedWith = nil;
  _ignoreNextTextInputCall = NO;
  _didMoveToWindow = NO;
  // The next input does not wait for the pastes of this one.
  _pendingPasteLoads = 0;
  _lastPasteSent = nil;
  _backedTextInputView.inputAccessoryViewID = nil;
  _backedTextInputView.inputAccessoryView = nil;
  _hasInputAccessoryView = false;
  [_backedTextInputView resignFirstResponder];
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST && __IPHONE_OS_VERSION_MAX_ALLOWED >= 180400
  if (@available(iOS 18.4, *)) {
    [_backedTextInputView rct_setHandlesInputSuggestions:NO];
    _backedTextInputView.conversationContext = nil;
  }
#endif
}

#pragma mark - RCTBackedTextInputDelegate (Paste)

- (nullable NSArray<NSString *> *)_acceptPasteTypes
{
  const auto &props = static_cast<const TextInputProps &>(*_props);
  if (!props.acceptPasteTypes.has_value()) {
    return nil;
  }
  NSMutableArray<NSString *> *types = [NSMutableArray arrayWithCapacity:props.acceptPasteTypes->size()];
  for (const auto &type : props.acceptPasteTypes.value()) {
    [types addObject:[NSString stringWithUTF8String:type.c_str()]];
  }
  return types;
}

- (nullable id<RCTTextInputPasteBlobStore>)_pasteBlobStore
{
  if (!_state) {
    return nil;
  }
  RCTBridgeModuleDecorator *decorator = unwrapManagedObject(_state->getData().bridgeModuleDecorator);
  id blobModule = [decorator.moduleRegistry moduleForName:"BlobModule"];
  return [blobModule respondsToSelector:@selector(store:)] ? blobModule : nil;
}

static std::vector<TextInputEventEmitter::PasteFile> RCTStorePastedFiles(
    id<RCTTextInputPasteBlobStore> blobStore,
    NSArray<NSDictionary<NSString *, id> *> *files)
{
  std::vector<TextInputEventEmitter::PasteFile> pastedFiles;
  double lastModified = [NSDate date].timeIntervalSince1970 * 1000;
  for (NSDictionary<NSString *, id> *file in files) {
    NSData *data = file[@"data"];
    // As on the web, a file that could not be loaded is still in the event, and the error comes when JS reads
    // it: no blob has this ID.
    NSString *blobId = (data != nil ? [blobStore store:data] : nil) ?: [NSUUID UUID].UUIDString;
    pastedFiles.push_back({
        .blobId = std::string(blobId.UTF8String),
        .size = static_cast<int64_t>(data.length),
        .type = std::string([file[@"type"] UTF8String]),
        .name = std::string([file[@"name"] UTF8String]),
        .lastModified = lastModified,
    });
  }
  return pastedFiles;
}

static void RCTEmitPaste(
    const std::shared_ptr<const EventEmitter> &eventEmitter,
    Tag target,
    NSString *_Nullable text,
    std::vector<TextInputEventEmitter::PasteFile> files)
{
  if (!eventEmitter) {
    return;
  }
  TextInputEventEmitter::PasteMetrics metrics;
  metrics.target = target;
  if (text != nil) {
    metrics.types.emplace_back("text/plain");
    metrics.text = std::string(text.UTF8String ?: "");
  }
  if (!files.empty()) {
    metrics.types.emplace_back("Files");
    metrics.files = std::move(files);
  }
  static_cast<const TextInputEventEmitter &>(*eventEmitter).onPaste(metrics);
}

- (BOOL)textInputShouldPaste
{
#if TARGET_OS_TV
  return YES;
#else
  NSArray<NSString *> *acceptPasteTypes = [self _acceptPasteTypes];
  if (acceptPasteTypes == nil) {
    return YES;
  }

  UIPasteboard *pasteboard = [UIPasteboard generalPasteboard];
  // `pasteboard.string` has only the first item. UIKit inserts the strings of all items, joined with a space.
  NSArray<NSString *> *strings = pasteboard.hasStrings ? pasteboard.strings : nil;
  NSString *text = strings.count > 0 ? [strings componentsJoinedByString:@" "] : nil;
  if (text == nil && pasteboard.hasURLs) {
    text = pasteboard.URL.absoluteString;
  }

  // Accepted files, as item index and type. They are loaded off the main thread.
  NSMutableArray<NSDictionary<NSString *, id> *> *pendingFiles = [NSMutableArray new];
  NSArray<NSArray<NSString *> *> *typesPerItem = [pasteboard pasteboardTypesForItemSet:nil];
  if (acceptPasteTypes.count > 0) {
    [typesPerItem enumerateObjectsUsingBlock:^(NSArray<NSString *> *itemTypes, NSUInteger index, BOOL *stop) {
      if (RCTPasteboardItemHasPlainText(itemTypes)) {
        return;
      }
      // Pasteboard types are ordered by fidelity.
      for (NSString *pasteboardType in itemTypes) {
        NSString *mimeType = RCTAcceptedPasteFileMIMEType(pasteboardType, acceptPasteTypes);
        if (mimeType == nil) {
          continue;
        }
        [pendingFiles addObject:@{
          @"index" : @(index),
          @"pasteboardType" : pasteboardType,
          @"type" : mimeType,
          @"name" : RCTPastedFileName(pasteboardType, mimeType),
        }];
        break;
      }
    }];
  }

  // Without the Blob module, no file can be delivered. The default paste then runs, so the paste is not lost.
  id<RCTTextInputPasteBlobStore> blobStore = pendingFiles.count > 0 ? [self _pasteBlobStore] : nil;
  if (pendingFiles.count > 0 && blobStore == nil) {
    RCTLogWarn(@"TextInput: the Blob module is not available, so pasted files are not delivered to onPaste.");
    [pendingFiles removeAllObjects];
  }
  BOOL hasFiles = pendingFiles.count > 0;

  // Each item gives at most one file. When all items are files, do not paste their text form, such as SVG source.
  // When only some items are files, UIKit pastes the whole pasteboard, so the text form of the file items is
  // inserted too, because iOS cannot paste only some items. No app that makes such a clip is known.
  if (hasFiles && pendingFiles.count == typesPerItem.count) {
    text = nil;
  }

  if (hasFiles || _pendingPasteLoads > 0) {
    [self _emitPasteWithText:text
                loadingFiles:pendingFiles
               itemProviders:hasFiles ? pasteboard.itemProviders : @[]
                   blobStore:blobStore];
  } else {
    RCTEmitPaste(_eventEmitter, self.tag, text, {});
  }

  // With only files, skip the default paste.
  return text != nil || !hasFiles;
#endif
}

- (BOOL)textInputCanPasteAcceptedContent
{
#if TARGET_OS_TV
  return NO;
#else
  NSArray<NSString *> *acceptPasteTypes = [self _acceptPasteTypes];
  if (acceptPasteTypes.count == 0) {
    return NO;
  }
  for (NSArray<NSString *> *itemTypes in [[UIPasteboard generalPasteboard] pasteboardTypesForItemSet:nil]) {
    if (RCTPasteboardItemHasPlainText(itemTypes)) {
      continue;
    }
    for (NSString *pasteboardType in itemTypes) {
      if (RCTAcceptedPasteFileMIMEType(pasteboardType, acceptPasteTypes) != nil) {
        return YES;
      }
    }
  }
  return NO;
#endif
}

- (BOOL)textInputSupportsImagePaste
{
  for (NSString *pattern in [self _acceptPasteTypes]) {
    NSString *lowercasePattern = RCTBaseMIMEType(pattern);
    if ([lowercasePattern isEqualToString:@"*/*"] || [lowercasePattern hasPrefix:@"image/"]) {
      return YES;
    }
  }
  return NO;
}

/*
 * Loads the files off the main thread, then sends the event. The loads start during the paste, so they still
 * finish when the clipboard changes later. Pastes into this input are sent in paste order, so a paste without
 * files also waits while an earlier load is pending.
 */
- (void)_emitPasteWithText:(nullable NSString *)text
              loadingFiles:(NSArray<NSDictionary<NSString *, id> *> *)pendingFiles
             itemProviders:(NSArray<NSItemProvider *> *)itemProviders
                 blobStore:(nullable id<RCTTextInputPasteBlobStore>)blobStore
{
  // The view can be recycled for another input before the load finishes, so the event goes to the emitter of
  // the input that received the paste.
  std::shared_ptr<const EventEmitter> eventEmitter = _eventEmitter;
  Tag target = self.tag;
  _pendingPasteLoads++;
  dispatch_group_t group = dispatch_group_create();
  // `sent` completes when this paste is sent. The next paste into this input waits for it.
  dispatch_group_t previousPasteSent = _lastPasteSent;
  dispatch_group_t sent = dispatch_group_create();
  dispatch_group_enter(sent);
  _lastPasteSent = sent;
  if (previousPasteSent != nil) {
    dispatch_group_enter(group);
    dispatch_group_notify(previousPasteSent, dispatch_get_main_queue(), ^{
      dispatch_group_leave(group);
    });
  }
  // A file whose load fails stays without `data`.
  NSMutableArray<NSDictionary<NSString *, id> *> *loadedFiles = [pendingFiles mutableCopy];
  [pendingFiles enumerateObjectsUsingBlock:^(NSDictionary<NSString *, id> *file, NSUInteger fileIndex, BOOL *stop) {
    NSUInteger itemIndex = [file[@"index"] unsignedIntegerValue];
    if (itemIndex >= itemProviders.count) {
      return;
    }
    NSString *pasteboardType = file[@"pasteboardType"];
    dispatch_group_enter(group);
    [itemProviders[itemIndex]
        loadDataRepresentationForTypeIdentifier:pasteboardType
                              completionHandler:^(NSData *data, NSError *error) {
                                if (data != nil) {
                                  @synchronized(loadedFiles) {
                                    loadedFiles[fileIndex] = @{
                                      @"data" : data,
                                      @"type" : file[@"type"],
                                      @"name" : file[@"name"],
                                    };
                                  }
                                } else {
                                  RCTLogWarn(@"TextInput: could not read pasted content of type %@", pasteboardType);
                                }
                                dispatch_group_leave(group);
                              }];
  }];

  __weak __typeof(self) weakSelf = self;
  dispatch_group_notify(group, dispatch_get_main_queue(), ^{
    __typeof(self) strongSelf = weakSelf;
    // The input can unmount, lose `onPaste` or become another input during the load. Then nothing would receive
    // the event and free its blobs, so the files are not stored.
    if (strongSelf != nil && strongSelf->_eventEmitter == eventEmitter) {
      strongSelf->_pendingPasteLoads--;
      if ([strongSelf _acceptPasteTypes] != nil) {
        NSArray<NSDictionary<NSString *, id> *> *files;
        @synchronized(loadedFiles) {
          files = [loadedFiles copy];
        }
        RCTEmitPaste(eventEmitter, target, text, RCTStorePastedFiles(blobStore, files));
      }
    }
    dispatch_group_leave(sent);
  });
}

#pragma mark - RCTBackedTextInputDelegate

- (BOOL)textInputShouldBeginEditing
{
  return YES;
}

- (void)textInputDidBeginEditing
{
  if (_eventEmitter) {
    static_cast<const TextInputEventEmitter &>(*_eventEmitter).onFocus([self _textInputMetrics]);
  }
}

- (BOOL)textInputShouldEndEditing
{
  return YES;
}

- (void)textInputDidEndEditing
{
  if (_eventEmitter) {
    static_cast<const TextInputEventEmitter &>(*_eventEmitter).onEndEditing([self _textInputMetrics]);
    static_cast<const TextInputEventEmitter &>(*_eventEmitter).onBlur([self _textInputMetrics]);
  }
}

- (BOOL)textInputShouldSubmitOnReturn
{
  const SubmitBehavior submitBehavior = [self getSubmitBehavior];
  const BOOL shouldSubmit = submitBehavior == SubmitBehavior::Submit || submitBehavior == SubmitBehavior::BlurAndSubmit;
  // We send `submit` event here, in `textInputShouldSubmitOnReturn`
  // (not in `textInputDidReturn)`, because of semantic of the event:
  // `onSubmitEditing` is called when "Submit" button
  // (the blue key on onscreen keyboard) did pressed
  // (no connection to any specific "submitting" process).

  if (_eventEmitter && shouldSubmit) {
    static_cast<const TextInputEventEmitter &>(*_eventEmitter).onSubmitEditing([self _textInputMetrics]);
  }
  return shouldSubmit;
}

- (BOOL)textInputShouldReturn
{
  return [self getSubmitBehavior] == SubmitBehavior::BlurAndSubmit;
}

- (void)textInputDidReturn
{
  // Does nothing.
}

- (NSString *)textInputShouldChangeText:(NSString *)text inRange:(NSRange)range
{
  const auto &props = static_cast<const TextInputProps &>(*_props);

  if (!_backedTextInputView.textWasPasted) {
    if (_eventEmitter) {
      const auto &textInputEventEmitter = static_cast<const TextInputEventEmitter &>(*_eventEmitter);
      textInputEventEmitter.onKeyPress({
          .text = RCTStringFromNSString(text),
          .eventCount = static_cast<int>(_mostRecentEventCount),
      });
    }
  }

  if (facebook::react::ReactNativeFeatureFlags::deferTextInputTruncationIOS() &&
      _backedTextInputView.markedTextRange != nil) {
    return text;
  }

  if (props.maxLength < std::numeric_limits<int>::max()) {
    NSInteger allowedLength = props.maxLength - _backedTextInputView.attributedText.string.length + range.length;

    if (allowedLength > 0 && text.length > allowedLength) {
      // make sure unicode characters that are longer than 16 bits (such as emojis) are not cut off
      NSRange cutOffCharacterRange = [text rangeOfComposedCharacterSequenceAtIndex:allowedLength - 1];
      if (cutOffCharacterRange.location + cutOffCharacterRange.length > allowedLength) {
        // the character at the length limit takes more than 16bits, truncation should end at the character before
        allowedLength = cutOffCharacterRange.location;
      }
    }

    if (allowedLength <= 0) {
      return nil;
    }

    return allowedLength > text.length ? text : [text substringToIndex:allowedLength];
  }

  return text;
}

- (BOOL)textInputShouldChangeTextInRange:(NSRange)range replacementText:(NSString *)text
{
  return YES;
}

- (BOOL)enqueueMaxLengthCorrectionIfNeeded
{
  if (!facebook::react::ReactNativeFeatureFlags::deferTextInputTruncationIOS() ||
      _backedTextInputView.markedTextRange != nil) {
    return NO;
  }

  const auto &props = static_cast<const TextInputProps &>(*_props);
  NSString *text = _backedTextInputView.attributedText.string;
  if (props.maxLength < 0 || text.length <= static_cast<NSUInteger>(props.maxLength)) {
    return NO;
  }

  auto truncationLocation = static_cast<NSUInteger>(props.maxLength);
  if (truncationLocation > 0) {
    NSRange characterRange = [text rangeOfComposedCharacterSequenceAtIndex:truncationLocation - 1];
    if (NSMaxRange(characterRange) > truncationLocation) {
      truncationLocation = characterRange.location;
    }
  }

  [_backedTextInputView
      rct_enqueueTextInputEditWithRange:NSMakeRange(truncationLocation, text.length - truncationLocation)
                        replacementText:@""];
  return YES;
}

- (void)textInputDidChange
{
  if (_comingFromJS) {
    return;
  }

  if ([self enqueueMaxLengthCorrectionIfNeeded]) {
    return;
  }

  if (_ignoreNextTextInputCall && [_lastStringStateWasUpdatedWith isEqual:_backedTextInputView.attributedText]) {
    _ignoreNextTextInputCall = NO;
    return;
  }

  [self _updateState];

  if (_eventEmitter) {
    const auto &textInputEventEmitter = static_cast<const TextInputEventEmitter &>(*_eventEmitter);
    textInputEventEmitter.onChange([self _textInputMetrics]);
  }
}

- (void)textInputDidChangeSelection
{
  if (_comingFromJS) {
    return;
  }

  if ([self enqueueMaxLengthCorrectionIfNeeded]) {
    return;
  }

  // T207198334: Setting a new AttributedString (_comingFromJS) will trigger a selection change before the backing
  // string is updated, so indicies won't point to what we want yet. Only respond to user selection change, and let
  // `_setAttributedString` handle updating typing attributes if content changes.
  [self _updateTypingAttributes];

  const auto &props = static_cast<const TextInputProps &>(*_props);
  if (props.multiline && ![_lastStringStateWasUpdatedWith isEqual:_backedTextInputView.attributedText]) {
    [self textInputDidChange];
    _ignoreNextTextInputCall = YES;
  }

  if (_eventEmitter) {
    static_cast<const TextInputEventEmitter &>(*_eventEmitter).onSelectionChange([self _textInputMetrics]);
  }
}

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST && __IPHONE_OS_VERSION_MAX_ALLOWED >= 180400
- (void)textInputDidInsertInputSuggestion:(UIInputSuggestion *)suggestion API_AVAILABLE(ios(18.4))
{
  if (!_eventEmitter) {
    return;
  }

  TextInputEventEmitter::InputSuggestionMetrics metrics;
  if ([suggestion isKindOfClass:[UISmartReplySuggestion class]]) {
    metrics.kind = TextInputEventEmitter::InputSuggestionKind::SmartReply;
    metrics.smartReply = RCTStringFromNSString(((UISmartReplySuggestion *)suggestion).smartReply ?: @"");
  } else {
#if __IPHONE_OS_VERSION_MAX_ALLOWED >= 270000
    if (@available(iOS 27.0, *)) {
      if ([suggestion isKindOfClass:[UIPhotoSearchSuggestion class]]) {
        UIPhotoSearchSuggestion *photoSearch = (UIPhotoSearchSuggestion *)suggestion;
        auto toVector = [](NSArray<NSString *> *values) {
          std::vector<std::string> result;
          result.reserve(values.count);
          for (NSString *value in values) {
            result.push_back(RCTStringFromNSString(value));
          }
          return result;
        };
        metrics.kind = TextInputEventEmitter::InputSuggestionKind::PhotoSearch;
        metrics.whoValues = toVector(photoSearch.whoValues);
        metrics.whatValues = toVector(photoSearch.whatValues);
        metrics.whereValues = toVector(photoSearch.whereValues);
        metrics.whenValues = toVector(photoSearch.whenValues);
      }
    }
#endif
  }
  static_cast<const TextInputEventEmitter &>(*_eventEmitter).onInsertInputSuggestion(metrics);
}
#endif

#pragma mark - RCTBackedTextInputDelegate (UIScrollViewDelegate)

- (void)scrollViewDidScroll:(UIScrollView *)scrollView
{
  if (_eventEmitter) {
    auto metrics = [self _textInputMetrics];
    metrics.responderIgnoreScroll = !(scrollView.isDragging || scrollView.isDecelerating);
    static_cast<const TextInputEventEmitter &>(*_eventEmitter).onScroll(metrics);
  }
}

#pragma mark - Native Commands

- (void)handleCommand:(const NSString *)commandName args:(const NSArray *)args
{
  RCTTextInputHandleCommand(self, commandName, args);
}

#if TARGET_OS_TV
- (UIView *)viewToFocus
{
  return _backedTextInputView;
}
#endif

- (void)focus
{
#if TARGET_OS_TV
  [super focus];
#else
  [_backedTextInputView becomeFirstResponder];
#endif

  const auto &props = static_cast<const TextInputProps &>(*_props);

  if (props.traits.clearTextOnFocus) {
    _backedTextInputView.attributedText = nil;
    [self textInputDidChange];
  }

  if (props.traits.selectTextOnFocus) {
    [_backedTextInputView selectAll:nil];
    [self textInputDidChangeSelection];
  }

  [self scrollCursorIntoView];
}

- (void)blur
{
  [_backedTextInputView resignFirstResponder];
}

- (void)setTextAndSelection:(NSInteger)eventCount
                      value:(NSString *__nullable)value
                      start:(NSInteger)start
                        end:(NSInteger)end
{
  if (_mostRecentEventCount != eventCount) {
    return;
  }
  [_backedTextInputView rct_invalidatePendingTextInputEdit];
  _comingFromJS = YES;
  if (value && ![value isEqualToString:_backedTextInputView.attributedText.string]) {
    NSAttributedString *attributedString =
        [[NSAttributedString alloc] initWithString:value attributes:_backedTextInputView.defaultTextAttributes];
    [self _setAttributedString:attributedString];
    [self _updateState];
  }

  UITextPosition *startPosition = [_backedTextInputView positionFromPosition:_backedTextInputView.beginningOfDocument
                                                                      offset:start];
  UITextPosition *endPosition = [_backedTextInputView positionFromPosition:_backedTextInputView.beginningOfDocument
                                                                    offset:end];

  if (startPosition && endPosition) {
    UITextRange *range = [_backedTextInputView textRangeFromPosition:startPosition toPosition:endPosition];
    [_backedTextInputView setSelectedTextRange:range notifyDelegate:NO];
    // ensure we scroll to the selected position
    NSInteger offsetEnd = [_backedTextInputView offsetFromPosition:_backedTextInputView.beginningOfDocument
                                                        toPosition:range.end];
    [_backedTextInputView scrollRangeToVisible:NSMakeRange(offsetEnd, 0)];
  }
  _comingFromJS = NO;
}

#pragma mark - Default input accessory view

- (NSString *)returnKeyTypeToString:(UIReturnKeyType)returnKeyType
{
  switch (returnKeyType) {
    case UIReturnKeyGo:
      return RCTLocalizedString("Go", "keyboard return key button label for go action");
    case UIReturnKeyNext:
      return RCTLocalizedString("Next", "keyboard return key button label for next action");
    case UIReturnKeySearch:
      return RCTLocalizedString("Search", "keyboard return key button label for search action");
    case UIReturnKeySend:
      return RCTLocalizedString("Send", "keyboard return key button label for send action");
    case UIReturnKeyYahoo:
      return RCTLocalizedString("Yahoo", "keyboard return key button label for Yahoo");
    case UIReturnKeyGoogle:
      return RCTLocalizedString("Google", "keyboard return key button label for Google");
    case UIReturnKeyRoute:
      return RCTLocalizedString("Route", "keyboard return key button label for route action");
    case UIReturnKeyJoin:
      return RCTLocalizedString("Join", "keyboard return key button label for join action");
    case UIReturnKeyEmergencyCall:
      return RCTLocalizedString("Emergency Call", "keyboard return key button label for emergency call action");
    default:
      return RCTLocalizedString("Done", "keyboard return key button label for done action");
  }
}

- (void)initializeReturnKeyType
{
  returnKeyTypesSet = [NSSet setWithObjects:@(UIReturnKeyDone),
                                            @(UIReturnKeyGo),
                                            @(UIReturnKeyNext),
                                            @(UIReturnKeySearch),
                                            @(UIReturnKeySend),
                                            @(UIReturnKeyYahoo),
                                            @(UIReturnKeyGoogle),
                                            @(UIReturnKeyRoute),
                                            @(UIReturnKeyJoin),
                                            @(UIReturnKeyRoute),
                                            @(UIReturnKeyEmergencyCall),
                                            nil];
}

- (void)setDefaultInputAccessoryView
{
  // InputAccessoryView component sets the inputAccessoryView when inputAccessoryViewID exists
  if (_backedTextInputView.inputAccessoryViewID) {
    if (_backedTextInputView.isFirstResponder) {
      [_backedTextInputView reloadInputViews];
    }
    return;
  }

  UIKeyboardType keyboardType = _backedTextInputView.keyboardType;
  UIReturnKeyType returnKeyType = _backedTextInputView.returnKeyType;
  NSString *inputAccessoryViewButtonLabel = _backedTextInputView.inputAccessoryViewButtonLabel;

  BOOL containsKeyType = [returnKeyTypesSet containsObject:@(returnKeyType)];
  BOOL containsInputAccessoryViewButtonLabel = inputAccessoryViewButtonLabel != nil;

  // These keyboard types (all are number pads) don't have a "returnKey" button by default,
  // so we create an `inputAccessoryView` with this button for them.
  BOOL shouldHaveInputAccessoryView =
      (keyboardType == UIKeyboardTypeNumberPad || keyboardType == UIKeyboardTypePhonePad ||
       keyboardType == UIKeyboardTypeDecimalPad || keyboardType == UIKeyboardTypeASCIICapableNumberPad) &&
      (containsKeyType || containsInputAccessoryViewButtonLabel);

  if (_hasInputAccessoryView == shouldHaveInputAccessoryView) {
    return;
  }

  _hasInputAccessoryView = shouldHaveInputAccessoryView;

#if !TARGET_OS_TV
  if (shouldHaveInputAccessoryView) {
    NSString *buttonLabel = inputAccessoryViewButtonLabel != nil ? inputAccessoryViewButtonLabel
                                                                 : [self returnKeyTypeToString:returnKeyType];

    UIToolbar *toolbarView = [UIToolbar new];
    [toolbarView sizeToFit];
    UIBarButtonItem *flexibleSpace =
        [[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemFlexibleSpace target:nil action:nil];
    UIBarButtonItem *doneButton = [[UIBarButtonItem alloc] initWithTitle:buttonLabel
                                                                   style:UIBarButtonItemStylePlain
                                                                  target:self
                                                                  action:@selector(handleInputAccessoryDoneButton)];
    toolbarView.items = @[ flexibleSpace, doneButton ];
    _backedTextInputView.inputAccessoryView = toolbarView;
  } else {
    _backedTextInputView.inputAccessoryView = nil;
  }
#endif

  if (_backedTextInputView.isFirstResponder) {
    [_backedTextInputView reloadInputViews];
  }
}

- (void)handleInputAccessoryDoneButton
{
  // Ignore the value of whether we submitted; just make sure the submit event is called if necessary.
  [self textInputShouldSubmitOnReturn];
  if ([self textInputShouldReturn]) {
    [_backedTextInputView endEditing:YES];
  }
}

#pragma mark - Other

- (TextInputEventEmitter::Metrics)_textInputMetrics
{
  return {
      .text = RCTStringFromNSString(_backedTextInputView.attributedText.string),
      .selectionRange = [self _selectionRange],
      .contentSize = RCTSizeFromCGSize(_backedTextInputView.contentSize),
      .contentOffset = RCTPointFromCGPoint(_backedTextInputView.contentOffset),
      .contentInset = RCTEdgeInsetsFromUIEdgeInsets(_backedTextInputView.contentInset),
      .eventCount = static_cast<int>(_mostRecentEventCount),
      .layoutMeasurement = RCTSizeFromCGSize(_backedTextInputView.bounds.size),
      .zoomScale = _backedTextInputView.zoomScale,
  };
}

- (void)_updateState
{
  if (!_state) {
    return;
  }
  NSAttributedString *attributedString = _backedTextInputView.attributedText;
  auto data = _state->getData();
  _lastStringStateWasUpdatedWith = attributedString;
  data.attributedStringBox = RCTAttributedStringBoxFromNSAttributedString(attributedString);
  _mostRecentEventCount += _comingFromJS ? 0 : 1;
  data.mostRecentEventCount = _mostRecentEventCount;
  _state->updateState(std::move(data));
}

- (AttributedString::Range)_selectionRange
{
  UITextRange *selectedTextRange = _backedTextInputView.selectedTextRange;
  NSInteger start = [_backedTextInputView offsetFromPosition:_backedTextInputView.beginningOfDocument
                                                  toPosition:selectedTextRange.start];
  NSInteger end = [_backedTextInputView offsetFromPosition:_backedTextInputView.beginningOfDocument
                                                toPosition:selectedTextRange.end];
  return AttributedString::Range{.location = (int)start, .length = (int)(end - start)};
}

- (void)_restoreTextSelection
{
  [self _restoreTextSelectionAndIgnoreCaretChange:NO];
}

- (void)_restoreTextSelectionAndIgnoreCaretChange:(BOOL)ignore
{
  const auto &selection = static_cast<const TextInputProps &>(*_props).selection;
  if (!selection.has_value()) {
    return;
  }
  auto start = [_backedTextInputView positionFromPosition:_backedTextInputView.beginningOfDocument
                                                   offset:selection->start];
  auto end = [_backedTextInputView positionFromPosition:_backedTextInputView.beginningOfDocument offset:selection->end];
  auto range = [_backedTextInputView textRangeFromPosition:start toPosition:end];
  if (ignore && range.empty) {
    return;
  }
  [_backedTextInputView setSelectedTextRange:range notifyDelegate:YES];
}

- (void)_setAttributedString:(NSAttributedString *)attributedString
{
  if ([self _textOf:attributedString equals:_backedTextInputView.attributedText]) {
    return;
  }
  UITextRange *selectedRange = _backedTextInputView.selectedTextRange;
  NSInteger oldTextLength = _backedTextInputView.attributedText.string.length;
  _backedTextInputView.attributedText = attributedString;
  // A single-line input that is not being edited has no cursor to keep: UIKit places one when editing begins.
  // Restoring it anyway makes UIKit scroll the field editor to it when the text doesn't fit, and the editor keeps
  // that offset after the text fits again, so text typed later in this view (also after recycling) is drawn too high.
  BOOL isMultiline = _props ? static_cast<const TextInputProps &>(*_props).multiline
                            : [_backedTextInputView isKindOfClass:[UITextView class]];
  if (isMultiline || _backedTextInputView.isFirstResponder) {
    // Updating the UITextView attributedText, for example changing the lineHeight, the color or adding
    // a new paragraph with \n, causes the cursor to move to the end of the Text and scroll.
    // This is fixed by restoring the cursor position and scrolling to that position (iOS issue 652653).
    // Maintaining a cursor position relative to the end of the old text.
    NSInteger offsetStart = [_backedTextInputView offsetFromPosition:_backedTextInputView.beginningOfDocument
                                                          toPosition:selectedRange.start];
    NSInteger offsetFromEnd = oldTextLength - offsetStart;
    NSInteger newOffset = attributedString.string.length - offsetFromEnd;
    UITextPosition *position = [_backedTextInputView positionFromPosition:_backedTextInputView.beginningOfDocument
                                                                   offset:newOffset];
    [_backedTextInputView setSelectedTextRange:[_backedTextInputView textRangeFromPosition:position toPosition:position]
                                notifyDelegate:YES];
    [_backedTextInputView scrollRangeToVisible:NSMakeRange(offsetStart, 0)];
  }

  // A zero-length selection range can cause the caret position to change on iOS,
  // and we have already updated the caret position, so we can safely ignore caret changing in this place.
  [self _restoreTextSelectionAndIgnoreCaretChange:YES];
  [self _updateTypingAttributes];
  _lastStringStateWasUpdatedWith = attributedString;
}

// Ensure that newly typed text will inherit any custom attributes. We follow the logic of RN Android, where attributes
// to the left of the cursor are copied into new text, unless we are at the start of the field, in which case we will
// copy the attributes from text to the right. This allows consistency between backed input and new AttributedText
// https://github.com/facebook/react-native/blob/3102a58df38d96f3dacef0530e4dbb399037fcd2/packages/react-native/ReactAndroid/src/main/java/com/facebook/react/views/text/internal/span/SetSpanOperation.kt#L30
- (void)_updateTypingAttributes
{
  if (_backedTextInputView.attributedText.length > 0 && _backedTextInputView.selectedTextRange != nil) {
    NSUInteger offsetStart = [_backedTextInputView offsetFromPosition:_backedTextInputView.beginningOfDocument
                                                           toPosition:_backedTextInputView.selectedTextRange.start];

    NSUInteger samplePoint = offsetStart == 0 ? 0 : offsetStart - 1;
    _backedTextInputView.typingAttributes = [_backedTextInputView.attributedText attributesAtIndex:samplePoint
                                                                                    effectiveRange:NULL];
  }
}

- (void)scrollCursorIntoView
{
  UITextRange *selectedRange = _backedTextInputView.selectedTextRange;
  if (selectedRange.empty) {
    NSInteger offsetStart = [_backedTextInputView offsetFromPosition:_backedTextInputView.beginningOfDocument
                                                          toPosition:selectedRange.start];
    [_backedTextInputView scrollRangeToVisible:NSMakeRange(offsetStart, 0)];
  }
}

- (void)_setMultiline:(BOOL)multiline
{
  UIView *containerView = _backedTextInputView.superview ?: self;
  [_backedTextInputView removeFromSuperview];
  UIView<RCTBackedTextInputViewProtocol, RCTBackedTextInputViewInternal> *backedTextInputView =
      multiline ? [RCTUITextView new] : [RCTUITextField new];
  backedTextInputView.frame = _backedTextInputView.frame;
  RCTCopyBackedTextInput(_backedTextInputView, backedTextInputView);
  _backedTextInputView = backedTextInputView;
  [containerView addSubview:_backedTextInputView];
}

- (void)_setShowSoftInputOnFocus:(BOOL)showSoftInputOnFocus
{
  if (showSoftInputOnFocus) {
    // Resets to default keyboard.
    _backedTextInputView.inputView = nil;

    // Without the call to reloadInputViews, the keyboard will not change until the textInput field (the first
    // responder) loses and regains focus.
    if (_backedTextInputView.isFirstResponder) {
      [_backedTextInputView reloadInputViews];
    }
  } else {
    // Hides keyboard, but keeps blinking cursor.
    _backedTextInputView.inputView = [UIView new];
  }
}

- (BOOL)_textOf:(NSAttributedString *)newText equals:(NSAttributedString *)oldText
{
  // When the dictation is running we can't update the attributed text on the backed up text view
  // because setting the attributed string will kill the dictation. This means that we can't impose
  // the settings on a dictation.
  // Similarly, when the user is in the middle of inputting some text in Japanese/Chinese, there will be styling on the
  // text that we should disregard. See
  // https://developer.apple.com/documentation/uikit/uitextinput/1614489-markedtextrange?language=objc for more info.
  // Also, updating the attributed text while inputting Korean language will break input mechanism.
  // If the user added an emoji, the system adds a font attribute for the emoji and stores the original font in
  // NSOriginalFont. Lastly, when entering a password, etc., there will be additional styling on the field as the native
  // text view handles showing the last character for a split second.
  __block BOOL fontHasBeenUpdatedBySystem = false;
  [oldText enumerateAttribute:@"NSOriginalFont"
                      inRange:NSMakeRange(0, oldText.length)
                      options:0
                   usingBlock:^(id value, NSRange range, BOOL *stop) {
                     if (value) {
                       fontHasBeenUpdatedBySystem = true;
                     }
                   }];

  BOOL shouldFallbackDictation = [_backedTextInputView.textInputMode.primaryLanguage isEqualToString:@"dictation"];
  if (@available(iOS 16.0, *)) {
    shouldFallbackDictation = shouldFallbackDictation || _backedTextInputView.dictationRecognizing;
  }

  BOOL shouldFallbackToBareTextComparison = shouldFallbackDictation ||
      [_backedTextInputView.textInputMode.primaryLanguage isEqualToString:@"ko-KR"] ||
      _backedTextInputView.markedTextRange || _backedTextInputView.isSecureTextEntry || fontHasBeenUpdatedBySystem;

  if (shouldFallbackToBareTextComparison) {
    return [newText.string isEqualToString:oldText.string];
  } else {
    return RCTIsAttributedStringEffectivelySame(
        newText, oldText, _originalTypingAttributes, static_cast<const TextInputProps &>(*_props).textAttributes);
  }
}

- (SubmitBehavior)getSubmitBehavior
{
  const auto &props = static_cast<const TextInputProps &>(*_props);
  return props.getNonDefaultSubmitBehavior();
}

@end

Class<RCTComponentViewProtocol> RCTTextInputCls(void)
{
  return RCTTextInputComponentView.class;
}
