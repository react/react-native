/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTLog.h>
#import <React/RCTTextInputComponentView.h>
#import <React/RCTUITextView.h>
#import <XCTest/XCTest.h>
#import <react/renderer/components/iostextinput/TextInputProps.h>
#import <react/renderer/core/RawPropsParser.h>
#import <react/utils/FollyConvert.h>

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST && __IPHONE_OS_VERSION_MAX_ALLOWED >= 180400
using namespace facebook::react;

@interface RCTTestInputSuggestionDelegate : NSObject <RCTBackedTextInputDelegate>
@property (nonatomic, strong, nullable) id receivedSuggestion;
@end

@implementation RCTTestInputSuggestionDelegate
- (BOOL)textInputShouldBeginEditing
{
  return YES;
}
- (void)textInputDidBeginEditing
{
}
- (BOOL)textInputShouldEndEditing
{
  return YES;
}
- (void)textInputDidEndEditing
{
}
- (BOOL)textInputShouldReturn
{
  return YES;
}
- (void)textInputDidReturn
{
}
- (BOOL)textInputShouldSubmitOnReturn
{
  return NO;
}
- (NSString *)textInputShouldChangeText:(NSString *)text inRange:(__unused NSRange)range
{
  return text;
}
- (void)textInputDidChange
{
}
- (void)textInputDidChangeSelection
{
}
- (void)textInputDidInsertInputSuggestion:(UIInputSuggestion *)suggestion API_AVAILABLE(ios(18.4))
{
  _receivedSuggestion = suggestion;
}
@end

static UIView<UITextInput> *backedTextInput(RCTTextInputComponentView *view)
{
  return [view valueForKey:@"_backedTextInputView"];
}

static std::shared_ptr<const TextInputProps> parseTextInputProps(
    NSDictionary *values,
    const TextInputProps &source = TextInputProps{})
{
  ContextContainer contextContainer;
  PropsParserContext parserContext{-1, contextContainer};
  RawPropsParser parser;
  parser.prepare<TextInputProps>();
  RawProps raw(convertIdToFollyDynamic(values));
  raw.parse(parser);
  return std::make_shared<TextInputProps>(parserContext, source, raw);
}

@interface RCTTextInputConversationContextTests : XCTestCase
@end

@implementation RCTTextInputConversationContextTests

- (void)testConversationContextPropsMapToUIKit
{
  if (@available(iOS 18.4, *)) {
    RCTTextInputComponentView *view = [RCTTextInputComponentView new];
    NSDictionary *entry = @{
      @"text" : @"Can we move the meeting?",
      @"senderIdentifier" : @"alex",
      @"sentDate" : @1750,
      @"entryIdentifier" : @"incoming",
      @"replyThreadIdentifier" : @"previous",
      @"primaryRecipientIdentifiers" : @[ @"me" ],
    };
    NSMutableDictionary *context = [@{
      @"kind" : @"base",
      @"threadIdentifier" : @"thread",
      @"selfIdentifiers" : @[ @"me", @"alias", @"me" ],
      @"responsePrimaryRecipientIdentifiers" : @[ @"alex" ],
      @"participantNameByIdentifier" : @{
        @"alex" : @{
          @"namePrefix" : @"Dr.",
          @"givenName" : @"Alex",
          @"middleName" : @"C.",
          @"familyName" : @"Rivera",
          @"nameSuffix" : @"Jr.",
          @"nickname" : @"Lex",
          @"phoneticRepresentation" : @{@"givenName" : @"Aleks"},
        },
      },
      @"entries" : @[ entry, @{}, @{@"sentDate" : @YES}, @{@"sentDate" : @(NAN)} ],
    } mutableCopy];

    auto baseProps = parseTextInputProps(@{@"conversationContext" : context});
    NSMutableArray<NSString *> *warnings = [NSMutableArray new];
    RCTLogFunction previousLogFunction = RCTGetLogFunction();
    RCTSetLogFunction(
        ^(RCTLogLevel level,
          __unused RCTLogSource source,
          __unused NSString *fileName,
          __unused NSNumber *lineNumber,
          NSString *message) {
          if (level == RCTLogLevelWarning && [message containsString:@"skipped entry"]) {
            [warnings addObject:message];
          }
        });
    [view updateProps:baseProps oldProps:nullptr];
    RCTSetLogFunction(previousLogFunction);
    XCTAssertEqual(warnings.count, 3u);
    UITextField *field = (UITextField *)backedTextInput(view);
    XCTAssertTrue([field isKindOfClass:[UITextField class]]);
    XCTAssertFalse([field.delegate respondsToSelector:@selector(textField:insertInputSuggestion:)]);
    UIConversationContext *base = field.conversationContext;
    XCTAssertTrue([base isMemberOfClass:[UIConversationContext class]]);
    XCTAssertEqualObjects(base.threadIdentifier, @"thread");
    XCTAssertEqualObjects(base.responsePrimaryRecipientIdentifiers, [NSSet setWithObject:@"alex"]);
    NSSet *selfIdentifiers = [NSSet setWithArray:@[ @"me", @"alias" ]];
    XCTAssertEqualObjects(base.selfIdentifiers, selfIdentifiers);
    NSPersonNameComponents *name = base.participantNameByIdentifier[@"alex"];
    XCTAssertEqualObjects(name.namePrefix, @"Dr.");
    XCTAssertEqualObjects(name.givenName, @"Alex");
    XCTAssertEqualObjects(name.middleName, @"C.");
    XCTAssertEqualObjects(name.familyName, @"Rivera");
    XCTAssertEqualObjects(name.nameSuffix, @"Jr.");
    XCTAssertEqualObjects(name.nickname, @"Lex");
    XCTAssertEqualObjects(name.phoneticRepresentation.givenName, @"Aleks");

    XCTAssertEqual(base.entries.count, 1u);
    UIConversationEntry *baseEntry = base.entries.firstObject;
    XCTAssertTrue([baseEntry isMemberOfClass:[UIConversationEntry class]]);
    XCTAssertEqualObjects(baseEntry.text, @"Can we move the meeting?");
    XCTAssertEqualObjects(baseEntry.senderIdentifier, @"alex");
    XCTAssertEqualObjects(baseEntry.sentDate, [NSDate dateWithTimeIntervalSince1970:1.75]);
    XCTAssertEqualObjects(baseEntry.entryIdentifier, @"incoming");
    XCTAssertEqualObjects(baseEntry.replyThreadIdentifier, @"previous");
    XCTAssertEqualObjects(baseEntry.primaryRecipientIdentifiers, [NSSet setWithObject:@"me"]);

    NSMutableDictionary *messageEntryFields = [entry mutableCopy];
    [messageEntryFields addEntriesFromDictionary:@{@"dataKind" : @"attachment", @"wasSentBySelf" : @YES}];
    [context addEntriesFromDictionary:@{@"kind" : @"message", @"isJunk" : @YES, @"entries" : @[ messageEntryFields ]}];
    auto messageProps =
        parseTextInputProps(@{@"conversationContext" : context, @"onInsertInputSuggestion" : @YES}, *baseProps);
    [view updateProps:messageProps oldProps:baseProps];
    UIMessageConversationContext *message = (UIMessageConversationContext *)field.conversationContext;
    XCTAssertTrue([message isKindOfClass:[UIMessageConversationContext class]]);
    XCTAssertTrue(message.isJunk);
    UIMessageConversationEntry *messageEntry = (UIMessageConversationEntry *)message.entries.firstObject;
    XCTAssertTrue([messageEntry isKindOfClass:[UIMessageConversationEntry class]]);
    XCTAssertEqual(messageEntry.dataKind, UIMessageConversationEntryDataKindAttachment);
    XCTAssertTrue(messageEntry.wasSentBySelf);
    XCTAssertTrue([field.delegate respondsToSelector:@selector(textField:insertInputSuggestion:)]);

    NSMutableDictionary *mailEntryFields = [entry mutableCopy];
    [mailEntryFields addEntriesFromDictionary:@{
      @"kind" : @"transaction",
      @"responseSecondaryRecipientIdentifiers" : @[ @"original-copy" ],
    }];
    [context addEntriesFromDictionary:@{
      @"kind" : @"mail",
      @"responseSubject" : @"Re: Schedule",
      @"responseHasCustomSignature" : @YES,
      @"responseSecondaryRecipientIdentifiers" : @[ @"response-copy" ],
      @"entries" : @[ mailEntryFields ],
    }];
    [context removeObjectForKey:@"isJunk"];
    auto mailProps = parseTextInputProps(@{@"conversationContext" : context, @"multiline" : @YES}, *messageProps);
    [view updateProps:mailProps oldProps:messageProps];
    UITextView *textView = (UITextView *)backedTextInput(view);
    XCTAssertTrue([textView isKindOfClass:[UITextView class]]);
    UIMailConversationContext *mail = (UIMailConversationContext *)textView.conversationContext;
    XCTAssertTrue([mail isKindOfClass:[UIMailConversationContext class]]);
    XCTAssertEqualObjects(mail.responseSubject, @"Re: Schedule");
    XCTAssertTrue(mail.responseHasCustomSignature);
    XCTAssertEqualObjects(mail.responseSecondaryRecipientIdentifiers, [NSSet setWithObject:@"response-copy"]);
    UIMailConversationEntry *mailEntry = (UIMailConversationEntry *)mail.entries.firstObject;
    XCTAssertTrue([mailEntry isKindOfClass:[UIMailConversationEntry class]]);
    XCTAssertEqual(mailEntry.kind, UIMailConversationEntryKindTransaction);
    XCTAssertEqualObjects(mailEntry.responseSecondaryRecipientIdentifiers, [NSSet setWithObject:@"original-copy"]);

    auto cleared = parseTextInputProps(
        @{@"conversationContext" : NSNull.null, @"onInsertInputSuggestion" : NSNull.null}, *mailProps);
    [view updateProps:cleared oldProps:mailProps];
    XCTAssertNil(textView.conversationContext);
    XCTAssertFalse([textView.delegate respondsToSelector:@selector(textView:insertInputSuggestion:)]);
  }
}

- (void)testMultilineInputSuggestionDeliversToDelegateWhenEnabled
{
  if (@available(iOS 18.4, *)) {
    RCTTextInputComponentView *view = [RCTTextInputComponentView new];
    auto disabled = parseTextInputProps(@{@"multiline" : @YES});
    [view updateProps:disabled oldProps:nullptr];
    RCTUITextView *textView = (RCTUITextView *)backedTextInput(view);
    RCTTestInputSuggestionDelegate *spy = [RCTTestInputSuggestionDelegate new];
    textView.textInputDelegate = spy;

    UIInputSuggestion *suggestion = [UIInputSuggestion new];
    [textView insertInputSuggestion:suggestion];
    XCTAssertNil(spy.receivedSuggestion);

    auto enabled = parseTextInputProps(@{@"onInsertInputSuggestion" : @YES}, *disabled);
    [view updateProps:enabled oldProps:disabled];
    [textView insertInputSuggestion:suggestion];
    XCTAssertEqual(spy.receivedSuggestion, suggestion);

    spy.receivedSuggestion = nil;
    auto cleared = parseTextInputProps(@{@"onInsertInputSuggestion" : NSNull.null}, *enabled);
    [view updateProps:cleared oldProps:enabled];
    [textView insertInputSuggestion:suggestion];
    XCTAssertNil(spy.receivedSuggestion);
  }
}

- (void)testConversationContextSurvivesBackingViewChangeAndClearsOnRecycle
{
  if (@available(iOS 18.4, *)) {
    RCTTextInputComponentView *view = [RCTTextInputComponentView new];
    auto singleline = parseTextInputProps(@{
      @"conversationContext" : @{@"kind" : @"message", @"threadIdentifier" : @"first-thread"},
      @"onInsertInputSuggestion" : @YES,
    });
    [view updateProps:singleline oldProps:nullptr];
    UIConversationContext *context = backedTextInput(view).conversationContext;
    XCTAssertEqualObjects(context.threadIdentifier, @"first-thread");

    auto equivalent = parseTextInputProps(
        @{@"conversationContext" : @{@"kind" : @"message", @"threadIdentifier" : @"first-thread"}}, *singleline);
    [view updateProps:equivalent oldProps:singleline];
    XCTAssertEqual(backedTextInput(view).conversationContext, context);

    auto multiline = parseTextInputProps(@{@"multiline" : @YES}, *equivalent);
    [view updateProps:multiline oldProps:equivalent];
    XCTAssertEqual(backedTextInput(view).conversationContext, context);
    XCTAssertTrue([backedTextInput(view) isKindOfClass:[UITextView class]]);

    id<UITextViewDelegate> textViewDelegate = ((UITextView *)backedTextInput(view)).delegate;
    XCTAssertTrue([textViewDelegate respondsToSelector:@selector(textView:insertInputSuggestion:)]);

    [view prepareForRecycle];
    XCTAssertNil(backedTextInput(view).conversationContext);
    XCTAssertFalse([textViewDelegate respondsToSelector:@selector(textView:insertInputSuggestion:)]);
    [view updateProps:multiline oldProps:nullptr];
    XCTAssertEqualObjects(backedTextInput(view).conversationContext.threadIdentifier, @"first-thread");
    XCTAssertTrue([textViewDelegate respondsToSelector:@selector(textView:insertInputSuggestion:)]);
  }
}

@end
#endif
