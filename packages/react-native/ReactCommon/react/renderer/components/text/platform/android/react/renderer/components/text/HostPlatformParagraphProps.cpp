/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "HostPlatformParagraphProps.h"

#include <typeinfo>

#include <react/renderer/attributedstring/conversions.h>
#include <react/renderer/attributedstring/primitives.h>
#include <react/renderer/components/text/conversions.h>
#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/components/view/DynamicPropsSink.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#endif
#include <react/renderer/core/graphicsConversions.h>
#include <react/renderer/core/propsConversions.h>
#include <react/renderer/debug/debugStringConvertibleUtils.h>
#include <react/utils/FloatComparison.h>

#include <glog/logging.h>

namespace facebook::react {

HostPlatformParagraphProps::HostPlatformParagraphProps(
    const PropsParserContext& context,
    const HostPlatformParagraphProps& sourceProps,
    const RawProps& rawProps)
    : BaseParagraphProps(context, sourceProps, rawProps),
      disabled(convertRawProp(
          context,
          rawProps,
          "disabled",
          sourceProps.disabled,
          false)),
      selectionColor(convertRawProp(
          context,
          rawProps,
          "selectionColor",
          sourceProps.selectionColor,
          {})),
      dataDetectorType(convertRawProp(
          context,
          rawProps,
          "dataDetectorType",
          sourceProps.dataDetectorType,
          {}))

{};

void HostPlatformParagraphProps::setProp(
    const PropsParserContext& context,
    RawPropsPropNameHash hash,
    const char* propName,
    const RawValue& value) {
  // All Props structs setProp methods must always, unconditionally,
  // call all super::setProp methods, since multiple structs may
  // reuse the same values.
  BaseParagraphProps::setProp(context, hash, propName, value);

  static auto defaults = HostPlatformParagraphProps{};

  switch (hash) {
    RAW_SET_PROP_SWITCH_CASE_BASIC(disabled);
    RAW_SET_PROP_SWITCH_CASE_BASIC(selectionColor);
    RAW_SET_PROP_SWITCH_CASE_BASIC(dataDetectorType);
  }
}

#pragma mark - DebugStringConvertible

#if RN_DEBUG_STRING_CONVERTIBLE
SharedDebugStringConvertibleList HostPlatformParagraphProps::getDebugProps()
    const {
  return BaseParagraphProps::getDebugProps() +
      SharedDebugStringConvertibleList{
          debugStringConvertibleItem("disabled", disabled),
          debugStringConvertibleItem("selectionColor", selectionColor),
          debugStringConvertibleItem("dataDetectorType", dataDetectorType)};
}
#endif

#ifdef RN_SERIALIZABLE_STATE

ComponentName HostPlatformParagraphProps::getDiffPropsImplementationTarget()
    const {
  return "Paragraph";
}

static const HostPlatformParagraphProps* propsOrDefaults(const Props* props) {
  static const auto defaultProps = HostPlatformParagraphProps();

  return props == nullptr
      ? &defaultProps
      : static_cast<const HostPlatformParagraphProps*>(props);
}

folly::dynamic HostPlatformParagraphProps::getDiffProps(
    const Props* prevProps) const {
  const auto* oldProps = propsOrDefaults(prevProps);

  folly::dynamic result = ViewProps::getDiffProps(oldProps);

  DynamicPropsSink sink{result};
  diffProps(sink, *oldProps);
  return result;
}

bool HostPlatformParagraphProps::getBinaryDiffProps(
    BinaryPropsWriter& writer,
    const Props* prevProps) const {
  const auto* oldProps = propsOrDefaults(prevProps);

  ViewProps::writeViewBinaryDiffProps(writer, oldProps);

  diffProps(writer, *oldProps);
  // A subclass that does not write its own records sends its props as a map.
  return typeid(*this) == typeid(HostPlatformParagraphProps);
}

template <typename Sink>
void HostPlatformParagraphProps::diffProps(
    Sink& sink,
    const HostPlatformParagraphProps& oldProps) const {
  diffTextAttributes(sink, oldProps);

  if (paragraphAttributes.maximumNumberOfLines !=
      oldProps.paragraphAttributes.maximumNumberOfLines) {
    sink.set(
        ParagraphPropId::NumberOfLines,
        paragraphAttributes.maximumNumberOfLines);
  }
  if (paragraphAttributes.ellipsizeMode !=
      oldProps.paragraphAttributes.ellipsizeMode) {
    sink.setEnum(
        ParagraphPropId::EllipsizeMode, paragraphAttributes.ellipsizeMode);
  }
  if (paragraphAttributes.textBreakStrategy !=
      oldProps.paragraphAttributes.textBreakStrategy) {
    sink.setEnum(
        ParagraphPropId::TextBreakStrategy,
        paragraphAttributes.textBreakStrategy);
  }
  if (paragraphAttributes.adjustsFontSizeToFit !=
      oldProps.paragraphAttributes.adjustsFontSizeToFit) {
    sink.set(
        ParagraphPropId::AdjustsFontSizeToFit,
        paragraphAttributes.adjustsFontSizeToFit);
  }
  if (!floatEquality(
          paragraphAttributes.minimumFontScale,
          oldProps.paragraphAttributes.minimumFontScale)) {
    sink.set(
        ParagraphPropId::MinimumFontScale,
        paragraphAttributes.minimumFontScale);
  }
  if (!floatEquality(
          paragraphAttributes.minimumFontSize,
          oldProps.paragraphAttributes.minimumFontSize)) {
    sink.set(
        ParagraphPropId::MinimumFontSize, paragraphAttributes.minimumFontSize);
  }
  if (paragraphAttributes.includeFontPadding !=
      oldProps.paragraphAttributes.includeFontPadding) {
    sink.set(
        ParagraphPropId::IncludeFontPadding,
        paragraphAttributes.includeFontPadding);
  }
  if (paragraphAttributes.android_hyphenationFrequency !=
      oldProps.paragraphAttributes.android_hyphenationFrequency) {
    sink.setEnum(
        ParagraphPropId::AndroidHyphenationFrequency,
        paragraphAttributes.android_hyphenationFrequency);
  }
  if (paragraphAttributes.lineBreak != oldProps.paragraphAttributes.lineBreak) {
    sink.setEnum(ParagraphPropId::LineBreak, paragraphAttributes.lineBreak);
  }
  if (paragraphAttributes.wordBreak != oldProps.paragraphAttributes.wordBreak) {
    sink.setEnum(ParagraphPropId::WordBreak, paragraphAttributes.wordBreak);
  }
  if (paragraphAttributes.textAlignVertical !=
      oldProps.paragraphAttributes.textAlignVertical) {
    sink.setEnum(
        ParagraphPropId::TextAlignVertical,
        paragraphAttributes.textAlignVertical);
  }
  if (isSelectable != oldProps.isSelectable) {
    sink.set(ParagraphPropId::Selectable, isSelectable);
  }
  if (onTextLayout != oldProps.onTextLayout) {
    sink.set(ParagraphPropId::OnTextLayout, onTextLayout);
  }
  if (disabled != oldProps.disabled) {
    sink.set(ParagraphPropId::Disabled, disabled);
  }
  if (selectionColor != oldProps.selectionColor) {
    if (selectionColor.has_value()) {
      sink.set(ParagraphPropId::SelectionColor, *selectionColor.value());
    } else {
      sink.set(ParagraphPropId::SelectionColor, nullptr);
    }
  }
  if (dataDetectorType != oldProps.dataDetectorType) {
    sink.setEnum(ParagraphPropId::DataDetectorType, dataDetectorType);
  }
}

#endif
} // namespace facebook::react
