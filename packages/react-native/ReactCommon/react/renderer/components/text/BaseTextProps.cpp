/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "BaseTextProps.h"

#include <react/renderer/attributedstring/conversions.h>
#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/core/BinaryPropsWriter.h>
#include <react/renderer/components/view/DynamicPropsSink.h>
#endif
#include <react/renderer/core/graphicsConversions.h>
#include <react/renderer/core/propsConversions.h>
#include <react/renderer/debug/DebugStringConvertibleItem.h>
#include <react/utils/FloatComparison.h>

#include <cmath>

namespace facebook::react {

static TextAttributes convertRawProp(
    const PropsParserContext& context,
    const RawProps& rawProps,
    const TextAttributes& sourceTextAttributes,
    const TextAttributes& defaultTextAttributes) {
  auto textAttributes = TextAttributes{};

  // Color (not accessed by ViewProps)
  textAttributes.foregroundColor = convertRawProp(
      context,
      rawProps,
      "color",
      sourceTextAttributes.foregroundColor,
      defaultTextAttributes.foregroundColor);

  // Font
  textAttributes.fontFamily = convertRawProp(
      context,
      rawProps,
      "fontFamily",
      sourceTextAttributes.fontFamily,
      defaultTextAttributes.fontFamily);
  textAttributes.fontSize = convertRawProp(
      context,
      rawProps,
      "fontSize",
      sourceTextAttributes.fontSize,
      defaultTextAttributes.fontSize);
  textAttributes.fontSizeMultiplier = convertRawProp(
      context,
      rawProps,
      "fontSizeMultiplier",
      sourceTextAttributes.fontSizeMultiplier,
      defaultTextAttributes.fontSizeMultiplier);
  textAttributes.fontWeight = convertRawProp(
      context,
      rawProps,
      "fontWeight",
      sourceTextAttributes.fontWeight,
      defaultTextAttributes.fontWeight);
  textAttributes.fontStyle = convertRawProp(
      context,
      rawProps,
      "fontStyle",
      sourceTextAttributes.fontStyle,
      defaultTextAttributes.fontStyle);
  textAttributes.fontVariant = convertRawProp(
      context,
      rawProps,
      "fontVariant",
      sourceTextAttributes.fontVariant,
      defaultTextAttributes.fontVariant);
  textAttributes.fontVariationSettings = convertRawProp(
      context,
      rawProps,
      "fontVariationSettings",
      sourceTextAttributes.fontVariationSettings,
      defaultTextAttributes.fontVariationSettings);
  textAttributes.allowFontScaling = convertRawProp(
      context,
      rawProps,
      "allowFontScaling",
      sourceTextAttributes.allowFontScaling,
      defaultTextAttributes.allowFontScaling);
  textAttributes.maxFontSizeMultiplier = convertRawProp(
      context,
      rawProps,
      "maxFontSizeMultiplier",
      sourceTextAttributes.maxFontSizeMultiplier,
      defaultTextAttributes.maxFontSizeMultiplier);
  textAttributes.dynamicTypeRamp = convertRawProp(
      context,
      rawProps,
      "dynamicTypeRamp",
      sourceTextAttributes.dynamicTypeRamp,
      defaultTextAttributes.dynamicTypeRamp);
  textAttributes.letterSpacing = convertRawProp(
      context,
      rawProps,
      "letterSpacing",
      sourceTextAttributes.letterSpacing,
      defaultTextAttributes.letterSpacing);
  textAttributes.textTransform = convertRawProp(
      context,
      rawProps,
      "textTransform",
      sourceTextAttributes.textTransform,
      defaultTextAttributes.textTransform);

  // Paragraph
  textAttributes.lineHeight = convertRawProp(
      context,
      rawProps,
      "lineHeight",
      sourceTextAttributes.lineHeight,
      defaultTextAttributes.lineHeight);
  textAttributes.alignment = convertRawProp(
      context,
      rawProps,
      "textAlign",
      sourceTextAttributes.alignment,
      defaultTextAttributes.alignment);
  textAttributes.baseWritingDirection = convertRawProp(
      context,
      rawProps,
      "writingDirection",
      sourceTextAttributes.baseWritingDirection,
      defaultTextAttributes.baseWritingDirection);
  textAttributes.lineBreakStrategy = convertRawProp(
      context,
      rawProps,
      "lineBreakStrategyIOS",
      sourceTextAttributes.lineBreakStrategy,
      defaultTextAttributes.lineBreakStrategy);
  textAttributes.lineBreakMode = convertRawProp(
      context,
      rawProps,
      "lineBreakModeIOS",
      sourceTextAttributes.lineBreakMode,
      defaultTextAttributes.lineBreakMode);

  // Decoration
  textAttributes.textDecorationColor = convertRawProp(
      context,
      rawProps,
      "textDecorationColor",
      sourceTextAttributes.textDecorationColor,
      defaultTextAttributes.textDecorationColor);
  textAttributes.textDecorationLineType = convertRawProp(
      context,
      rawProps,
      "textDecorationLine",
      sourceTextAttributes.textDecorationLineType,
      defaultTextAttributes.textDecorationLineType);
  textAttributes.textDecorationStyle = convertRawProp(
      context,
      rawProps,
      "textDecorationStyle",
      sourceTextAttributes.textDecorationStyle,
      defaultTextAttributes.textDecorationStyle);

  // Shadow
  textAttributes.textShadowOffset = convertRawProp(
      context,
      rawProps,
      "textShadowOffset",
      sourceTextAttributes.textShadowOffset,
      defaultTextAttributes.textShadowOffset);
  textAttributes.textShadowRadius = convertRawProp(
      context,
      rawProps,
      "textShadowRadius",
      sourceTextAttributes.textShadowRadius,
      defaultTextAttributes.textShadowRadius);
  textAttributes.textShadowColor = convertRawProp(
      context,
      rawProps,
      "textShadowColor",
      sourceTextAttributes.textShadowColor,
      defaultTextAttributes.textShadowColor);

  // Special
  textAttributes.isHighlighted = convertRawProp(
      context,
      rawProps,
      "isHighlighted",
      sourceTextAttributes.isHighlighted,
      defaultTextAttributes.isHighlighted);
  textAttributes.isPressable = convertRawProp(
      context,
      rawProps,
      "isPressable",
      sourceTextAttributes.isPressable,
      defaultTextAttributes.isPressable);

  // In general, we want this class to access props in the same order
  // that ViewProps accesses them in, so that RawPropParser can optimize
  // accesses. This is both theoretical, and ParagraphProps takes advantage
  // of this.
  // In particular: accessibilityRole, opacity, and backgroundColor also
  // are parsed first by ViewProps (and indirectly AccessibilityProps).
  // However, since RawPropsParser will always store these props /before/
  // the unique BaseTextProps props, it is most efficient to parse these, in
  // order, /after/ all of the other BaseTextProps, so that the RawPropsParser
  // index rolls over only once instead of twice.
  textAttributes.accessibilityRole = convertRawProp(
      context,
      rawProps,
      "accessibilityRole",
      sourceTextAttributes.accessibilityRole,
      defaultTextAttributes.accessibilityRole);

  textAttributes.role = convertRawProp(
      context,
      rawProps,
      "role",
      sourceTextAttributes.role,
      defaultTextAttributes.role);

  // Color (accessed in this order by ViewProps)
  textAttributes.opacity = convertRawProp(
      context,
      rawProps,
      "opacity",
      sourceTextAttributes.opacity,
      defaultTextAttributes.opacity);
  textAttributes.backgroundColor = convertRawProp(
      context,
      rawProps,
      "backgroundColor",
      sourceTextAttributes.backgroundColor,
      defaultTextAttributes.backgroundColor);

  return textAttributes;
}

BaseTextProps::BaseTextProps(
    const PropsParserContext& context,
    const BaseTextProps& sourceProps,
    const RawProps& rawProps)
    : textAttributes(convertRawProp(
          context,
          rawProps,
          sourceProps.textAttributes,
          TextAttributes{})) {};

void BaseTextProps::setProp(
    const PropsParserContext& context,
    RawPropsPropNameHash hash,
    const char* /*propName*/,
    const RawValue& value) {
  static auto defaults = TextAttributes{};

  switch (hash) {
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, foregroundColor, "color");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, fontFamily, "fontFamily");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, fontSize, "fontSize");
    REBUILD_FIELD_SWITCH_CASE(
        defaults,
        value,
        textAttributes,
        fontSizeMultiplier,
        "fontSizeMultiplier");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, fontWeight, "fontWeight");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, fontStyle, "fontStyle");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, fontVariant, "fontVariant");
    REBUILD_FIELD_SWITCH_CASE(
        defaults,
        value,
        textAttributes,
        fontVariationSettings,
        "fontVariationSettings");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, allowFontScaling, "allowFontScaling");
    REBUILD_FIELD_SWITCH_CASE(
        defaults,
        value,
        textAttributes,
        maxFontSizeMultiplier,
        "maxFontSizeMultiplier");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, dynamicTypeRamp, "dynamicTypeRamp");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, letterSpacing, "letterSpacing");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, textTransform, "textTransform");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, lineHeight, "lineHeight");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, alignment, "textAlign");
    REBUILD_FIELD_SWITCH_CASE(
        defaults,
        value,
        textAttributes,
        baseWritingDirection,
        "writingDirection");
    REBUILD_FIELD_SWITCH_CASE(
        defaults,
        value,
        textAttributes,
        lineBreakStrategy,
        "lineBreakStrategyIOS");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, lineBreakMode, "lineBreakModeIOS");
    REBUILD_FIELD_SWITCH_CASE(
        defaults,
        value,
        textAttributes,
        textDecorationColor,
        "textDecorationColor");
    REBUILD_FIELD_SWITCH_CASE(
        defaults,
        value,
        textAttributes,
        textDecorationLineType,
        "textDecorationLine");
    REBUILD_FIELD_SWITCH_CASE(
        defaults,
        value,
        textAttributes,
        textDecorationStyle,
        "textDecorationStyle");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, textShadowOffset, "textShadowOffset");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, textShadowRadius, "textShadowRadius");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, textShadowColor, "textShadowColor");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, isHighlighted, "isHighlighted");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, isPressable, "isPressable");
    REBUILD_FIELD_SWITCH_CASE(
        defaults,
        value,
        textAttributes,
        accessibilityRole,
        "accessibilityRole");
    REBUILD_FIELD_SWITCH_CASE(defaults, value, textAttributes, role, "role");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, opacity, "opacity");
    REBUILD_FIELD_SWITCH_CASE(
        defaults, value, textAttributes, backgroundColor, "backgroundColor");
  }
}

#pragma mark - DebugStringConvertible

#if RN_DEBUG_STRING_CONVERTIBLE
SharedDebugStringConvertibleList BaseTextProps::getDebugProps() const {
  return textAttributes.getDebugProps();
}
#endif

#ifdef RN_SERIALIZABLE_STATE

// The Int of fontWeight indexes "100" to "900".
static int32_t binaryEnumValue(FontWeight fontWeight) {
  return static_cast<int32_t>(fontWeight) / 100 - 1;
}

template <typename Sink>
void BaseTextProps::diffTextAttributes(
    Sink& sink,
    const BaseTextProps& oldProps) const {
  if (textAttributes.foregroundColor !=
      oldProps.textAttributes.foregroundColor) {
    sink.set(ParagraphPropId::Color, *textAttributes.foregroundColor);
  }
  if (textAttributes.fontFamily != oldProps.textAttributes.fontFamily) {
    sink.set(ParagraphPropId::FontFamily, textAttributes.fontFamily);
  }
  if (!floatEquality(
          textAttributes.fontSize, oldProps.textAttributes.fontSize)) {
    sink.set(ParagraphPropId::FontSize, textAttributes.fontSize);
  }
  if (!floatEquality(
          textAttributes.fontSizeMultiplier,
          oldProps.textAttributes.fontSizeMultiplier)) {
    sink.set(
        ParagraphPropId::FontSizeMultiplier, textAttributes.fontSizeMultiplier);
  }
  if (textAttributes.fontWeight != oldProps.textAttributes.fontWeight) {
    sink.setEnum(ParagraphPropId::FontWeight, textAttributes.fontWeight);
  }
  if (textAttributes.fontStyle != oldProps.textAttributes.fontStyle) {
    sink.setEnum(ParagraphPropId::FontStyle, textAttributes.fontStyle);
  }
  if (textAttributes.fontVariant != oldProps.textAttributes.fontVariant) {
    if (textAttributes.fontVariant.has_value()) {
      sink.set(
          ParagraphPropId::FontVariant,
          toString(textAttributes.fontVariant.value()));
    } else {
      sink.set(ParagraphPropId::FontVariant, nullptr);
    }
  }
  if (textAttributes.fontVariationSettings !=
      oldProps.textAttributes.fontVariationSettings) {
    if (textAttributes.fontVariationSettings.has_value()) {
      sink.set(
          ParagraphPropId::FontVariationSettings,
          textAttributes.fontVariationSettings.value());
    } else {
      sink.set(ParagraphPropId::FontVariationSettings, nullptr);
    }
  }
  if (textAttributes.allowFontScaling !=
      oldProps.textAttributes.allowFontScaling) {
    if (textAttributes.allowFontScaling.has_value()) {
      sink.set(
          ParagraphPropId::AllowFontScaling,
          textAttributes.allowFontScaling.value());
    } else {
      sink.set(ParagraphPropId::AllowFontScaling, nullptr);
    }
  }
  if (!floatEquality(
          textAttributes.maxFontSizeMultiplier,
          oldProps.textAttributes.maxFontSizeMultiplier)) {
    sink.set(
        ParagraphPropId::MaxFontSizeMultiplier,
        textAttributes.maxFontSizeMultiplier);
  }
  if (textAttributes.dynamicTypeRamp !=
      oldProps.textAttributes.dynamicTypeRamp) {
    sink.setEnum(
        ParagraphPropId::DynamicTypeRamp, textAttributes.dynamicTypeRamp);
  }
  if (!floatEquality(
          textAttributes.letterSpacing,
          oldProps.textAttributes.letterSpacing)) {
    if (std::isnan(textAttributes.letterSpacing)) {
      sink.set(ParagraphPropId::LetterSpacing, nullptr);
    } else {
      sink.set(ParagraphPropId::LetterSpacing, textAttributes.letterSpacing);
    }
  }
  if (textAttributes.textTransform != oldProps.textAttributes.textTransform) {
    sink.setEnum(ParagraphPropId::TextTransform, textAttributes.textTransform);
  }
  if (!floatEquality(
          textAttributes.lineHeight, oldProps.textAttributes.lineHeight)) {
    sink.set(ParagraphPropId::LineHeight, textAttributes.lineHeight);
  }
  if (textAttributes.alignment != oldProps.textAttributes.alignment) {
    sink.setEnum(ParagraphPropId::TextAlign, textAttributes.alignment);
  }
  if (textAttributes.baseWritingDirection !=
      oldProps.textAttributes.baseWritingDirection) {
    sink.setEnum(
        ParagraphPropId::BaseWritingDirection,
        textAttributes.baseWritingDirection);
  }
  if (textAttributes.lineBreakStrategy !=
      oldProps.textAttributes.lineBreakStrategy) {
    sink.setEnum(
        ParagraphPropId::LineBreakStrategyIOS,
        textAttributes.lineBreakStrategy);
  }
  if (textAttributes.lineBreakMode != oldProps.textAttributes.lineBreakMode) {
    sink.setEnum(
        ParagraphPropId::LineBreakModeIOS, textAttributes.lineBreakMode);
  }
  if (textAttributes.textDecorationColor !=
      oldProps.textAttributes.textDecorationColor) {
    sink.set(
        ParagraphPropId::TextDecorationColor,
        *textAttributes.textDecorationColor);
  }
  if (textAttributes.textDecorationLineType !=
      oldProps.textAttributes.textDecorationLineType) {
    sink.setEnum(
        ParagraphPropId::TextDecorationLine,
        textAttributes.textDecorationLineType);
  }
  if (textAttributes.textDecorationStyle !=
      oldProps.textAttributes.textDecorationStyle) {
    sink.setEnum(
        ParagraphPropId::TextDecorationStyle,
        textAttributes.textDecorationStyle);
  }
  if (textAttributes.textShadowOffset !=
      oldProps.textAttributes.textShadowOffset) {
    if (textAttributes.textShadowOffset.has_value()) {
      sink.set(
          ParagraphPropId::TextShadowOffset,
          textAttributes.textShadowOffset.value());
    } else {
      sink.set(ParagraphPropId::TextShadowOffset, nullptr);
    }
  }
  if (!floatEquality(
          textAttributes.textShadowRadius,
          oldProps.textAttributes.textShadowRadius)) {
    sink.set(
        ParagraphPropId::TextShadowRadius, textAttributes.textShadowRadius);
  }
  if (textAttributes.textShadowColor !=
      oldProps.textAttributes.textShadowColor) {
    sink.set(ParagraphPropId::TextShadowColor, *textAttributes.textShadowColor);
  }
  if (textAttributes.isHighlighted != oldProps.textAttributes.isHighlighted) {
    if (textAttributes.isHighlighted.has_value()) {
      sink.set(
          ParagraphPropId::IsHighlighted, textAttributes.isHighlighted.value());
    } else {
      sink.set(ParagraphPropId::IsHighlighted, nullptr);
    }
  }
  if (textAttributes.isPressable != oldProps.textAttributes.isPressable) {
    if (textAttributes.isPressable.has_value()) {
      sink.set(
          ParagraphPropId::IsPressable, textAttributes.isPressable.value());
    } else {
      sink.set(ParagraphPropId::IsPressable, nullptr);
    }
  }
  if (textAttributes.accessibilityRole !=
      oldProps.textAttributes.accessibilityRole) {
    sink.setEnum(
        ViewPropId::AccessibilityRole, textAttributes.accessibilityRole);
  }
  if (textAttributes.role != oldProps.textAttributes.role) {
    sink.setEnum(ViewPropId::Role, textAttributes.role);
  }
  if (!floatEquality(textAttributes.opacity, oldProps.textAttributes.opacity)) {
    sink.set(ViewPropId::Opacity, textAttributes.opacity);
  }
  if (textAttributes.backgroundColor !=
      oldProps.textAttributes.backgroundColor) {
    sink.set(ViewPropId::BackgroundColor, *textAttributes.backgroundColor);
  }
}

void BaseTextProps::appendTextAttributesProps(
    folly::dynamic& result,
    const BaseTextProps* oldProps) const {
  DynamicPropsSink sink{result};
  diffTextAttributes(sink, *oldProps);
}

template void BaseTextProps::diffTextAttributes(
    DynamicPropsSink& sink,
    const BaseTextProps& oldProps) const;
template void BaseTextProps::diffTextAttributes(
    BinaryPropsWriter& sink,
    const BaseTextProps& oldProps) const;

#endif
} // namespace facebook::react
