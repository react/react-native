/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTTextInputUtils.h"

#include <cmath>

#import <React/RCTConversions.h>
#import <React/RCTLog.h>

using namespace facebook::react;

static NSAttributedString *RCTSanitizeAttributedString(NSAttributedString *attributedString)
{
  // Here we need to remove text attributes specific to particular kind of TextInput on iOS (e.g. limiting line number).
  // TODO: Implement it properly.
  return [[NSAttributedString alloc] initWithString:attributedString.string];
}

void RCTCopyBackedTextInput(
    UIView<RCTBackedTextInputViewProtocol> *fromTextInput,
    UIView<RCTBackedTextInputViewProtocol> *toTextInput)
{
  toTextInput.attributedText = RCTSanitizeAttributedString(fromTextInput.attributedText);
  toTextInput.placeholder = fromTextInput.placeholder;
  toTextInput.placeholderColor = fromTextInput.placeholderColor;
  toTextInput.tintColor = fromTextInput.tintColor;
  toTextInput.textContainerInset = fromTextInput.textContainerInset;
  toTextInput.inputAccessoryView = fromTextInput.inputAccessoryView;
  toTextInput.textInputDelegate = fromTextInput.textInputDelegate;
  toTextInput.placeholderColor = fromTextInput.placeholderColor;
  toTextInput.defaultTextAttributes = fromTextInput.defaultTextAttributes;
  toTextInput.autocapitalizationType = fromTextInput.autocapitalizationType;
  toTextInput.autocorrectionType = fromTextInput.autocorrectionType;
  toTextInput.contextMenuHidden = fromTextInput.contextMenuHidden;
  toTextInput.editable = fromTextInput.editable;
  toTextInput.enablesReturnKeyAutomatically = fromTextInput.enablesReturnKeyAutomatically;
  toTextInput.keyboardAppearance = fromTextInput.keyboardAppearance;
  toTextInput.spellCheckingType = fromTextInput.spellCheckingType;
  toTextInput.caretHidden = fromTextInput.caretHidden;
  toTextInput.clearButtonMode = fromTextInput.clearButtonMode;
  toTextInput.scrollEnabled = fromTextInput.scrollEnabled;
  toTextInput.secureTextEntry = fromTextInput.secureTextEntry;
  toTextInput.keyboardType = fromTextInput.keyboardType;
  toTextInput.returnKeyType = fromTextInput.returnKeyType;
  toTextInput.textContentType = fromTextInput.textContentType;
  toTextInput.smartInsertDeleteType = fromTextInput.smartInsertDeleteType;
  toTextInput.passwordRules = fromTextInput.passwordRules;
  toTextInput.disableKeyboardShortcuts = fromTextInput.disableKeyboardShortcuts;
  toTextInput.acceptDragAndDropTypes = fromTextInput.acceptDragAndDropTypes;
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST && __IPHONE_OS_VERSION_MAX_ALLOWED >= 180400
  if (@available(iOS 18.4, *)) {
    toTextInput.conversationContext = fromTextInput.conversationContext;
  }
#endif

  [toTextInput setSelectedTextRange:fromTextInput.selectedTextRange notifyDelegate:NO];
}

NSParagraphStyle *RCTSingleLineParagraphStyle(NSParagraphStyle *paragraphStyle)
{
  if (paragraphStyle.lineBreakMode != NSLineBreakByWordWrapping &&
      paragraphStyle.lineBreakMode != NSLineBreakByCharWrapping) {
    return paragraphStyle;
  }
  NSMutableParagraphStyle *copy = [paragraphStyle mutableCopy];
  copy.lineBreakMode = NSLineBreakByTruncatingTail;
  return copy;
}

NSAttributedString *RCTAttributedStringWithSingleLineParagraphStyles(NSAttributedString *attributedString)
{
  NSMutableAttributedString *copy = [attributedString mutableCopy];
  [attributedString enumerateAttribute:NSParagraphStyleAttributeName
                               inRange:NSMakeRange(0, attributedString.length)
                               options:0
                            usingBlock:^(NSParagraphStyle *paragraphStyle, NSRange range, BOOL *stop) {
                              if (paragraphStyle != nil) {
                                [copy addAttribute:NSParagraphStyleAttributeName
                                             value:RCTSingleLineParagraphStyle(paragraphStyle)
                                             range:range];
                              }
                            }];
  return copy;
}

static const NSAttributedStringKey RCTOmittedParagraphStyleAttributeName = @"RCTOmittedParagraphStyle";

NSParagraphStyle *RCTParagraphStyleByOmittingLineHeight(NSParagraphStyle *paragraphStyle)
{
  NSMutableParagraphStyle *copy = [paragraphStyle mutableCopy];
  copy.minimumLineHeight = 0;
  copy.maximumLineHeight = 0;
  return copy;
}

NSAttributedString *RCTAttributedStringByOmittingLineHeight(
    NSAttributedString *attributedString,
    NSParagraphStyle *inputParagraphStyle)
{
  NSMutableAttributedString *copy = [attributedString mutableCopy];
  [attributedString enumerateAttribute:NSParagraphStyleAttributeName
                               inRange:NSMakeRange(0, attributedString.length)
                               options:0
                            usingBlock:^(NSParagraphStyle *paragraphStyle, NSRange range, BOOL *stop) {
                              // Leave a style with no line height as it is: a record of it would keep the
                              // input's line height from the range on restore.
                              if (paragraphStyle.maximumLineHeight <= 0) {
                                return;
                              }
                              [copy addAttribute:NSParagraphStyleAttributeName
                                           value:RCTParagraphStyleByOmittingLineHeight(paragraphStyle)
                                           range:range];
                              if (![paragraphStyle isEqual:inputParagraphStyle]) {
                                [copy addAttribute:RCTOmittedParagraphStyleAttributeName
                                             value:paragraphStyle
                                             range:range];
                              }
                            }];
  return copy;
}

NSAttributedString *RCTAttributedStringByRestoringLineHeight(
    NSAttributedString *attributedString,
    NSParagraphStyle *inputParagraphStyle)
{
  NSRange fullRange = NSMakeRange(0, attributedString.length);
  NSMutableAttributedString *copy = [attributedString mutableCopy];
  [copy removeAttribute:RCTOmittedParagraphStyleAttributeName range:fullRange];
  [attributedString enumerateAttribute:RCTOmittedParagraphStyleAttributeName
                               inRange:fullRange
                               options:0
                            usingBlock:^(NSParagraphStyle *omittedParagraphStyle, NSRange range, BOOL *stop) {
                              [copy addAttribute:NSParagraphStyleAttributeName
                                           value:omittedParagraphStyle ?: inputParagraphStyle
                                           range:range];
                            }];
  return copy;
}

UITextAutocorrectionType RCTUITextAutocorrectionTypeFromOptionalBool(std::optional<bool> autoCorrect)
{
  return autoCorrect.has_value() ? (*autoCorrect ? UITextAutocorrectionTypeYes : UITextAutocorrectionTypeNo)
                                 : UITextAutocorrectionTypeDefault;
}

UITextAutocapitalizationType RCTUITextAutocapitalizationTypeFromAutocapitalizationType(
    AutocapitalizationType autocapitalizationType)
{
  switch (autocapitalizationType) {
    case AutocapitalizationType::None:
      return UITextAutocapitalizationTypeNone;
    case AutocapitalizationType::Words:
      return UITextAutocapitalizationTypeWords;
    case AutocapitalizationType::Sentences:
      return UITextAutocapitalizationTypeSentences;
    case AutocapitalizationType::Characters:
      return UITextAutocapitalizationTypeAllCharacters;
  }
}

UIKeyboardAppearance RCTUIKeyboardAppearanceFromKeyboardAppearance(KeyboardAppearance keyboardAppearance)
{
  switch (keyboardAppearance) {
    case KeyboardAppearance::Default:
      return UIKeyboardAppearanceDefault;
    case KeyboardAppearance::Light:
      return UIKeyboardAppearanceLight;
    case KeyboardAppearance::Dark:
      return UIKeyboardAppearanceDark;
  }
}

UITextSpellCheckingType RCTUITextSpellCheckingTypeFromOptionalBool(std::optional<bool> spellCheck)
{
  return spellCheck.has_value() ? (*spellCheck ? UITextSpellCheckingTypeYes : UITextSpellCheckingTypeNo)
                                : UITextSpellCheckingTypeDefault;
}

UITextFieldViewMode RCTUITextFieldViewModeFromTextInputAccessoryVisibilityMode(
    facebook::react::TextInputAccessoryVisibilityMode mode)
{
  switch (mode) {
    case TextInputAccessoryVisibilityMode::Never:
      return UITextFieldViewModeNever;
    case TextInputAccessoryVisibilityMode::WhileEditing:
      return UITextFieldViewModeWhileEditing;
    case TextInputAccessoryVisibilityMode::UnlessEditing:
      return UITextFieldViewModeUnlessEditing;
    case TextInputAccessoryVisibilityMode::Always:
      return UITextFieldViewModeAlways;
  }
}

UIKeyboardType RCTUIKeyboardTypeFromKeyboardType(KeyboardType keyboardType)
{
  switch (keyboardType) {
    // Universal
    case KeyboardType::Default:
      return UIKeyboardTypeDefault;
    case KeyboardType::EmailAddress:
      return UIKeyboardTypeEmailAddress;
    case KeyboardType::Numeric:
      return UIKeyboardTypeDecimalPad;
    case KeyboardType::PhonePad:
      return UIKeyboardTypePhonePad;
    case KeyboardType::NumberPad:
      return UIKeyboardTypeNumberPad;
    case KeyboardType::DecimalPad:
      return UIKeyboardTypeDecimalPad;
    // iOS-only
    case KeyboardType::ASCIICapable:
      return UIKeyboardTypeASCIICapable;
    case KeyboardType::NumbersAndPunctuation:
      return UIKeyboardTypeNumbersAndPunctuation;
    case KeyboardType::URL:
      return UIKeyboardTypeURL;
    case KeyboardType::NamePhonePad:
      return UIKeyboardTypeNamePhonePad;
    case KeyboardType::Twitter:
      return UIKeyboardTypeTwitter;
    case KeyboardType::WebSearch:
      return UIKeyboardTypeWebSearch;
    case KeyboardType::ASCIICapableNumberPad:
      return UIKeyboardTypeASCIICapableNumberPad;
    // Android-only
    case KeyboardType::VisiblePassword:
      return UIKeyboardTypeDefault;
  }
}

UIReturnKeyType RCTUIReturnKeyTypeFromReturnKeyType(ReturnKeyType returnKeyType)
{
  switch (returnKeyType) {
    case ReturnKeyType::Default:
      return UIReturnKeyDefault;
    case ReturnKeyType::Done:
      return UIReturnKeyDone;
    case ReturnKeyType::Go:
      return UIReturnKeyGo;
    case ReturnKeyType::Next:
      return UIReturnKeyNext;
    case ReturnKeyType::Search:
      return UIReturnKeySearch;
    case ReturnKeyType::Send:
      return UIReturnKeySend;
    // iOS-only
    case ReturnKeyType::EmergencyCall:
      return UIReturnKeyEmergencyCall;
    case ReturnKeyType::Google:
      return UIReturnKeyGoogle;
    case ReturnKeyType::Join:
      return UIReturnKeyJoin;
    case ReturnKeyType::Route:
      return UIReturnKeyRoute;
    case ReturnKeyType::Yahoo:
      return UIReturnKeyYahoo;
    case ReturnKeyType::Continue:
      return UIReturnKeyContinue;
    // Android-only
    case ReturnKeyType::None:
    case ReturnKeyType::Previous:
      return UIReturnKeyDefault;
  }
}

UITextContentType RCTUITextContentTypeFromString(const std::string &contentType)
{
  static dispatch_once_t onceToken;
  static NSDictionary<NSString *, NSString *> *contentTypeMap;

  dispatch_once(&onceToken, ^{
    NSMutableDictionary<NSString *, NSString *> *mutableContentTypeMap = [NSMutableDictionary new];
    [mutableContentTypeMap addEntriesFromDictionary:@{
      @"" : @"",
      @"none" : @"",
      @"URL" : UITextContentTypeURL,
      @"addressCity" : UITextContentTypeAddressCity,
      @"addressCityAndState" : UITextContentTypeAddressCityAndState,
      @"addressState" : UITextContentTypeAddressState,
      @"countryName" : UITextContentTypeCountryName,
      @"creditCardNumber" : UITextContentTypeCreditCardNumber,
      @"emailAddress" : UITextContentTypeEmailAddress,
      @"familyName" : UITextContentTypeFamilyName,
      @"fullStreetAddress" : UITextContentTypeFullStreetAddress,
      @"givenName" : UITextContentTypeGivenName,
      @"jobTitle" : UITextContentTypeJobTitle,
      @"location" : UITextContentTypeLocation,
      @"middleName" : UITextContentTypeMiddleName,
      @"name" : UITextContentTypeName,
      @"namePrefix" : UITextContentTypeNamePrefix,
      @"nameSuffix" : UITextContentTypeNameSuffix,
      @"nickname" : UITextContentTypeNickname,
      @"organizationName" : UITextContentTypeOrganizationName,
      @"postalCode" : UITextContentTypePostalCode,
      @"streetAddressLine1" : UITextContentTypeStreetAddressLine1,
      @"streetAddressLine2" : UITextContentTypeStreetAddressLine2,
      @"sublocality" : UITextContentTypeSublocality,
      @"telephoneNumber" : UITextContentTypeTelephoneNumber,
      @"username" : UITextContentTypeUsername,
      @"password" : UITextContentTypePassword,
      @"newPassword" : UITextContentTypeNewPassword,
      @"oneTimeCode" : UITextContentTypeOneTimeCode,
    }];

    if (@available(iOS 15.0, tvOS 15.0, *)) {
      [mutableContentTypeMap addEntriesFromDictionary:@{
        @"dateTime" : UITextContentTypeDateTime,
        @"flightNumber" : UITextContentTypeFlightNumber,
        @"shipmentTrackingNumber" : UITextContentTypeShipmentTrackingNumber,
      }];
    }

#if defined(__IPHONE_OS_VERSION_MAX_ALLOWED) && __IPHONE_OS_VERSION_MAX_ALLOWED >= 170000 /* __IPHONE_17_0 */
    if (@available(iOS 17.0, tvOS 17.0, *)) {
      [mutableContentTypeMap addEntriesFromDictionary:@{
        @"creditCardExpiration" : UITextContentTypeCreditCardExpiration,
        @"creditCardExpirationMonth" : UITextContentTypeCreditCardExpirationMonth,
        @"creditCardExpirationYear" : UITextContentTypeCreditCardExpirationYear,
        @"creditCardSecurityCode" : UITextContentTypeCreditCardSecurityCode,
        @"creditCardType" : UITextContentTypeCreditCardType,
        @"creditCardName" : UITextContentTypeCreditCardName,
        @"creditCardGivenName" : UITextContentTypeCreditCardGivenName,
        @"creditCardMiddleName" : UITextContentTypeCreditCardMiddleName,
        @"creditCardFamilyName" : UITextContentTypeCreditCardFamilyName,
        @"birthdate" : UITextContentTypeBirthdate,
        @"birthdateDay" : UITextContentTypeBirthdateDay,
        @"birthdateMonth" : UITextContentTypeBirthdateMonth,
        @"birthdateYear" : UITextContentTypeBirthdateYear,
      }];
    }

#if __IPHONE_OS_VERSION_MAX_ALLOWED >= 170400 /* __IPHONE_17_4 */
    if (@available(iOS 17.4, *)) {
      [mutableContentTypeMap addEntriesFromDictionary:@{
        @"cellularEID" : UITextContentTypeCellularEID,
        @"cellularIMEI" : UITextContentTypeCellularIMEI,
      }];
    }
#endif
#endif

    contentTypeMap = mutableContentTypeMap;
  });

  return contentTypeMap[RCTNSStringFromString(contentType)] ?: @"";
}

UITextInputPasswordRules *RCTUITextInputPasswordRulesFromString(const std::string &passwordRules)
{
  return [UITextInputPasswordRules passwordRulesWithDescriptor:RCTNSStringFromStringNilIfEmpty(passwordRules)];
}

UITextSmartInsertDeleteType RCTUITextSmartInsertDeleteTypeFromOptionalBool(std::optional<bool> smartInsertDelete)
{
  return smartInsertDelete.has_value()
      ? (*smartInsertDelete ? UITextSmartInsertDeleteTypeYes : UITextSmartInsertDeleteTypeNo)
      : UITextSmartInsertDeleteTypeDefault;
}

#if !TARGET_OS_TV
UIDataDetectorTypes RCTUITextViewDataDetectorTypesFromStringVector(const std::vector<std::string> &dataDetectorTypes)
{
  static dispatch_once_t onceToken;
  static NSDictionary<NSString *, NSNumber *> *dataDetectorTypesMap = nil;

  dispatch_once(&onceToken, ^{
    dataDetectorTypesMap = @{
      @"link" : @(UIDataDetectorTypeLink),
      @"phoneNumber" : @(UIDataDetectorTypePhoneNumber),
      @"address" : @(UIDataDetectorTypeAddress),
      @"calendarEvent" : @(UIDataDetectorTypeCalendarEvent),
      @"trackingNumber" : @(UIDataDetectorTypeShipmentTrackingNumber),
      @"flightNumber" : @(UIDataDetectorTypeFlightNumber),
      @"lookupSuggestion" : @(UIDataDetectorTypeLookupSuggestion),
      @"all" : @(UIDataDetectorTypeAll)
    };
  });

  UIDataDetectorTypes ret = UIDataDetectorTypeNone;
  for (const auto &dataType : dataDetectorTypes) {
    NSNumber *val = dataDetectorTypesMap[RCTNSStringFromString(dataType)];
    if (val) {
      ret |= (UIDataDetectorTypes)val.unsignedIntegerValue;
    }
  }
  return ret;
}
#endif

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST && __IPHONE_OS_VERSION_MAX_ALLOWED >= 180400
namespace {

NSString *conversationString(id value)
{
  return [value isKindOfClass:[NSString class]] ? value : nil;
}

NSDictionary *conversationDictionary(id value)
{
  return [value isKindOfClass:[NSDictionary class]] ? value : nil;
}

NSSet<NSString *> *conversationIdentifiers(id value)
{
  NSMutableSet<NSString *> *identifiers = [NSMutableSet new];
  if ([value isKindOfClass:[NSArray class]]) {
    for (id identifier in value) {
      if (NSString *string = conversationString(identifier)) {
        [identifiers addObject:string];
      }
    }
  }
  return identifiers;
}

NSPersonNameComponents *conversationPersonName(id value)
{
  NSDictionary *fields = conversationDictionary(value);
  if (!fields) {
    return nil;
  }
  NSPersonNameComponents *name = [NSPersonNameComponents new];
  name.namePrefix = conversationString(fields[@"namePrefix"]);
  name.givenName = conversationString(fields[@"givenName"]);
  name.middleName = conversationString(fields[@"middleName"]);
  name.familyName = conversationString(fields[@"familyName"]);
  name.nameSuffix = conversationString(fields[@"nameSuffix"]);
  name.nickname = conversationString(fields[@"nickname"]);
  name.phoneticRepresentation = conversationPersonName(fields[@"phoneticRepresentation"]);
  return name;
}

API_AVAILABLE(ios(18.4))
UIConversationEntry *conversationEntry(UIConversationContext *context, NSDictionary *fields)
{
  NSNumber *sentDate = fields[@"sentDate"];
  if (![sentDate isKindOfClass:[NSNumber class]] || CFGetTypeID((__bridge CFTypeRef)sentDate) == CFBooleanGetTypeID() ||
      !std::isfinite(sentDate.doubleValue)) {
    RCTLogWarn(
        @"TextInput conversationContext: skipped entry \"%@\" because its sentDate is not a number. "
         "Pass a Unix timestamp in milliseconds, for example Date.now().",
        conversationString(fields[@"entryIdentifier"]) ?: @"");
    return nil;
  }

  UIConversationEntry *entry;
  if ([context isKindOfClass:[UIMessageConversationContext class]]) {
    static NSDictionary<NSString *, NSNumber *> *const dataKinds = @{
      @"text" : @(UIMessageConversationEntryDataKindText),
      @"attachment" : @(UIMessageConversationEntryDataKindAttachment),
      @"other" : @(UIMessageConversationEntryDataKindOther),
    };
    UIMessageConversationEntry *message = [UIMessageConversationEntry new];
    message.dataKind = (UIMessageConversationEntryDataKind)
        [dataKinds[conversationString(fields[@"dataKind"]) ?: @"text"] integerValue];
    NSNumber *wasSentBySelf = fields[@"wasSentBySelf"];
    message.wasSentBySelf = [wasSentBySelf isKindOfClass:[NSNumber class]] && wasSentBySelf.boolValue;
    entry = message;
  } else if ([context isKindOfClass:[UIMailConversationContext class]]) {
    static NSDictionary<NSString *, NSNumber *> *const kinds = @{
      @"none" : @(UIMailConversationEntryKindNone),
      @"personal" : @(UIMailConversationEntryKindPersonal),
      @"promotion" : @(UIMailConversationEntryKindPromotion),
      @"social" : @(UIMailConversationEntryKindSocial),
      @"transaction" : @(UIMailConversationEntryKindTransaction),
      @"news" : @(UIMailConversationEntryKindNews),
    };
    UIMailConversationEntry *mail = [UIMailConversationEntry new];
    mail.kind = (UIMailConversationEntryKind)[kinds[conversationString(fields[@"kind"]) ?: @"none"] integerValue];
    mail.responseSecondaryRecipientIdentifiers =
        conversationIdentifiers(fields[@"responseSecondaryRecipientIdentifiers"]);
    entry = mail;
  } else {
    entry = [UIConversationEntry new];
  }

  entry.text = conversationString(fields[@"text"]) ?: @"";
  entry.senderIdentifier = conversationString(fields[@"senderIdentifier"]) ?: @"";
  entry.entryIdentifier = conversationString(fields[@"entryIdentifier"]) ?: @"";
  entry.replyThreadIdentifier = conversationString(fields[@"replyThreadIdentifier"]);
  entry.primaryRecipientIdentifiers = conversationIdentifiers(fields[@"primaryRecipientIdentifiers"]);
  entry.sentDate = [NSDate dateWithTimeIntervalSince1970:sentDate.doubleValue / 1000.0];
  return entry;
}

} // namespace

UIConversationContext *RCTTextInputConversationContextFromJSON(id value)
{
  NSDictionary *fields = conversationDictionary(value);
  NSString *kind = conversationString(fields[@"kind"]);
  UIConversationContext *context;
  if ([kind isEqualToString:@"message"]) {
    UIMessageConversationContext *message = [UIMessageConversationContext new];
    NSNumber *isJunk = fields[@"isJunk"];
    message.isJunk = [isJunk isKindOfClass:[NSNumber class]] && isJunk.boolValue;
    context = message;
  } else if ([kind isEqualToString:@"mail"]) {
    UIMailConversationContext *mail = [UIMailConversationContext new];
    mail.responseSubject = conversationString(fields[@"responseSubject"]) ?: @"";
    NSNumber *hasCustomSignature = fields[@"responseHasCustomSignature"];
    mail.responseHasCustomSignature =
        [hasCustomSignature isKindOfClass:[NSNumber class]] && hasCustomSignature.boolValue;
    mail.responseSecondaryRecipientIdentifiers =
        conversationIdentifiers(fields[@"responseSecondaryRecipientIdentifiers"]);
    context = mail;
  } else if ([kind isEqualToString:@"base"]) {
    context = [UIConversationContext new];
  } else {
    return nil;
  }

  context.threadIdentifier = conversationString(fields[@"threadIdentifier"]) ?: @"";
  context.selfIdentifiers = conversationIdentifiers(fields[@"selfIdentifiers"]);
  context.responsePrimaryRecipientIdentifiers = conversationIdentifiers(fields[@"responsePrimaryRecipientIdentifiers"]);

  NSMutableDictionary<NSString *, NSPersonNameComponents *> *names = [NSMutableDictionary new];
  NSDictionary *participantNames = conversationDictionary(fields[@"participantNameByIdentifier"]);
  for (NSString *identifier in participantNames) {
    names[identifier] = conversationPersonName(participantNames[identifier]);
  }
  context.participantNameByIdentifier = names;

  NSMutableArray<UIConversationEntry *> *entries = [NSMutableArray new];
  id rawEntries = fields[@"entries"];
  if ([rawEntries isKindOfClass:[NSArray class]]) {
    for (id rawEntry in rawEntries) {
      if (UIConversationEntry *entry = conversationEntry(context, conversationDictionary(rawEntry))) {
        [entries addObject:entry];
      }
    }
  }
  context.entries = entries;

  return context;
}
#endif
