/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "BinaryAnimatedProps.h"

#ifdef RN_SERIALIZABLE_STATE
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/renderer/components/view/BoxShadowPropsConversions.h>
#include <react/renderer/components/view/FilterPropsConversions.h>
#include <react/renderer/components/view/ViewPropsBinaryConversions.h>
#include <react/renderer/components/view/propsConversions.h>
#include <react/renderer/core/PropsMacros.h>
#include <react/renderer/core/graphicsConversions.h>
#include <algorithm>
#include <bit>
#include <tuple>
#include <unordered_map>

namespace facebook::react {
namespace {
bool hasPlatformColor(const folly::dynamic& value) {
  if (value.isArray()) {
    return std::any_of(value.begin(), value.end(), hasPlatformColor);
  }
  if (value.isObject()) {
    for (const auto& [key, child] : value.items()) {
      if (key == "color" && child.isObject()) {
        return true;
      }
      if (hasPlatformColor(child)) {
        return true;
      }
    }
  }
  return false;
}

bool hasPlatformColorOrFunction(
    jsi::Runtime& runtime,
    const jsi::Value& value) {
  if (!value.isObject()) {
    return false;
  }
  auto object = value.getObject(runtime);
  if (object.isFunction(runtime)) {
    return true;
  }
  if (object.isArray(runtime)) {
    auto array = object.getArray(runtime);
    for (size_t i = 0, size = array.size(runtime); i < size; i++) {
      if (hasPlatformColorOrFunction(
              runtime, array.getValueAtIndex(runtime, i))) {
        return true;
      }
    }
    return false;
  }
  auto names = object.getPropertyNames(runtime);
  for (size_t i = 0, size = names.size(runtime); i < size; i++) {
    auto name = names.getValueAtIndex(runtime, i).getString(runtime);
    auto child = object.getProperty(runtime, name);
    if (child.isObject() && name.utf8(runtime) == "color") {
      return true;
    }
    if (hasPlatformColorOrFunction(runtime, child)) {
      return true;
    }
  }
  return false;
}

void writeViewProp(
    BinaryPropsWriter& writer,
    ViewPropId id,
    const BaseViewProps& props) {
  switch (id) {
    case ViewPropId::Opacity:
      writer.set(id, props.opacity);
      return;
    case ViewPropId::Transform:
      writer.set(id, TransformOperations{props.transform});
      return;
    case ViewPropId::TransformOrigin:
      writer.set(id, props.transformOrigin);
      return;
    case ViewPropId::BackgroundColor:
      writer.set(id, *props.backgroundColor);
      return;
    case ViewPropId::ShadowColor:
      writeShadowColor(writer, id, props.shadowColor);
      return;
    case ViewPropId::ShadowOffset:
      writer.set(id, props.shadowOffset);
      return;
    case ViewPropId::ShadowOpacity:
      writer.set(id, props.shadowOpacity);
      return;
    case ViewPropId::ShadowRadius:
      writer.set(id, props.shadowRadius);
      return;
    case ViewPropId::Filter:
      writer.set(id, props.filter);
      return;
    case ViewPropId::OutlineColor:
      writer.set(id, *props.outlineColor);
      return;
    case ViewPropId::OutlineOffset:
      writer.set(id, props.outlineOffset);
      return;
    case ViewPropId::OutlineStyle:
      writer.setEnum(id, props.outlineStyle);
      return;
    case ViewPropId::OutlineWidth:
      writer.set(id, props.outlineWidth);
      return;
    case ViewPropId::ZIndex:
      writer.set(id, props.zIndex);
      return;
    case ViewPropId::PointerEvents:
      writer.setEnum(id, props.pointerEvents);
      return;
    case ViewPropId::Isolation:
      writer.setEnum(id, props.isolation);
      return;
    case ViewPropId::Cursor:
      writer.setEnum(id, props.cursor);
      return;
    case ViewPropId::BoxShadow:
      writer.set(id, props.boxShadow);
      return;
    case ViewPropId::MixBlendMode:
      writer.setEnum(id, props.mixBlendMode);
      return;
    case ViewPropId::BackfaceVisibility:
      writer.setEnum(id, props.backfaceVisibility);
      return;
    case ViewPropId::Width:
      writeYogaValue(
          writer, id, props.yogaStyle.dimension(yoga::Dimension::Width));
      return;
    case ViewPropId::Height:
      writeYogaValue(
          writer, id, props.yogaStyle.dimension(yoga::Dimension::Height));
      return;
    case ViewPropId::Flex:
      writeYogaValue(writer, id, props.yogaStyle.flex());
      return;
    case ViewPropId::AlignContent:
      writeYogaValue(writer, id, props.yogaStyle.alignContent());
      return;
    case ViewPropId::AlignItems:
      writeYogaValue(writer, id, props.yogaStyle.alignItems());
      return;
    case ViewPropId::AlignSelf:
      writeYogaValue(writer, id, props.yogaStyle.alignSelf());
      return;
    case ViewPropId::AspectRatio:
      writeYogaValue(writer, id, props.yogaStyle.aspectRatio());
      return;
    case ViewPropId::BoxSizing:
      writeYogaValue(writer, id, props.yogaStyle.boxSizing());
      return;
    case ViewPropId::Display:
      writeYogaValue(writer, id, props.yogaStyle.display());
      return;
    case ViewPropId::FlexBasis:
      writeYogaValue(writer, id, props.yogaStyle.flexBasis());
      return;
    case ViewPropId::FlexDirection:
      writeYogaValue(writer, id, props.yogaStyle.flexDirection());
      return;
    case ViewPropId::RowGap:
      writeYogaValue(writer, id, props.yogaStyle.gap(yoga::Gutter::Row));
      return;
    case ViewPropId::ColumnGap:
      writeYogaValue(writer, id, props.yogaStyle.gap(yoga::Gutter::Column));
      return;
    case ViewPropId::FlexGrow:
      writeYogaValue(writer, id, props.yogaStyle.flexGrow());
      return;
    case ViewPropId::FlexShrink:
      writeYogaValue(writer, id, props.yogaStyle.flexShrink());
      return;
    case ViewPropId::FlexWrap:
      writeYogaValue(writer, id, props.yogaStyle.flexWrap());
      return;
    case ViewPropId::JustifyContent:
      writeYogaValue(writer, id, props.yogaStyle.justifyContent());
      return;
    case ViewPropId::MaxHeight:
      writeYogaValue(
          writer, id, props.yogaStyle.maxDimension(yoga::Dimension::Height));
      return;
    case ViewPropId::MaxWidth:
      writeYogaValue(
          writer, id, props.yogaStyle.maxDimension(yoga::Dimension::Width));
      return;
    case ViewPropId::MinHeight:
      writeYogaValue(
          writer, id, props.yogaStyle.minDimension(yoga::Dimension::Height));
      return;
    case ViewPropId::MinWidth:
      writeYogaValue(
          writer, id, props.yogaStyle.minDimension(yoga::Dimension::Width));
      return;
    case ViewPropId::StyleOverflow:
      writeYogaValue(writer, id, props.yogaStyle.overflow());
      return;
    case ViewPropId::PositionType:
      writeYogaValue(writer, id, props.yogaStyle.positionType());
      return;
    case ViewPropId::Direction:
      writeYogaValue(writer, id, props.yogaStyle.direction());
      return;
    case ViewPropId::BorderRadius:
      writeRadius(writer, id, props.borderRadii.all);
      return;
    case ViewPropId::BorderTopLeftRadius:
      writeRadius(writer, id, props.borderRadii.topLeft);
      return;
    case ViewPropId::BorderTopRightRadius:
      writeRadius(writer, id, props.borderRadii.topRight);
      return;
    case ViewPropId::BorderBottomRightRadius:
      writeRadius(writer, id, props.borderRadii.bottomRight);
      return;
    case ViewPropId::BorderBottomLeftRadius:
      writeRadius(writer, id, props.borderRadii.bottomLeft);
      return;
    case ViewPropId::BorderTopStartRadius:
      writeRadius(writer, id, props.borderRadii.topStart);
      return;
    case ViewPropId::BorderTopEndRadius:
      writeRadius(writer, id, props.borderRadii.topEnd);
      return;
    case ViewPropId::BorderBottomStartRadius:
      writeRadius(writer, id, props.borderRadii.bottomStart);
      return;
    case ViewPropId::BorderBottomEndRadius:
      writeRadius(writer, id, props.borderRadii.bottomEnd);
      return;
    case ViewPropId::BorderEndEndRadius:
      writeRadius(writer, id, props.borderRadii.endEnd);
      return;
    case ViewPropId::BorderEndStartRadius:
      writeRadius(writer, id, props.borderRadii.endStart);
      return;
    case ViewPropId::BorderStartEndRadius:
      writeRadius(writer, id, props.borderRadii.startEnd);
      return;
    case ViewPropId::BorderStartStartRadius:
      writeRadius(writer, id, props.borderRadii.startStart);
      return;
    case ViewPropId::BorderColor:
      writeColor(writer, id, props.borderColors.all);
      return;
    case ViewPropId::BorderLeftColor:
      writeColor(writer, id, props.borderColors.left);
      return;
    case ViewPropId::BorderRightColor:
      writeColor(writer, id, props.borderColors.right);
      return;
    case ViewPropId::BorderTopColor:
      writeColor(writer, id, props.borderColors.top);
      return;
    case ViewPropId::BorderBottomColor:
      writeColor(writer, id, props.borderColors.bottom);
      return;
    case ViewPropId::BorderEndColor:
      writeColor(writer, id, props.borderColors.end);
      return;
    case ViewPropId::BorderStartColor:
      writeColor(writer, id, props.borderColors.start);
      return;
    case ViewPropId::BorderBlockColor:
      writeColor(writer, id, props.borderColors.block);
      return;
    case ViewPropId::BorderBlockEndColor:
      writeColor(writer, id, props.borderColors.blockEnd);
      return;
    case ViewPropId::BorderBlockStartColor:
      writeColor(writer, id, props.borderColors.blockStart);
      return;
    case ViewPropId::BorderCurve:
      writer.setEnum(id, props.borderCurves.all);
      return;
    case ViewPropId::BorderTopLeftCurve:
      writer.setEnum(id, props.borderCurves.topLeft);
      return;
    case ViewPropId::BorderTopRightCurve:
      writer.setEnum(id, props.borderCurves.topRight);
      return;
    case ViewPropId::BorderBottomRightCurve:
      writer.setEnum(id, props.borderCurves.bottomRight);
      return;
    case ViewPropId::BorderBottomLeftCurve:
      writer.setEnum(id, props.borderCurves.bottomLeft);
      return;
    case ViewPropId::BorderTopStartCurve:
      writer.setEnum(id, props.borderCurves.topStart);
      return;
    case ViewPropId::BorderTopEndCurve:
      writer.setEnum(id, props.borderCurves.topEnd);
      return;
    case ViewPropId::BorderBottomStartCurve:
      writer.setEnum(id, props.borderCurves.bottomStart);
      return;
    case ViewPropId::BorderBottomEndCurve:
      writer.setEnum(id, props.borderCurves.bottomEnd);
      return;
    case ViewPropId::BorderEndEndCurve:
      writer.setEnum(id, props.borderCurves.endEnd);
      return;
    case ViewPropId::BorderEndStartCurve:
      writer.setEnum(id, props.borderCurves.endStart);
      return;
    case ViewPropId::BorderStartEndCurve:
      writer.setEnum(id, props.borderCurves.startEnd);
      return;
    case ViewPropId::BorderStartStartCurve:
      writer.setEnum(id, props.borderCurves.startStart);
      return;
    case ViewPropId::BorderStyle:
      writer.setEnum(id, props.borderStyles.all);
      return;
    case ViewPropId::BorderLeftStyle:
      writer.setEnum(id, props.borderStyles.left);
      return;
    case ViewPropId::BorderRightStyle:
      writer.setEnum(id, props.borderStyles.right);
      return;
    case ViewPropId::BorderTopStyle:
      writer.setEnum(id, props.borderStyles.top);
      return;
    case ViewPropId::BorderBottomStyle:
      writer.setEnum(id, props.borderStyles.bottom);
      return;
    case ViewPropId::BorderEndStyle:
      writer.setEnum(id, props.borderStyles.end);
      return;
    case ViewPropId::BorderStartStyle:
      writer.setEnum(id, props.borderStyles.start);
      return;
    case ViewPropId::BorderBlockStyle:
      writer.setEnum(id, props.borderStyles.block);
      return;
    case ViewPropId::BorderBlockEndStyle:
      writer.setEnum(id, props.borderStyles.blockEnd);
      return;
    case ViewPropId::BorderBlockStartStyle:
      writer.setEnum(id, props.borderStyles.blockStart);
      return;
    case ViewPropId::BorderLeftWidth:
      writeYogaValue(writer, id, props.yogaStyle.border(yoga::Edge::Left));
      return;
    case ViewPropId::BorderTopWidth:
      writeYogaValue(writer, id, props.yogaStyle.border(yoga::Edge::Top));
      return;
    case ViewPropId::BorderRightWidth:
      writeYogaValue(writer, id, props.yogaStyle.border(yoga::Edge::Right));
      return;
    case ViewPropId::BorderBottomWidth:
      writeYogaValue(writer, id, props.yogaStyle.border(yoga::Edge::Bottom));
      return;
    case ViewPropId::BorderStartWidth:
      writeYogaValue(writer, id, props.yogaStyle.border(yoga::Edge::Start));
      return;
    case ViewPropId::BorderEndWidth:
      writeYogaValue(writer, id, props.yogaStyle.border(yoga::Edge::End));
      return;
    case ViewPropId::BorderHorizontalWidth:
      writeYogaValue(
          writer, id, props.yogaStyle.border(yoga::Edge::Horizontal));
      return;
    case ViewPropId::BorderVerticalWidth:
      writeYogaValue(writer, id, props.yogaStyle.border(yoga::Edge::Vertical));
      return;
    case ViewPropId::BorderWidth:
      writeYogaValue(writer, id, props.yogaStyle.border(yoga::Edge::All));
      return;
    case ViewPropId::MarginLeft:
      writeYogaValue(writer, id, props.yogaStyle.margin(yoga::Edge::Left));
      return;
    case ViewPropId::MarginTop:
      writeYogaValue(writer, id, props.yogaStyle.margin(yoga::Edge::Top));
      return;
    case ViewPropId::MarginRight:
      writeYogaValue(writer, id, props.yogaStyle.margin(yoga::Edge::Right));
      return;
    case ViewPropId::MarginBottom:
      writeYogaValue(writer, id, props.yogaStyle.margin(yoga::Edge::Bottom));
      return;
    case ViewPropId::MarginStart:
      writeYogaValue(writer, id, props.yogaStyle.margin(yoga::Edge::Start));
      return;
    case ViewPropId::MarginEnd:
      writeYogaValue(writer, id, props.yogaStyle.margin(yoga::Edge::End));
      return;
    case ViewPropId::MarginHorizontal:
      writeYogaValue(
          writer, id, props.yogaStyle.margin(yoga::Edge::Horizontal));
      return;
    case ViewPropId::MarginVertical:
      writeYogaValue(writer, id, props.yogaStyle.margin(yoga::Edge::Vertical));
      return;
    case ViewPropId::Margin:
      writeYogaValue(writer, id, props.yogaStyle.margin(yoga::Edge::All));
      return;
    case ViewPropId::PaddingLeft:
      writeYogaValue(writer, id, props.yogaStyle.padding(yoga::Edge::Left));
      return;
    case ViewPropId::PaddingTop:
      writeYogaValue(writer, id, props.yogaStyle.padding(yoga::Edge::Top));
      return;
    case ViewPropId::PaddingRight:
      writeYogaValue(writer, id, props.yogaStyle.padding(yoga::Edge::Right));
      return;
    case ViewPropId::PaddingBottom:
      writeYogaValue(writer, id, props.yogaStyle.padding(yoga::Edge::Bottom));
      return;
    case ViewPropId::PaddingStart:
      writeYogaValue(writer, id, props.yogaStyle.padding(yoga::Edge::Start));
      return;
    case ViewPropId::PaddingEnd:
      writeYogaValue(writer, id, props.yogaStyle.padding(yoga::Edge::End));
      return;
    case ViewPropId::PaddingHorizontal:
      writeYogaValue(
          writer, id, props.yogaStyle.padding(yoga::Edge::Horizontal));
      return;
    case ViewPropId::PaddingVertical:
      writeYogaValue(writer, id, props.yogaStyle.padding(yoga::Edge::Vertical));
      return;
    case ViewPropId::Padding:
      writeYogaValue(writer, id, props.yogaStyle.padding(yoga::Edge::All));
      return;
    case ViewPropId::Left:
      writeYogaValue(writer, id, props.yogaStyle.position(yoga::Edge::Left));
      return;
    case ViewPropId::Top:
      writeYogaValue(writer, id, props.yogaStyle.position(yoga::Edge::Top));
      return;
    case ViewPropId::Right:
      writeYogaValue(writer, id, props.yogaStyle.position(yoga::Edge::Right));
      return;
    case ViewPropId::Bottom:
      writeYogaValue(writer, id, props.yogaStyle.position(yoga::Edge::Bottom));
      return;
    case ViewPropId::Start:
      writeYogaValue(writer, id, props.yogaStyle.position(yoga::Edge::Start));
      return;
    case ViewPropId::End:
      writeYogaValue(writer, id, props.yogaStyle.position(yoga::Edge::End));
      return;
    case ViewPropId::InsetInline:
      writeYogaValue(
          writer, id, props.yogaStyle.position(yoga::Edge::Horizontal));
      return;
    case ViewPropId::InsetBlock:
      writeYogaValue(
          writer, id, props.yogaStyle.position(yoga::Edge::Vertical));
      return;
    case ViewPropId::Inset:
      writeYogaValue(writer, id, props.yogaStyle.position(yoga::Edge::All));
      return;
    case ViewPropId::BorderHorizontalColor:
      writeColor(writer, id, props.borderColors.horizontal);
      return;
    case ViewPropId::BorderVerticalColor:
      writeColor(writer, id, props.borderColors.vertical);
      return;
    case ViewPropId::BorderHorizontalStyle:
      writer.setEnum(id, props.borderStyles.horizontal);
      return;
    case ViewPropId::BorderVerticalStyle:
      writer.setEnum(id, props.borderStyles.vertical);
      return;
    default:
      react_native_assert(false);
  }
}

template <typename T>
T readValue(const int32_t* record) {
  if constexpr (std::is_enum_v<T>) {
    return static_cast<T>(record[1]);
  }
  T value{};
  ContextContainer context;
  fromRawValue(
      PropsParserContext{0, context},
      RawValue(decodeBinaryProp(
          record,
          0,
          viewPropName(record[0] >> 8),
          static_cast<int32_t>(ViewPropId::Transform))),
      value);
  return value;
}
template <>
SharedColor readValue<SharedColor>(const int32_t* record) {
  return (record[0] & 0xff) == 0 ? SharedColor{}
                                 : SharedColor{Color{record[1]}};
}
template <>
Float readValue<Float>(const int32_t* record) {
  return static_cast<BinaryPropTag>(record[0] & 0xff) == BinaryPropTag::Null
      ? 0
      : static_cast<Float>(
            decodeBinaryProp(
                record, 0, {}, static_cast<int32_t>(ViewPropId::Transform))
                .asDouble());
}
template <>
yoga::FloatOptional readValue<yoga::FloatOptional>(const int32_t* record) {
  return (record[0] & 0xff) == 0
      ? yoga::FloatOptional{}
      : yoga::FloatOptional{readValue<Float>(record)};
}
ValueUnit readValueUnit(const int32_t* token) {
  if ((token[0] & 0xff) == static_cast<int32_t>(BinaryPropTag::Percent)) {
    return {std::bit_cast<float>(token[1]), UnitType::Percent};
  }
  return {readValue<Float>(token), UnitType::Point};
}
// The operations parseProcessedTransform makes of the objects
// updateTransformProps sends.
template <>
Transform readValue<Transform>(const int32_t* record) {
  Transform result;
  ValueUnit zero{0, UnitType::Point};
  ValueUnit one{1, UnitType::Point};
  auto end = binaryTokenSize(record, 0);
  for (size_t i = 3; i < end;) {
    auto id = static_cast<TransformOperationId>(record[i + 1]);
    const auto* token = record + i + 2;
    i += 2 + binaryTokenSize(token, 0);
    if (id == TransformOperationId::Matrix) {
      for (size_t k = 0, element = 3; k < result.matrix.size();
           k++, element += binaryTokenSize(token, element)) {
        result.matrix[k] = readValue<Float>(token + element);
      }
      result.operations.push_back(
          {TransformOperationType::Arbitrary, zero, zero, zero});
      continue;
    }
    auto value = readValueUnit(token);
    switch (id) {
      case TransformOperationId::TranslateX:
        result.operations.push_back(
            {TransformOperationType::Translate, value, zero, zero});
        break;
      case TransformOperationId::TranslateY:
        result.operations.push_back(
            {TransformOperationType::Translate, zero, value, zero});
        break;
      case TransformOperationId::TranslateZ:
        result.operations.push_back(
            {TransformOperationType::Translate, zero, zero, value});
        break;
      case TransformOperationId::ScaleX:
        result.operations.push_back(
            {TransformOperationType::Scale, value, one, one});
        break;
      case TransformOperationId::ScaleY:
        result.operations.push_back(
            {TransformOperationType::Scale, one, value, one});
        break;
      case TransformOperationId::ScaleZ:
        result.operations.push_back(
            {TransformOperationType::Scale, one, one, value});
        break;
      case TransformOperationId::RotateX:
        result.operations.push_back(
            {TransformOperationType::Rotate, value, zero, zero});
        break;
      case TransformOperationId::RotateY:
        result.operations.push_back(
            {TransformOperationType::Rotate, zero, value, zero});
        break;
      case TransformOperationId::RotateZ:
        result.operations.push_back(
            {TransformOperationType::Rotate, zero, zero, value});
        break;
      case TransformOperationId::SkewX:
        result.operations.push_back(
            {TransformOperationType::Skew, value, zero, zero});
        break;
      case TransformOperationId::SkewY:
        result.operations.push_back(
            {TransformOperationType::Skew, zero, value, zero});
        break;
      case TransformOperationId::SkewZ:
        result.operations.push_back(
            {TransformOperationType::Skew, zero, zero, value});
        break;
      case TransformOperationId::Scale:
        result.operations.push_back(
            {TransformOperationType::Scale, value, value, value});
        break;
      case TransformOperationId::Perspective:
        result.operations.push_back(
            {TransformOperationType::Perspective, value, zero, zero});
        break;
      case TransformOperationId::Matrix:
        break;
    }
  }
  return result;
}
template <typename T>
T readLength(const int32_t* record) {
  switch (static_cast<BinaryPropTag>(record[0] & 0xff)) {
    case BinaryPropTag::Null:
      return T::undefined();
    case BinaryPropTag::Percent:
      return T::percent(std::bit_cast<float>(record[1]));
    case BinaryPropTag::Float:
      return T::points(std::bit_cast<float>(record[1]));
    default:
      return T::points(readValue<Float>(record));
  }
}
template <>
yoga::StyleLength readValue<yoga::StyleLength>(const int32_t* record) {
  if ((record[0] & 0xff) == static_cast<int32_t>(BinaryPropTag::Int)) {
    return yoga::StyleLength::ofAuto();
  }
  return readLength<yoga::StyleLength>(record);
}
template <>
yoga::Style::SizeLength readValue<yoga::Style::SizeLength>(
    const int32_t* record) {
  if ((record[0] & 0xff) == static_cast<int32_t>(BinaryPropTag::Int)) {
    switch (static_cast<YogaKeyword>(record[1])) {
      case YogaKeyword::Auto:
        return yoga::Style::SizeLength::ofAuto();
      case YogaKeyword::MaxContent:
        return yoga::Style::SizeLength::ofMaxContent();
      case YogaKeyword::FitContent:
        return yoga::Style::SizeLength::ofFitContent();
      case YogaKeyword::Stretch:
        return yoga::Style::SizeLength::ofStretch();
    }
  }
  if ((record[0] & 0xff) == static_cast<int32_t>(BinaryPropTag::Array)) {
    return yoga::Style::SizeLength::stretch(std::bit_cast<float>(record[4]));
  }
  if ((record[0] & 0xff) == 0) {
    return yoga::Style::SizeLength::undefined();
  }
  if ((record[0] & 0xff) == static_cast<int32_t>(BinaryPropTag::Percent)) {
    return yoga::Style::SizeLength::percent(std::bit_cast<float>(record[1]));
  }
  return yoga::Style::SizeLength::points(readValue<Float>(record));
}
template <>
std::optional<ValueUnit> readValue<std::optional<ValueUnit>>(
    const int32_t* record) {
  if ((record[0] & 0xff) == static_cast<int32_t>(BinaryPropTag::Percent)) {
    return ValueUnit{std::bit_cast<float>(record[1]), UnitType::Percent};
  }
  if ((record[0] & 0xff) == static_cast<int32_t>(BinaryPropTag::Int) &&
      record[1] == -1) {
    return std::nullopt;
  }
  return ValueUnit{readValue<Float>(record), UnitType::Point};
}

template <typename T>
std::optional<T> readOptional(const int32_t* record) {
  return (record[0] & 0xff) == 0 ? std::nullopt
                                 : std::optional<T>{readValue<T>(record)};
}

bool isColorObject(std::string_view name, bool isObject) {
  return isObject && name.ends_with("Color");
}

void writeAnimatedProp(
    BinaryPropsWriter& writer,
    ViewPropId id,
    const std::string& name,
    const RawValue& value) {
  if (!value.hasValue()) {
    writer.set(id, nullptr);
    return;
  }
  thread_local BaseViewProps props;
  static const ContextContainer context;
  PropsParserContext parserContext{0, context};
  auto hash = RAW_PROPS_KEY_HASH(name);
  // A value that fails to parse must leave the default, as in fresh props.
  props.setProp(parserContext, hash, name.c_str(), RawValue{});
  props.setProp(parserContext, hash, name.c_str(), value);
  writeViewProp(writer, id, props);
}
} // namespace

bool useBinaryAnimatedProps() {
  return ReactNativeFeatureFlags::enableBinaryPropsAndroid() &&
      ReactNativeFeatureFlags::enablePropsUpdateReconciliationAndroid();
}

bool supportsBinaryAnimatedProps(const Props& props) {
  return dynamic_cast<const BaseViewProps*>(&props) != nullptr &&
      std::string_view(props.getDiffPropsImplementationTarget()) != "TextInput";
}

const std::unordered_map<std::string_view, ViewPropId>&
binaryAnimatedPropIds() {
  static const auto ids = [] {
    std::unordered_map<std::string_view, ViewPropId> result;
    result.emplace("opacity", ViewPropId::Opacity);
    result.emplace("transform", ViewPropId::Transform);
    result.emplace("transformOrigin", ViewPropId::TransformOrigin);
    result.emplace("backgroundColor", ViewPropId::BackgroundColor);
    result.emplace("shadowColor", ViewPropId::ShadowColor);
    result.emplace("shadowOffset", ViewPropId::ShadowOffset);
    result.emplace("shadowOpacity", ViewPropId::ShadowOpacity);
    result.emplace("shadowRadius", ViewPropId::ShadowRadius);
    result.emplace("filter", ViewPropId::Filter);
    result.emplace("outlineColor", ViewPropId::OutlineColor);
    result.emplace("outlineOffset", ViewPropId::OutlineOffset);
    result.emplace("outlineStyle", ViewPropId::OutlineStyle);
    result.emplace("outlineWidth", ViewPropId::OutlineWidth);
    result.emplace("zIndex", ViewPropId::ZIndex);
    result.emplace("pointerEvents", ViewPropId::PointerEvents);
    result.emplace("isolation", ViewPropId::Isolation);
    result.emplace("cursor", ViewPropId::Cursor);
    result.emplace("boxShadow", ViewPropId::BoxShadow);
    result.emplace("mixBlendMode", ViewPropId::MixBlendMode);
    result.emplace("backfaceVisibility", ViewPropId::BackfaceVisibility);
    result.emplace("width", ViewPropId::Width);
    result.emplace("height", ViewPropId::Height);
    result.emplace("flex", ViewPropId::Flex);
    result.emplace("alignContent", ViewPropId::AlignContent);
    result.emplace("alignItems", ViewPropId::AlignItems);
    result.emplace("alignSelf", ViewPropId::AlignSelf);
    result.emplace("aspectRatio", ViewPropId::AspectRatio);
    result.emplace("boxSizing", ViewPropId::BoxSizing);
    result.emplace("display", ViewPropId::Display);
    result.emplace("flexBasis", ViewPropId::FlexBasis);
    result.emplace("flexDirection", ViewPropId::FlexDirection);
    result.emplace("rowGap", ViewPropId::RowGap);
    result.emplace("columnGap", ViewPropId::ColumnGap);
    result.emplace("flexGrow", ViewPropId::FlexGrow);
    result.emplace("flexShrink", ViewPropId::FlexShrink);
    result.emplace("flexWrap", ViewPropId::FlexWrap);
    result.emplace("justifyContent", ViewPropId::JustifyContent);
    result.emplace("maxHeight", ViewPropId::MaxHeight);
    result.emplace("maxWidth", ViewPropId::MaxWidth);
    result.emplace("minHeight", ViewPropId::MinHeight);
    result.emplace("minWidth", ViewPropId::MinWidth);
    result.emplace("overflow", ViewPropId::StyleOverflow);
    result.emplace("position", ViewPropId::PositionType);
    result.emplace("direction", ViewPropId::Direction);
    result.emplace("borderRadius", ViewPropId::BorderRadius);
    result.emplace("borderTopLeftRadius", ViewPropId::BorderTopLeftRadius);
    result.emplace("borderTopRightRadius", ViewPropId::BorderTopRightRadius);
    result.emplace(
        "borderBottomRightRadius", ViewPropId::BorderBottomRightRadius);
    result.emplace(
        "borderBottomLeftRadius", ViewPropId::BorderBottomLeftRadius);
    result.emplace("borderTopStartRadius", ViewPropId::BorderTopStartRadius);
    result.emplace("borderTopEndRadius", ViewPropId::BorderTopEndRadius);
    result.emplace(
        "borderBottomStartRadius", ViewPropId::BorderBottomStartRadius);
    result.emplace("borderBottomEndRadius", ViewPropId::BorderBottomEndRadius);
    result.emplace("borderEndEndRadius", ViewPropId::BorderEndEndRadius);
    result.emplace("borderEndStartRadius", ViewPropId::BorderEndStartRadius);
    result.emplace("borderStartEndRadius", ViewPropId::BorderStartEndRadius);
    result.emplace(
        "borderStartStartRadius", ViewPropId::BorderStartStartRadius);
    result.emplace("borderColor", ViewPropId::BorderColor);
    result.emplace("borderLeftColor", ViewPropId::BorderLeftColor);
    result.emplace("borderRightColor", ViewPropId::BorderRightColor);
    result.emplace("borderTopColor", ViewPropId::BorderTopColor);
    result.emplace("borderBottomColor", ViewPropId::BorderBottomColor);
    result.emplace("borderEndColor", ViewPropId::BorderEndColor);
    result.emplace("borderStartColor", ViewPropId::BorderStartColor);
    result.emplace("borderBlockColor", ViewPropId::BorderBlockColor);
    result.emplace("borderBlockEndColor", ViewPropId::BorderBlockEndColor);
    result.emplace("borderBlockStartColor", ViewPropId::BorderBlockStartColor);
    result.emplace("borderCurve", ViewPropId::BorderCurve);
    result.emplace("borderTopLeftCurve", ViewPropId::BorderTopLeftCurve);
    result.emplace("borderTopRightCurve", ViewPropId::BorderTopRightCurve);
    result.emplace(
        "borderBottomRightCurve", ViewPropId::BorderBottomRightCurve);
    result.emplace("borderBottomLeftCurve", ViewPropId::BorderBottomLeftCurve);
    result.emplace("borderTopStartCurve", ViewPropId::BorderTopStartCurve);
    result.emplace("borderTopEndCurve", ViewPropId::BorderTopEndCurve);
    result.emplace(
        "borderBottomStartCurve", ViewPropId::BorderBottomStartCurve);
    result.emplace("borderBottomEndCurve", ViewPropId::BorderBottomEndCurve);
    result.emplace("borderEndEndCurve", ViewPropId::BorderEndEndCurve);
    result.emplace("borderEndStartCurve", ViewPropId::BorderEndStartCurve);
    result.emplace("borderStartEndCurve", ViewPropId::BorderStartEndCurve);
    result.emplace("borderStartStartCurve", ViewPropId::BorderStartStartCurve);
    result.emplace("borderStyle", ViewPropId::BorderStyle);
    result.emplace("borderLeftStyle", ViewPropId::BorderLeftStyle);
    result.emplace("borderRightStyle", ViewPropId::BorderRightStyle);
    result.emplace("borderTopStyle", ViewPropId::BorderTopStyle);
    result.emplace("borderBottomStyle", ViewPropId::BorderBottomStyle);
    result.emplace("borderEndStyle", ViewPropId::BorderEndStyle);
    result.emplace("borderStartStyle", ViewPropId::BorderStartStyle);
    result.emplace("borderBlockStyle", ViewPropId::BorderBlockStyle);
    result.emplace("borderBlockEndStyle", ViewPropId::BorderBlockEndStyle);
    result.emplace("borderBlockStartStyle", ViewPropId::BorderBlockStartStyle);
    result.emplace("borderLeftWidth", ViewPropId::BorderLeftWidth);
    result.emplace("borderTopWidth", ViewPropId::BorderTopWidth);
    result.emplace("borderRightWidth", ViewPropId::BorderRightWidth);
    result.emplace("borderBottomWidth", ViewPropId::BorderBottomWidth);
    result.emplace("borderStartWidth", ViewPropId::BorderStartWidth);
    result.emplace("borderEndWidth", ViewPropId::BorderEndWidth);
    result.emplace("borderHorizontalWidth", ViewPropId::BorderHorizontalWidth);
    result.emplace("borderVerticalWidth", ViewPropId::BorderVerticalWidth);
    result.emplace("borderWidth", ViewPropId::BorderWidth);
    result.emplace("marginLeft", ViewPropId::MarginLeft);
    result.emplace("marginTop", ViewPropId::MarginTop);
    result.emplace("marginRight", ViewPropId::MarginRight);
    result.emplace("marginBottom", ViewPropId::MarginBottom);
    result.emplace("marginStart", ViewPropId::MarginStart);
    result.emplace("marginEnd", ViewPropId::MarginEnd);
    result.emplace("marginHorizontal", ViewPropId::MarginHorizontal);
    result.emplace("marginVertical", ViewPropId::MarginVertical);
    result.emplace("margin", ViewPropId::Margin);
    result.emplace("paddingLeft", ViewPropId::PaddingLeft);
    result.emplace("paddingTop", ViewPropId::PaddingTop);
    result.emplace("paddingRight", ViewPropId::PaddingRight);
    result.emplace("paddingBottom", ViewPropId::PaddingBottom);
    result.emplace("paddingStart", ViewPropId::PaddingStart);
    result.emplace("paddingEnd", ViewPropId::PaddingEnd);
    result.emplace("paddingHorizontal", ViewPropId::PaddingHorizontal);
    result.emplace("paddingVertical", ViewPropId::PaddingVertical);
    result.emplace("padding", ViewPropId::Padding);
    result.emplace("left", ViewPropId::Left);
    result.emplace("top", ViewPropId::Top);
    result.emplace("right", ViewPropId::Right);
    result.emplace("bottom", ViewPropId::Bottom);
    result.emplace("start", ViewPropId::Start);
    result.emplace("end", ViewPropId::End);
    result.emplace("insetInline", ViewPropId::InsetInline);
    result.emplace("insetBlock", ViewPropId::InsetBlock);
    result.emplace("inset", ViewPropId::Inset);
    result.emplace("borderHorizontalColor", ViewPropId::BorderHorizontalColor);
    result.emplace("borderVerticalColor", ViewPropId::BorderVerticalColor);
    result.emplace("borderHorizontalStyle", ViewPropId::BorderHorizontalStyle);
    result.emplace("borderVerticalStyle", ViewPropId::BorderVerticalStyle);
    return result;
  }();
  return ids;
}

bool encodeBinaryAnimatedProps(
    std::vector<int32_t>& records,
    const folly::dynamic& values) {
  const auto& ids = binaryAnimatedPropIds();
  for (const auto& [name, value] : values.items()) {
    if (!ids.contains(name.getString()) ||
        isColorObject(name.getString(), value.isObject()) ||
        hasPlatformColor(value)) {
      return false;
    }
  }
  BinaryPropsWriter writer{records};
  for (const auto& [name, value] : values.items()) {
    writeAnimatedProp(
        writer, ids.at(name.getString()), name.getString(), RawValue(value));
  }
  return true;
}

bool encodeBinaryAnimatedProps(
    std::vector<int32_t>& records,
    jsi::Runtime& runtime,
    const jsi::Object& values) {
  const auto& ids = binaryAnimatedPropIds();
  auto names = values.getPropertyNames(runtime);
  auto count = names.size(runtime);
  std::vector<std::tuple<ViewPropId, std::string, jsi::Value>> props;
  props.reserve(count);
  for (size_t i = 0; i < count; i++) {
    auto name = names.getValueAtIndex(runtime, i).getString(runtime);
    auto value = values.getProperty(runtime, name);
    if (value.isUndefined()) {
      continue;
    }
    auto nameString = name.utf8(runtime);
    auto id = ids.find(nameString);
    if (id == ids.end() || isColorObject(nameString, value.isObject()) ||
        hasPlatformColorOrFunction(runtime, value)) {
      return false;
    }
    props.emplace_back(id->second, std::move(nameString), std::move(value));
  }
  BinaryPropsWriter writer{records};
  for (auto& [id, name, value] : props) {
    writeAnimatedProp(writer, id, name, RawValue(runtime, std::move(value)));
  }
  return true;
}

void applyBinaryAnimatedProps(
    BaseViewProps& props,
    const std::vector<int32_t>& records) {
  for (size_t i = 0; i < records.size();
       i += binaryTokenSize(records.data(), i)) {
    const auto* record = records.data() + i;
    std::vector<int32_t> reset;
    if ((record[0] & 0xff) == static_cast<int32_t>(BinaryPropTag::Null)) {
      BinaryPropsWriter writer{reset};
      writeViewProp(
          writer, static_cast<ViewPropId>(record[0] >> 8), BaseViewProps{});
      record = reset.data();
    }
    switch (static_cast<ViewPropId>(record[0] >> 8)) {
      case ViewPropId::Opacity:
        props.opacity = readValue<Float>(record);
        break;
      case ViewPropId::Transform:
        props.transform = readValue<Transform>(record);
        break;
      case ViewPropId::TransformOrigin:
        props.transformOrigin = readValue<TransformOrigin>(record);
        break;
      case ViewPropId::BackgroundColor:
        props.backgroundColor = readValue<SharedColor>(record);
        break;
      case ViewPropId::ShadowColor:
        props.shadowColor = readValue<SharedColor>(record);
        break;
      case ViewPropId::ShadowOffset:
        props.shadowOffset = readValue<Size>(record);
        break;
      case ViewPropId::ShadowOpacity:
        props.shadowOpacity = readValue<Float>(record);
        break;
      case ViewPropId::ShadowRadius:
        props.shadowRadius = readValue<Float>(record);
        break;
      case ViewPropId::Filter:
        props.filter = readValue<std::vector<FilterFunction>>(record);
        break;
      case ViewPropId::OutlineColor:
        props.outlineColor = readValue<SharedColor>(record);
        break;
      case ViewPropId::OutlineOffset:
        props.outlineOffset = readValue<Float>(record);
        break;
      case ViewPropId::OutlineStyle:
        props.outlineStyle = readValue<OutlineStyle>(record);
        break;
      case ViewPropId::OutlineWidth:
        props.outlineWidth = readValue<Float>(record);
        break;
      case ViewPropId::ZIndex:
        props.zIndex = readOptional<int>(record);
        break;
      case ViewPropId::PointerEvents:
        props.pointerEvents = readValue<PointerEventsMode>(record);
        break;
      case ViewPropId::Isolation:
        props.isolation = readValue<Isolation>(record);
        break;
      case ViewPropId::Cursor:
        props.cursor = readValue<Cursor>(record);
        break;
      case ViewPropId::BoxShadow:
        props.boxShadow = readValue<std::vector<BoxShadow>>(record);
        break;
      case ViewPropId::MixBlendMode:
        props.mixBlendMode = readValue<BlendMode>(record);
        break;
      case ViewPropId::BackfaceVisibility:
        props.backfaceVisibility = readValue<BackfaceVisibility>(record);
        break;
      case ViewPropId::Width:
        props.yogaStyle.setDimension(
            yoga::Dimension::Width, readValue<yoga::Style::SizeLength>(record));
        break;
      case ViewPropId::Height:
        props.yogaStyle.setDimension(
            yoga::Dimension::Height,
            readValue<yoga::Style::SizeLength>(record));
        break;
      case ViewPropId::Flex:
        props.yogaStyle.setFlex(readValue<yoga::FloatOptional>(record));
        break;
      case ViewPropId::AlignContent:
        props.yogaStyle.setAlignContent(readValue<yoga::Align>(record));
        break;
      case ViewPropId::AlignItems:
        props.yogaStyle.setAlignItems(readValue<yoga::Align>(record));
        break;
      case ViewPropId::AlignSelf:
        props.yogaStyle.setAlignSelf(readValue<yoga::Align>(record));
        break;
      case ViewPropId::AspectRatio:
        props.yogaStyle.setAspectRatio(readValue<yoga::FloatOptional>(record));
        break;
      case ViewPropId::BoxSizing:
        props.yogaStyle.setBoxSizing(readValue<yoga::BoxSizing>(record));
        break;
      case ViewPropId::Display:
        props.yogaStyle.setDisplay(readValue<yoga::Display>(record));
        break;
      case ViewPropId::FlexBasis:
        props.yogaStyle.setFlexBasis(
            readValue<yoga::Style::SizeLength>(record));
        break;
      case ViewPropId::FlexDirection:
        props.yogaStyle.setFlexDirection(
            readValue<yoga::FlexDirection>(record));
        break;
      case ViewPropId::RowGap:
        props.yogaStyle.setGap(
            yoga::Gutter::Row, readValue<yoga::Style::Length>(record));
        break;
      case ViewPropId::ColumnGap:
        props.yogaStyle.setGap(
            yoga::Gutter::Column, readValue<yoga::Style::Length>(record));
        break;
      case ViewPropId::FlexGrow:
        props.yogaStyle.setFlexGrow(readValue<yoga::FloatOptional>(record));
        break;
      case ViewPropId::FlexShrink:
        props.yogaStyle.setFlexShrink(readValue<yoga::FloatOptional>(record));
        break;
      case ViewPropId::FlexWrap:
        props.yogaStyle.setFlexWrap(readValue<yoga::Wrap>(record));
        break;
      case ViewPropId::JustifyContent:
        props.yogaStyle.setJustifyContent(readValue<yoga::Justify>(record));
        break;
      case ViewPropId::MaxHeight:
        props.yogaStyle.setMaxDimension(
            yoga::Dimension::Height,
            readValue<yoga::Style::SizeLength>(record));
        break;
      case ViewPropId::MaxWidth:
        props.yogaStyle.setMaxDimension(
            yoga::Dimension::Width, readValue<yoga::Style::SizeLength>(record));
        break;
      case ViewPropId::MinHeight:
        props.yogaStyle.setMinDimension(
            yoga::Dimension::Height,
            readValue<yoga::Style::SizeLength>(record));
        break;
      case ViewPropId::MinWidth:
        props.yogaStyle.setMinDimension(
            yoga::Dimension::Width, readValue<yoga::Style::SizeLength>(record));
        break;
      case ViewPropId::StyleOverflow:
        props.yogaStyle.setOverflow(readValue<yoga::Overflow>(record));
        break;
      case ViewPropId::PositionType:
        props.yogaStyle.setPositionType(readValue<yoga::PositionType>(record));
        break;
      case ViewPropId::Direction:
        props.yogaStyle.setDirection(readValue<yoga::Direction>(record));
        break;
      case ViewPropId::BorderRadius:
        props.borderRadii.all = readValue<std::optional<ValueUnit>>(record);
        break;
      case ViewPropId::BorderTopLeftRadius:
        props.borderRadii.topLeft = readValue<std::optional<ValueUnit>>(record);
        break;
      case ViewPropId::BorderTopRightRadius:
        props.borderRadii.topRight =
            readValue<std::optional<ValueUnit>>(record);
        break;
      case ViewPropId::BorderBottomRightRadius:
        props.borderRadii.bottomRight =
            readValue<std::optional<ValueUnit>>(record);
        break;
      case ViewPropId::BorderBottomLeftRadius:
        props.borderRadii.bottomLeft =
            readValue<std::optional<ValueUnit>>(record);
        break;
      case ViewPropId::BorderTopStartRadius:
        props.borderRadii.topStart =
            readValue<std::optional<ValueUnit>>(record);
        break;
      case ViewPropId::BorderTopEndRadius:
        props.borderRadii.topEnd = readValue<std::optional<ValueUnit>>(record);
        break;
      case ViewPropId::BorderBottomStartRadius:
        props.borderRadii.bottomStart =
            readValue<std::optional<ValueUnit>>(record);
        break;
      case ViewPropId::BorderBottomEndRadius:
        props.borderRadii.bottomEnd =
            readValue<std::optional<ValueUnit>>(record);
        break;
      case ViewPropId::BorderEndEndRadius:
        props.borderRadii.endEnd = readValue<std::optional<ValueUnit>>(record);
        break;
      case ViewPropId::BorderEndStartRadius:
        props.borderRadii.endStart =
            readValue<std::optional<ValueUnit>>(record);
        break;
      case ViewPropId::BorderStartEndRadius:
        props.borderRadii.startEnd =
            readValue<std::optional<ValueUnit>>(record);
        break;
      case ViewPropId::BorderStartStartRadius:
        props.borderRadii.startStart =
            readValue<std::optional<ValueUnit>>(record);
        break;
      case ViewPropId::BorderColor:
        props.borderColors.all = readOptional<SharedColor>(record);
        break;
      case ViewPropId::BorderLeftColor:
        props.borderColors.left = readOptional<SharedColor>(record);
        break;
      case ViewPropId::BorderRightColor:
        props.borderColors.right = readOptional<SharedColor>(record);
        break;
      case ViewPropId::BorderTopColor:
        props.borderColors.top = readOptional<SharedColor>(record);
        break;
      case ViewPropId::BorderBottomColor:
        props.borderColors.bottom = readOptional<SharedColor>(record);
        break;
      case ViewPropId::BorderEndColor:
        props.borderColors.end = readOptional<SharedColor>(record);
        break;
      case ViewPropId::BorderStartColor:
        props.borderColors.start = readOptional<SharedColor>(record);
        break;
      case ViewPropId::BorderBlockColor:
        props.borderColors.block = readOptional<SharedColor>(record);
        break;
      case ViewPropId::BorderBlockEndColor:
        props.borderColors.blockEnd = readOptional<SharedColor>(record);
        break;
      case ViewPropId::BorderBlockStartColor:
        props.borderColors.blockStart = readOptional<SharedColor>(record);
        break;
      case ViewPropId::BorderCurve:
        props.borderCurves.all = readOptional<BorderCurve>(record);
        break;
      case ViewPropId::BorderTopLeftCurve:
        props.borderCurves.topLeft = readOptional<BorderCurve>(record);
        break;
      case ViewPropId::BorderTopRightCurve:
        props.borderCurves.topRight = readOptional<BorderCurve>(record);
        break;
      case ViewPropId::BorderBottomRightCurve:
        props.borderCurves.bottomRight = readOptional<BorderCurve>(record);
        break;
      case ViewPropId::BorderBottomLeftCurve:
        props.borderCurves.bottomLeft = readOptional<BorderCurve>(record);
        break;
      case ViewPropId::BorderTopStartCurve:
        props.borderCurves.topStart = readOptional<BorderCurve>(record);
        break;
      case ViewPropId::BorderTopEndCurve:
        props.borderCurves.topEnd = readOptional<BorderCurve>(record);
        break;
      case ViewPropId::BorderBottomStartCurve:
        props.borderCurves.bottomStart = readOptional<BorderCurve>(record);
        break;
      case ViewPropId::BorderBottomEndCurve:
        props.borderCurves.bottomEnd = readOptional<BorderCurve>(record);
        break;
      case ViewPropId::BorderEndEndCurve:
        props.borderCurves.endEnd = readOptional<BorderCurve>(record);
        break;
      case ViewPropId::BorderEndStartCurve:
        props.borderCurves.endStart = readOptional<BorderCurve>(record);
        break;
      case ViewPropId::BorderStartEndCurve:
        props.borderCurves.startEnd = readOptional<BorderCurve>(record);
        break;
      case ViewPropId::BorderStartStartCurve:
        props.borderCurves.startStart = readOptional<BorderCurve>(record);
        break;
      case ViewPropId::BorderStyle:
        props.borderStyles.all = readOptional<BorderStyle>(record);
        break;
      case ViewPropId::BorderLeftStyle:
        props.borderStyles.left = readOptional<BorderStyle>(record);
        break;
      case ViewPropId::BorderRightStyle:
        props.borderStyles.right = readOptional<BorderStyle>(record);
        break;
      case ViewPropId::BorderTopStyle:
        props.borderStyles.top = readOptional<BorderStyle>(record);
        break;
      case ViewPropId::BorderBottomStyle:
        props.borderStyles.bottom = readOptional<BorderStyle>(record);
        break;
      case ViewPropId::BorderEndStyle:
        props.borderStyles.end = readOptional<BorderStyle>(record);
        break;
      case ViewPropId::BorderStartStyle:
        props.borderStyles.start = readOptional<BorderStyle>(record);
        break;
      case ViewPropId::BorderBlockStyle:
        props.borderStyles.block = readOptional<BorderStyle>(record);
        break;
      case ViewPropId::BorderBlockEndStyle:
        props.borderStyles.blockEnd = readOptional<BorderStyle>(record);
        break;
      case ViewPropId::BorderBlockStartStyle:
        props.borderStyles.blockStart = readOptional<BorderStyle>(record);
        break;
      case ViewPropId::BorderLeftWidth:
        props.yogaStyle.setBorder(
            yoga::Edge::Left, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::BorderTopWidth:
        props.yogaStyle.setBorder(
            yoga::Edge::Top, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::BorderRightWidth:
        props.yogaStyle.setBorder(
            yoga::Edge::Right, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::BorderBottomWidth:
        props.yogaStyle.setBorder(
            yoga::Edge::Bottom, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::BorderStartWidth:
        props.yogaStyle.setBorder(
            yoga::Edge::Start, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::BorderEndWidth:
        props.yogaStyle.setBorder(
            yoga::Edge::End, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::BorderHorizontalWidth:
        props.yogaStyle.setBorder(
            yoga::Edge::Horizontal, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::BorderVerticalWidth:
        props.yogaStyle.setBorder(
            yoga::Edge::Vertical, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::BorderWidth:
        props.yogaStyle.setBorder(
            yoga::Edge::All, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::MarginLeft:
        props.yogaStyle.setMargin(
            yoga::Edge::Left, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::MarginTop:
        props.yogaStyle.setMargin(
            yoga::Edge::Top, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::MarginRight:
        props.yogaStyle.setMargin(
            yoga::Edge::Right, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::MarginBottom:
        props.yogaStyle.setMargin(
            yoga::Edge::Bottom, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::MarginStart:
        props.yogaStyle.setMargin(
            yoga::Edge::Start, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::MarginEnd:
        props.yogaStyle.setMargin(
            yoga::Edge::End, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::MarginHorizontal:
        props.yogaStyle.setMargin(
            yoga::Edge::Horizontal, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::MarginVertical:
        props.yogaStyle.setMargin(
            yoga::Edge::Vertical, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::Margin:
        props.yogaStyle.setMargin(
            yoga::Edge::All, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::PaddingLeft:
        props.yogaStyle.setPadding(
            yoga::Edge::Left, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::PaddingTop:
        props.yogaStyle.setPadding(
            yoga::Edge::Top, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::PaddingRight:
        props.yogaStyle.setPadding(
            yoga::Edge::Right, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::PaddingBottom:
        props.yogaStyle.setPadding(
            yoga::Edge::Bottom, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::PaddingStart:
        props.yogaStyle.setPadding(
            yoga::Edge::Start, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::PaddingEnd:
        props.yogaStyle.setPadding(
            yoga::Edge::End, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::PaddingHorizontal:
        props.yogaStyle.setPadding(
            yoga::Edge::Horizontal, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::PaddingVertical:
        props.yogaStyle.setPadding(
            yoga::Edge::Vertical, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::Padding:
        props.yogaStyle.setPadding(
            yoga::Edge::All, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::Left:
        props.yogaStyle.setPosition(
            yoga::Edge::Left, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::Top:
        props.yogaStyle.setPosition(
            yoga::Edge::Top, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::Right:
        props.yogaStyle.setPosition(
            yoga::Edge::Right, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::Bottom:
        props.yogaStyle.setPosition(
            yoga::Edge::Bottom, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::Start:
        props.yogaStyle.setPosition(
            yoga::Edge::Start, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::End:
        props.yogaStyle.setPosition(
            yoga::Edge::End, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::InsetInline:
        props.yogaStyle.setPosition(
            yoga::Edge::Horizontal, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::InsetBlock:
        props.yogaStyle.setPosition(
            yoga::Edge::Vertical, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::Inset:
        props.yogaStyle.setPosition(
            yoga::Edge::All, readValue<yoga::StyleLength>(record));
        break;
      case ViewPropId::BorderHorizontalColor:
        props.borderColors.horizontal = readOptional<SharedColor>(record);
        break;
      case ViewPropId::BorderVerticalColor:
        props.borderColors.vertical = readOptional<SharedColor>(record);
        break;
      case ViewPropId::BorderHorizontalStyle:
        props.borderStyles.horizontal = readOptional<BorderStyle>(record);
        break;
      case ViewPropId::BorderVerticalStyle:
        props.borderStyles.vertical = readOptional<BorderStyle>(record);
        break;
      default:
        react_native_assert(false);
    }
  }
}

void mergeBinaryAnimatedProps(
    std::vector<int32_t>& target,
    const std::vector<int32_t>& incoming) {
  if (incoming.empty()) {
    return;
  }
  std::unordered_map<int32_t, size_t> latest;
  auto combined = std::move(target);
  combined.insert(combined.end(), incoming.begin(), incoming.end());
  for (size_t i = 0; i < combined.size();
       i += binaryTokenSize(combined.data(), i)) {
    latest[combined[i] >> 8] = i;
  }
  target.clear();
  target.reserve(combined.size());
  for (size_t i = 0; i < combined.size();) {
    auto end = i + binaryTokenSize(combined.data(), i);
    if (latest.at(combined[i] >> 8) == i) {
      target.insert(target.end(), combined.begin() + i, combined.begin() + end);
    }
    i = end;
  }
}

void removeBinaryAnimatedProps(
    std::vector<int32_t>& records,
    const folly::dynamic& props) {
  std::vector<int32_t> kept;
  for (size_t i = 0; i < records.size();) {
    auto end = i + binaryTokenSize(records.data(), i);
    auto name = propName(static_cast<ViewPropId>(records[i] >> 8));
    if (!props.count(std::string(name))) {
      kept.insert(kept.end(), records.begin() + i, records.begin() + end);
    }
    i = end;
  }
  records = std::move(kept);
}

void removeRawAnimatedProps(
    folly::dynamic& props,
    const std::vector<int32_t>& records) {
  for (size_t i = 0; i < records.size();
       i += binaryTokenSize(records.data(), i)) {
    props.erase(
        std::string(propName(static_cast<ViewPropId>(records[i] >> 8))));
  }
}

bool isJavaAnimatedProp(int32_t id) {
  switch (static_cast<ViewPropId>(id)) {
    case ViewPropId::Opacity:
    case ViewPropId::Transform:
    case ViewPropId::TransformOrigin:
    case ViewPropId::BackgroundColor:
    case ViewPropId::ShadowColor:
    case ViewPropId::ShadowOpacity:
    case ViewPropId::ShadowRadius:
    case ViewPropId::Filter:
    case ViewPropId::OutlineColor:
    case ViewPropId::OutlineOffset:
    case ViewPropId::OutlineStyle:
    case ViewPropId::OutlineWidth:
    case ViewPropId::PointerEvents:
    case ViewPropId::BoxShadow:
    case ViewPropId::MixBlendMode:
    case ViewPropId::BackfaceVisibility:
    case ViewPropId::BorderRadius:
    case ViewPropId::BorderTopLeftRadius:
    case ViewPropId::BorderTopRightRadius:
    case ViewPropId::BorderBottomRightRadius:
    case ViewPropId::BorderBottomLeftRadius:
    case ViewPropId::BorderTopStartRadius:
    case ViewPropId::BorderTopEndRadius:
    case ViewPropId::BorderBottomStartRadius:
    case ViewPropId::BorderBottomEndRadius:
    case ViewPropId::BorderEndEndRadius:
    case ViewPropId::BorderEndStartRadius:
    case ViewPropId::BorderStartEndRadius:
    case ViewPropId::BorderStartStartRadius:
    case ViewPropId::BorderColor:
    case ViewPropId::BorderLeftColor:
    case ViewPropId::BorderRightColor:
    case ViewPropId::BorderTopColor:
    case ViewPropId::BorderBottomColor:
    case ViewPropId::BorderEndColor:
    case ViewPropId::BorderStartColor:
    case ViewPropId::BorderBlockColor:
    case ViewPropId::BorderBlockEndColor:
    case ViewPropId::BorderBlockStartColor:
    case ViewPropId::BorderStyle:
      return true;
    default:
      return false;
  }
}

folly::dynamic decodeBinaryAnimatedProps(const std::vector<int32_t>& records) {
  folly::dynamic result = folly::dynamic::object();
  for (size_t i = 0; i < records.size();
       i += binaryTokenSize(records.data(), i)) {
    auto id = records[i] >> 8;
    auto prop = viewPropName(id);
    auto name = prop.name;
    auto value = decodeBinaryProp(
        records.data(), i, prop, static_cast<int32_t>(ViewPropId::Transform));
    if (name.starts_with("border") && name.ends_with("Radius") &&
        (records[i] & 0xff) == static_cast<int32_t>(BinaryPropTag::Int) &&
        records[i + 1] == -1) {
      value = nullptr;
    }
    result[std::string(name)] = std::move(value);
  }
  return result;
}
} // namespace facebook::react
#endif
