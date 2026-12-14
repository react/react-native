/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "AndroidTextInputProps.h"
#include <react/renderer/components/image/conversions.h>
#include <react/renderer/components/textinput/baseConversions.h>
#include <react/renderer/core/graphicsConversions.h>
#include <react/renderer/core/propsConversions.h>
#include <react/renderer/css/CSSFontVariant.h>
#include <react/renderer/css/CSSValueParser.h>
#include <react/utils/FloatComparison.h>
#include <algorithm>
#include <cmath>
#include "AndroidTextInputShadowNode.h"

namespace facebook::react {

static bool
hasValue(const RawProps& rawProps, bool defaultValue, const char* name) {
  auto rawValue = rawProps.at(name);

  // No change to prop - use default
  if (rawValue == nullptr) {
    return defaultValue;
  }

  // Value passed from JS
  if (rawValue->hasValue()) {
    return true;
  }

  // Null/undefined passed in, indicating that we should use the default
  // platform value - thereby resetting this
  return false;
}

// JS allows a numeric `fontWeight`, for example 700. This field is a string.
static std::string fontWeightToString(double fontWeight) {
  return std::to_string(static_cast<int>(fontWeight));
}

static std::string convertFontWeight(
    const PropsParserContext& context,
    const RawProps& rawProps,
    const std::string& sourceValue) {
  const auto* rawValue = rawProps.at("fontWeight");
  if (rawValue != nullptr && rawValue->hasType<double>()) {
    return fontWeightToString((double)*rawValue);
  }
  return convertRawProp(context, rawProps, "fontWeight", sourceValue, {});
}

static AndroidTextInputEvents convertRawProp(
    const PropsParserContext& context,
    const RawProps& rawProps,
    const AndroidTextInputEvents& sourceValue) {
  using Offset = AndroidTextInputEvents::Offset;
  AndroidTextInputEvents result{};
  result.set(
      Offset::KeyPress,
      convertRawProp(
          context,
          rawProps,
          "onKeyPress",
          sourceValue[Offset::KeyPress],
          false));
  result.set(
      Offset::SelectionChange,
      convertRawProp(
          context,
          rawProps,
          "onSelectionChange",
          sourceValue[Offset::SelectionChange],
          false));
  result.set(
      Offset::ContentSizeChange,
      convertRawProp(
          context,
          rawProps,
          "onContentSizeChange",
          sourceValue[Offset::ContentSizeChange],
          false));
  result.set(
      Offset::Scroll,
      convertRawProp(
          context, rawProps, "onScroll", sourceValue[Offset::Scroll], false));
  return result;
}

// A null color restores the Android default. Zero is transparent.
static folly::dynamic colorOrNull(const SharedColor& color) {
  return color ? folly::dynamic(*color) : folly::dynamic(nullptr);
}

static folly::dynamic stringOrNull(const std::string& value) {
  return value.empty() ? folly::dynamic(nullptr) : folly::dynamic(value);
}

// Use the CSS keyword parser but retain each name for ReactTypefaceUtils.
struct AndroidFontVariantName {
  std::string_view name;
  bool operator==(const AndroidFontVariantName&) const = default;
};

template <>
struct CSSDataTypeParser<AndroidFontVariantName> {
  static std::optional<AndroidFontVariantName> consumePreservedToken(
      const CSSPreservedToken& token) {
    if (!CSSDataTypeParser<CSSFontVariant>::consumePreservedToken(token)) {
      return std::nullopt;
    }
    return AndroidFontVariantName{token.stringValue()};
  }
};

static std::optional<std::vector<std::string>> parseFontVariants(
    const RawValue& value) {
  if (value.hasType<std::vector<std::string>>()) {
    return (std::vector<std::string>)value;
  }
  if (!value.hasType<std::string>()) {
    return std::nullopt;
  }
  using Names = CSSWhitespaceSeparatedList<AndroidFontVariantName>;
  auto input = (std::string)value;
  auto parsed = parseCSSProperty<Names>(input);
  std::vector<std::string> result;
  if (auto* names = std::get_if<Names>(&parsed)) {
    result.reserve(names->size());
    for (auto variant : *names) {
      auto& name = result.emplace_back(variant.name);
      std::transform(name.begin(), name.end(), name.begin(), toLower);
    }
  }
  return result;
}

static void updateTextFloat(
    folly::dynamic& result,
    const char* name,
    Float value,
    Float previous) {
  if (!exactFloatEquality(value, previous)) {
    result[name] =
        std::isnan(value) ? folly::dynamic(nullptr) : folly::dynamic(value);
  }
}

static void updateEventProp(
    folly::dynamic& result,
    const AndroidTextInputEvents& newEvents,
    const AndroidTextInputEvents& oldEvents,
    AndroidTextInputEvents::Offset offset,
    const char* name) {
  if (newEvents[offset] != oldEvents[offset]) {
    result[name] = newEvents[offset];
  }
}

AndroidTextInputProps::AndroidTextInputProps(
    const PropsParserContext &context,
    const AndroidTextInputProps &sourceProps,
    const RawProps &rawProps)
    : BaseTextInputProps(context, sourceProps, rawProps),
      autoComplete(convertRawProp(
          context,
          rawProps,
          "autoComplete",
          sourceProps.autoComplete,
          {})),
      returnKeyLabel(convertRawProp(context, rawProps,
          "returnKeyLabel",
          sourceProps.returnKeyLabel,
          {})),
      numberOfLines(convertRawProp(context, rawProps,
          "numberOfLines",
          sourceProps.numberOfLines,
          {0})),
      disableFullscreenUI(convertRawProp(context, rawProps,
          "disableFullscreenUI",
          sourceProps.disableFullscreenUI,
          {false})),
      textBreakStrategy(convertRawProp(context, rawProps,
          "textBreakStrategy",
          sourceProps.textBreakStrategy,
          {})),
      inlineImageLeft(convertRawProp(context, rawProps,
          "inlineImageLeft",
          sourceProps.inlineImageLeft,
          {})),
      inlineImagePadding(convertRawProp(context, rawProps,
          "inlineImagePadding",
          sourceProps.inlineImagePadding,
          {0})),
      importantForAutofill(convertRawProp(context, rawProps,
          "importantForAutofill",
          sourceProps.importantForAutofill,
          {})),
      showSoftInputOnFocus(convertRawProp(context, rawProps,
          "showSoftInputOnFocus",
          sourceProps.showSoftInputOnFocus,
          {true})),
      autoCorrect(convertRawProp(context, rawProps,
          "autoCorrect",
          sourceProps.autoCorrect,
          {false})),
      allowFontScaling(convertRawProp(context, rawProps,
          "allowFontScaling",
          sourceProps.allowFontScaling,
          {false})),
      maxFontSizeMultiplier(convertRawProp(context, rawProps,
          "maxFontSizeMultiplier",
          sourceProps.maxFontSizeMultiplier,
          {0.0})),
      keyboardType(convertRawProp(context, rawProps,
          "keyboardType",
          sourceProps.keyboardType,
          {})),
      returnKeyType(convertRawProp(context, rawProps,
          "returnKeyType",
          sourceProps.returnKeyType,
          {})),
      secureTextEntry(convertRawProp(context, rawProps,
          "secureTextEntry",
          sourceProps.secureTextEntry,
          {false})),
      value(convertRawProp(context, rawProps, "value", sourceProps.value, {})),
      selectTextOnFocus(convertRawProp(context, rawProps,
          "selectTextOnFocus",
          sourceProps.selectTextOnFocus,
          {false})),
      caretHidden(convertRawProp(context, rawProps,
          "caretHidden",
          sourceProps.caretHidden,
          {false})),
      contextMenuHidden(convertRawProp(context, rawProps,
          "contextMenuHidden",
          sourceProps.contextMenuHidden,
          {false})),
      textShadowColor(convertRawProp(context, rawProps,
          "textShadowColor",
          sourceProps.textShadowColor,
          {})),
      textShadowRadius(convertRawProp(context, rawProps,
          "textShadowRadius",
          sourceProps.textShadowRadius,
          {0.0})),
      textDecorationLine(convertRawProp(context, rawProps,
          "textDecorationLine",
          sourceProps.textDecorationLine,
          {})),
      fontStyle(convertRawProp(context, rawProps, "fontStyle", sourceProps.fontStyle, {})),
      textShadowOffset(convertRawProp(context, rawProps,
          "textShadowOffset",
          sourceProps.textShadowOffset,
          {})),
      lineHeight(convertRawProp(context, rawProps,
          "lineHeight",
          sourceProps.lineHeight,
          {0.0})),
      textTransform(convertRawProp(context, rawProps,
          "textTransform",
          sourceProps.textTransform,
          {})),
      color(/*convertRawProp(context, rawProps, "color", sourceProps.color, {})*/),
      letterSpacing(convertRawProp(context, rawProps,
          "letterSpacing",
          sourceProps.letterSpacing,
          {0.0})),
      fontSize(convertRawProp(context, rawProps, "fontSize", sourceProps.fontSize, {0.0})),
      textAlign(convertRawProp(context, rawProps, "textAlign", sourceProps.textAlign, {})),
      includeFontPadding(convertRawProp(context, rawProps,
          "includeFontPadding",
          sourceProps.includeFontPadding,
          {false})),
      fontWeight(convertFontWeight(context, rawProps, sourceProps.fontWeight)),
      fontFamily(convertRawProp(context, rawProps, "fontFamily", sourceProps.fontFamily, {})),
      textInputEvents(convertRawProp(context, rawProps, sourceProps.textInputEvents)),
      // See AndroidTextInputComponentDescriptor for usage
      // TODO T63008435: can these, and this feature, be removed entirely?
      hasPadding(hasValue(rawProps, sourceProps.hasPadding, "padding")),
      hasPaddingHorizontal(hasValue(
          rawProps,
          sourceProps.hasPaddingHorizontal,
          "paddingHorizontal")),
      hasPaddingVertical(hasValue(
          rawProps,
          sourceProps.hasPaddingVertical,
          "paddingVertical")),
      hasPaddingLeft(hasValue(
          rawProps,
          sourceProps.hasPaddingLeft,
          "paddingLeft")),
      hasPaddingTop(hasValue(rawProps, sourceProps.hasPaddingTop, "paddingTop")),
      hasPaddingRight(hasValue(
          rawProps,
          sourceProps.hasPaddingRight,
          "paddingRight")),
      hasPaddingBottom(hasValue(
          rawProps,
          sourceProps.hasPaddingBottom,
          "paddingBottom")),
      hasPaddingStart(hasValue(
          rawProps,
          sourceProps.hasPaddingStart,
          "paddingStart")),
      hasPaddingEnd(hasValue(rawProps, sourceProps.hasPaddingEnd, "paddingEnd")),
      hasAutoCorrect_(hasValue(rawProps, sourceProps.hasAutoCorrect_, "autoCorrect")),
      hasNumberOfLines_(hasValue(rawProps, sourceProps.hasNumberOfLines_, "numberOfLines")) {
  const auto* variants = rawProps.at("fontVariant");
  fontVariants_ =
      variants ? parseFontVariants(*variants) : sourceProps.fontVariants_;
}

#define TEXT_INPUT_EVENT_CASE(eventType)                                 \
  case CONSTEXPR_RAW_PROPS_KEY_HASH("on" #eventType): {                  \
    bool res = false;                                                    \
    if (value.hasValue()) {                                              \
      fromRawValue(context, value, res);                                 \
    }                                                                    \
    textInputEvents.set(AndroidTextInputEvents::Offset::eventType, res); \
    return;                                                              \
  }

void AndroidTextInputProps::setProp(
    const PropsParserContext& context,
    RawPropsPropNameHash hash,
    const char* propName,
    const RawValue& value) {
  // All Props structs setProp methods must always, unconditionally,
  // call all super::setProp methods, since multiple structs may
  // reuse the same values.
  BaseTextInputProps::setProp(context, hash, propName, value);

  static auto defaults = AndroidTextInputProps{};

  switch (hash) {
    RAW_SET_PROP_SWITCH_CASE_BASIC(autoComplete);
    RAW_SET_PROP_SWITCH_CASE_BASIC(returnKeyLabel);
    RAW_SET_PROP_SWITCH_CASE_BASIC(disableFullscreenUI);
    RAW_SET_PROP_SWITCH_CASE_BASIC(textBreakStrategy);
    RAW_SET_PROP_SWITCH_CASE_BASIC(inlineImageLeft);
    RAW_SET_PROP_SWITCH_CASE_BASIC(inlineImagePadding);
    RAW_SET_PROP_SWITCH_CASE_BASIC(importantForAutofill);
    RAW_SET_PROP_SWITCH_CASE_BASIC(showSoftInputOnFocus);
    RAW_SET_PROP_SWITCH_CASE_BASIC(allowFontScaling);
    RAW_SET_PROP_SWITCH_CASE_BASIC(maxFontSizeMultiplier);
    RAW_SET_PROP_SWITCH_CASE_BASIC(keyboardType);
    RAW_SET_PROP_SWITCH_CASE_BASIC(returnKeyType);
    RAW_SET_PROP_SWITCH_CASE_BASIC(secureTextEntry);
    RAW_SET_PROP_SWITCH_CASE_BASIC(selectTextOnFocus);
    RAW_SET_PROP_SWITCH_CASE_BASIC(caretHidden);
    RAW_SET_PROP_SWITCH_CASE_BASIC(contextMenuHidden);
    RAW_SET_PROP_SWITCH_CASE_BASIC(textShadowColor);
    RAW_SET_PROP_SWITCH_CASE_BASIC(textShadowRadius);
    RAW_SET_PROP_SWITCH_CASE_BASIC(textDecorationLine);
    RAW_SET_PROP_SWITCH_CASE_BASIC(fontStyle);
    RAW_SET_PROP_SWITCH_CASE_BASIC(textShadowOffset);
    RAW_SET_PROP_SWITCH_CASE_BASIC(lineHeight);
    RAW_SET_PROP_SWITCH_CASE_BASIC(textTransform);
    // RAW_SET_PROP_SWITCH_CASE_BASIC(color);
    RAW_SET_PROP_SWITCH_CASE_BASIC(letterSpacing);
    RAW_SET_PROP_SWITCH_CASE_BASIC(fontSize);
    RAW_SET_PROP_SWITCH_CASE_BASIC(textAlign);
    RAW_SET_PROP_SWITCH_CASE_BASIC(includeFontPadding);
    RAW_SET_PROP_SWITCH_CASE_BASIC(fontFamily);
    TEXT_INPUT_EVENT_CASE(KeyPress);
    TEXT_INPUT_EVENT_CASE(SelectionChange);
    TEXT_INPUT_EVENT_CASE(ContentSizeChange);
    TEXT_INPUT_EVENT_CASE(Scroll);

    case CONSTEXPR_RAW_PROPS_KEY_HASH("fontVariant"):
      fontVariants_ = parseFontVariants(value);
      return;
    case CONSTEXPR_RAW_PROPS_KEY_HASH("numberOfLines"): {
      hasNumberOfLines_ = value.hasValue();
      fromRawValue(context, value, numberOfLines, defaults.numberOfLines);
      return;
    }
    case CONSTEXPR_RAW_PROPS_KEY_HASH("autoCorrect"): {
      hasAutoCorrect_ = value.hasValue();
      fromRawValue(context, value, autoCorrect, defaults.autoCorrect);
      return;
    }
    case CONSTEXPR_RAW_PROPS_KEY_HASH("value"): {
      fromRawValue(context, value, this->value, {});
      return;
    }
    case CONSTEXPR_RAW_PROPS_KEY_HASH("fontWeight"): {
      if (value.hasType<double>()) {
        fontWeight = fontWeightToString((double)value);
      } else {
        fromRawValue(context, value, fontWeight, defaults.fontWeight);
      }
      return;
    }

    // Paddings are not parsed at this level of the component (they're parsed in
    // ViewProps) but we do need to know if they're present or not. See
    // AndroidTextInputComponentDescriptor for usage
    // TODO T63008435: can these, and this feature, be removed entirely?
    case CONSTEXPR_RAW_PROPS_KEY_HASH("padding"): {
      hasPadding = value.hasValue();
      return;
    }
    case CONSTEXPR_RAW_PROPS_KEY_HASH("paddingHorizontal"): {
      hasPaddingHorizontal = value.hasValue();
      return;
    }
    case CONSTEXPR_RAW_PROPS_KEY_HASH("paddingVertical"): {
      hasPaddingVertical = value.hasValue();
      return;
    }
    case CONSTEXPR_RAW_PROPS_KEY_HASH("paddingLeft"): {
      hasPaddingLeft = value.hasValue();
      return;
    }
    case CONSTEXPR_RAW_PROPS_KEY_HASH("paddingRight"): {
      hasPaddingRight = value.hasValue();
      return;
    }
    case CONSTEXPR_RAW_PROPS_KEY_HASH("paddingTop"): {
      hasPaddingTop = value.hasValue();
      return;
    }
    case CONSTEXPR_RAW_PROPS_KEY_HASH("paddingBottom"): {
      hasPaddingBottom = value.hasValue();
      return;
    }
    case CONSTEXPR_RAW_PROPS_KEY_HASH("paddingStart"): {
      hasPaddingStart = value.hasValue();
      return;
    }
    case CONSTEXPR_RAW_PROPS_KEY_HASH("paddingEnd"): {
      hasPaddingEnd = value.hasValue();
      return;
    }
  }
}

// TODO T53300085: support this in codegen; this was hand-written
folly::dynamic AndroidTextInputProps::getDynamic() const {
  folly::dynamic props = folly::dynamic::object();
  props["autoComplete"] = autoComplete;
  props["returnKeyLabel"] = returnKeyLabel;
  props["numberOfLines"] = numberOfLines;
  props["disableFullscreenUI"] = disableFullscreenUI;
  props["textBreakStrategy"] = textBreakStrategy;
  props["underlineColorAndroid"] = toAndroidRepr(underlineColorAndroid);
  props["inlineImageLeft"] = inlineImageLeft;
  props["inlineImagePadding"] = inlineImagePadding;
  props["importantForAutofill"] = importantForAutofill;
  props["showSoftInputOnFocus"] = showSoftInputOnFocus;
  props["autoCapitalize"] = autoCapitalize;
  props["autoCorrect"] = autoCorrect;
  props["autoFocus"] = autoFocus;
  props["allowFontScaling"] = allowFontScaling;
  props["maxFontSizeMultiplier"] = maxFontSizeMultiplier;
  props["keyboardType"] = keyboardType;
  props["returnKeyType"] = returnKeyType;
  props["maxLength"] = maxLength;
  props["multiline"] = multiline;
  props["placeholder"] = placeholder;
  props["placeholderTextColor"] = toAndroidRepr(placeholderTextColor);
  props["secureTextEntry"] = secureTextEntry;
  props["selectionColor"] = toAndroidRepr(selectionColor);
  props["selectionHandleColor"] = toAndroidRepr(selectionHandleColor);
  props["value"] = value;
  props["defaultValue"] = defaultValue;
  props["selectTextOnFocus"] = selectTextOnFocus;
  props["submitBehavior"] = toDynamic(submitBehavior);
  props["caretHidden"] = caretHidden;
  props["contextMenuHidden"] = contextMenuHidden;
  props["textShadowColor"] = toAndroidRepr(textShadowColor);
  props["textShadowRadius"] = textShadowRadius;
  props["textDecorationLine"] = textDecorationLine;
  props["fontStyle"] = fontStyle;
  props["textShadowOffset"] = toDynamic(textShadowOffset);
  props["lineHeight"] = lineHeight;
  props["textTransform"] = textTransform;
  props["color"] = toAndroidRepr(color);
  props["letterSpacing"] = letterSpacing;
  props["fontSize"] = fontSize;
  props["textAlign"] = textAlign;
  props["includeFontPadding"] = includeFontPadding;
  props["fontWeight"] = fontWeight;
  props["fontFamily"] = fontFamily;
  props["fontVariationSettings"] =
      textAttributes.fontVariationSettings.has_value()
      ? folly::dynamic(*textAttributes.fontVariationSettings)
      : folly::dynamic(nullptr);
  props["cursorColor"] = toAndroidRepr(cursorColor);
  props["mostRecentEventCount"] = mostRecentEventCount;
  props["text"] = text;

  props["hasPadding"] = hasPadding;
  props["hasPaddingHorizontal"] = hasPaddingHorizontal;
  props["hasPaddingVertical"] = hasPaddingVertical;
  props["hasPaddingStart"] = hasPaddingStart;
  props["hasPaddingEnd"] = hasPaddingEnd;
  props["hasPaddingLeft"] = hasPaddingLeft;
  props["hasPaddingRight"] = hasPaddingRight;
  props["hasPaddingTop"] = hasPaddingTop;
  props["hasPaddingBottom"] = hasPaddingBottom;

  return props;
}

#pragma mark - DebugStringConvertible

#if RN_DEBUG_STRING_CONVERTIBLE
// TODO: codegen these
SharedDebugStringConvertibleList AndroidTextInputProps::getDebugProps() const {
  return {};
}
#endif

ComponentName AndroidTextInputProps::getDiffPropsImplementationTarget() const {
  return AndroidTextInputComponentName;
}

folly::dynamic AndroidTextInputProps::getDiffProps(
    const Props* prevProps) const {
  static const auto defaultProps = AndroidTextInputProps();

  const AndroidTextInputProps* oldProps = prevProps == nullptr
      ? &defaultProps
      : static_cast<const AndroidTextInputProps*>(prevProps);

  folly::dynamic result = ViewProps::getDiffProps(oldProps);

  if (textAttributes.foregroundColor !=
      oldProps->textAttributes.foregroundColor) {
    result["color"] = colorOrNull(textAttributes.foregroundColor);
  }

  // Base text input paragraph props
  if (paragraphAttributes.ellipsizeMode !=
      oldProps->paragraphAttributes.ellipsizeMode) {
    result["ellipsizeMode"] = toString(paragraphAttributes.ellipsizeMode);
  }

  if (paragraphAttributes.textBreakStrategy !=
      oldProps->paragraphAttributes.textBreakStrategy) {
    result["textBreakStrategy"] =
        toString(paragraphAttributes.textBreakStrategy);
  }

  if (paragraphAttributes.adjustsFontSizeToFit !=
      oldProps->paragraphAttributes.adjustsFontSizeToFit) {
    result["adjustsFontSizeToFit"] = paragraphAttributes.adjustsFontSizeToFit;
  }

  if (!floatEquality(
          paragraphAttributes.minimumFontSize,
          oldProps->paragraphAttributes.minimumFontSize)) {
    result["minimumFontSize"] = paragraphAttributes.minimumFontSize;
  }

  if (paragraphAttributes.includeFontPadding !=
      oldProps->paragraphAttributes.includeFontPadding) {
    result["includeFontPadding"] = paragraphAttributes.includeFontPadding;
  }

  if (paragraphAttributes.android_hyphenationFrequency !=
      oldProps->paragraphAttributes.android_hyphenationFrequency) {
    result["android_hyphenationFrequency"] =
        toString(paragraphAttributes.android_hyphenationFrequency);
  }

  if (paragraphAttributes.textAlignVertical !=
      oldProps->paragraphAttributes.textAlignVertical) {
    if (!paragraphAttributes.textAlignVertical.has_value()) {
      result["textAlignVertical"] = nullptr;
    } else {
      result["textAlignVertical"] =
          toString(*paragraphAttributes.textAlignVertical);
    }
  }

  // Base text input props
  if (defaultValue != oldProps->defaultValue) {
    result["defaultValue"] = defaultValue;
  }

  if (placeholder != oldProps->placeholder) {
    result["placeholder"] = placeholder;
  }

  if (placeholderTextColor != oldProps->placeholderTextColor) {
    result["placeholderTextColor"] = colorOrNull(placeholderTextColor);
  }

  if (cursorColor != oldProps->cursorColor) {
    result["cursorColor"] = colorOrNull(cursorColor);
  }

  if (selectionColor != oldProps->selectionColor) {
    result["selectionColor"] = colorOrNull(selectionColor);
  }

  if (selectionHandleColor != oldProps->selectionHandleColor) {
    result["selectionHandleColor"] = colorOrNull(selectionHandleColor);
  }

  if (underlineColorAndroid != oldProps->underlineColorAndroid) {
    result["underlineColorAndroid"] = colorOrNull(underlineColorAndroid);
  }

  if (maxLength != oldProps->maxLength) {
    result["maxLength"] = maxLength == defaultProps.maxLength
        ? folly::dynamic(nullptr)
        : folly::dynamic(maxLength);
  }

  if (text != oldProps->text) {
    result["text"] = text;
  }

  if (mostRecentEventCount != oldProps->mostRecentEventCount) {
    result["mostRecentEventCount"] = mostRecentEventCount;
  }

  if (autoFocus != oldProps->autoFocus) {
    result["autoFocus"] = autoFocus;
  }

  if (autoCapitalize != oldProps->autoCapitalize) {
    result["autoCapitalize"] = autoCapitalize;
  }

  if (editable != oldProps->editable) {
    result["editable"] = editable;
  }

  if (readOnly != oldProps->readOnly) {
    result["readOnly"] = readOnly;
  }

  if (submitBehavior != oldProps->submitBehavior) {
    result["submitBehavior"] = toDynamic(submitBehavior);
  }

  if (multiline != oldProps->multiline) {
    result["multiline"] = multiline;
  }

  if (disableKeyboardShortcuts != oldProps->disableKeyboardShortcuts) {
    result["disableKeyboardShortcuts"] = disableKeyboardShortcuts;
  }

  if (acceptDragAndDropTypes != oldProps->acceptDragAndDropTypes) {
    result["acceptDragAndDropTypes"] = acceptDragAndDropTypes.has_value()
        ? toDynamic(acceptDragAndDropTypes.value())
        : nullptr;
  }

  // Android text input props
  if (autoComplete != oldProps->autoComplete) {
    result["autoComplete"] = stringOrNull(autoComplete);
  }

  if (returnKeyLabel != oldProps->returnKeyLabel) {
    result["returnKeyLabel"] = stringOrNull(returnKeyLabel);
  }

  if (hasNumberOfLines_ != oldProps->hasNumberOfLines_ ||
      numberOfLines != oldProps->numberOfLines) {
    result["numberOfLines"] = hasNumberOfLines_ ? folly::dynamic(numberOfLines)
                                                : folly::dynamic(nullptr);
  }

  if (disableFullscreenUI != oldProps->disableFullscreenUI) {
    result["disableFullscreenUI"] = disableFullscreenUI;
  }

  if (textBreakStrategy != oldProps->textBreakStrategy) {
    result["textBreakStrategy"] = textBreakStrategy;
  }

  if (inlineImageLeft != oldProps->inlineImageLeft) {
    result["inlineImageLeft"] = inlineImageLeft;
  }

  if (inlineImagePadding != oldProps->inlineImagePadding) {
    result["inlineImagePadding"] = inlineImagePadding;
  }

  if (importantForAutofill != oldProps->importantForAutofill) {
    result["importantForAutofill"] = importantForAutofill;
  }

  if (showSoftInputOnFocus != oldProps->showSoftInputOnFocus) {
    result["showSoftInputOnFocus"] = showSoftInputOnFocus;
  }

  if (hasAutoCorrect_ != oldProps->hasAutoCorrect_ ||
      autoCorrect != oldProps->autoCorrect) {
    result["autoCorrect"] =
        hasAutoCorrect_ ? folly::dynamic(autoCorrect) : folly::dynamic(nullptr);
  }

  if (textAttributes.allowFontScaling !=
      oldProps->textAttributes.allowFontScaling) {
    result["allowFontScaling"] = textAttributes.allowFontScaling.has_value()
        ? folly::dynamic(*textAttributes.allowFontScaling)
        : folly::dynamic(nullptr);
  }

  if (keyboardType != oldProps->keyboardType) {
    result["keyboardType"] = keyboardType;
  }

  if (returnKeyType != oldProps->returnKeyType) {
    result["returnKeyType"] = returnKeyType;
  }

  if (secureTextEntry != oldProps->secureTextEntry) {
    result["secureTextEntry"] = secureTextEntry;
  }

  if (value != oldProps->value) {
    result["value"] = value;
  }

  if (selectTextOnFocus != oldProps->selectTextOnFocus) {
    result["selectTextOnFocus"] = selectTextOnFocus;
  }

  if (caretHidden != oldProps->caretHidden) {
    result["caretHidden"] = caretHidden;
  }

  if (contextMenuHidden != oldProps->contextMenuHidden) {
    result["contextMenuHidden"] = contextMenuHidden;
  }

  if (textShadowColor != oldProps->textShadowColor) {
    result["textShadowColor"] = *textShadowColor;
  }

  if (textShadowRadius != oldProps->textShadowRadius) {
    result["textShadowRadius"] = textShadowRadius;
  }

  if (textDecorationLine != oldProps->textDecorationLine) {
    result["textDecorationLine"] = textDecorationLine;
  }

  if (fontStyle != oldProps->fontStyle) {
    result["fontStyle"] = fontStyle;
  }

  if (textShadowOffset != oldProps->textShadowOffset) {
    result["textShadowOffset"] = toDynamic(textShadowOffset);
  }

  if (textTransform != oldProps->textTransform) {
    result["textTransform"] = textTransform;
  }

  // TextAttributes uses NaN for an absent value, preserving explicit zero.
  updateTextFloat(
      result,
      "fontSize",
      textAttributes.fontSize,
      oldProps->textAttributes.fontSize);
  updateTextFloat(
      result,
      "maxFontSizeMultiplier",
      textAttributes.maxFontSizeMultiplier,
      oldProps->textAttributes.maxFontSizeMultiplier);
  updateTextFloat(
      result,
      "lineHeight",
      textAttributes.lineHeight,
      oldProps->textAttributes.lineHeight);
  updateTextFloat(
      result,
      "letterSpacing",
      textAttributes.letterSpacing,
      oldProps->textAttributes.letterSpacing);

  if (textAlign != oldProps->textAlign) {
    result["textAlign"] = stringOrNull(textAlign);
  }

  if (fontWeight != oldProps->fontWeight) {
    result["fontWeight"] = fontWeight;
  }

  if (fontFamily != oldProps->fontFamily) {
    result["fontFamily"] = stringOrNull(fontFamily);
  }

  if (fontVariants_ != oldProps->fontVariants_) {
    result["fontVariant"] = fontVariants_ ? toDynamic(*fontVariants_) : nullptr;
  }

  if (textAttributes.fontVariationSettings !=
      oldProps->textAttributes.fontVariationSettings) {
    result["fontVariationSettings"] =
        textAttributes.fontVariationSettings.has_value()
        ? folly::dynamic(*textAttributes.fontVariationSettings)
        : folly::dynamic(nullptr);
  }

  if (textInputEvents != oldProps->textInputEvents) {
    using Offset = AndroidTextInputEvents::Offset;
    const auto& oldEvents = oldProps->textInputEvents;
    updateEventProp(
        result, textInputEvents, oldEvents, Offset::KeyPress, "onKeyPress");
    updateEventProp(
        result,
        textInputEvents,
        oldEvents,
        Offset::SelectionChange,
        "onSelectionChange");
    updateEventProp(
        result,
        textInputEvents,
        oldEvents,
        Offset::ContentSizeChange,
        "onContentSizeChange");
    updateEventProp(
        result, textInputEvents, oldEvents, Offset::Scroll, "onScroll");
  }

  return result;
}

} // namespace facebook::react
