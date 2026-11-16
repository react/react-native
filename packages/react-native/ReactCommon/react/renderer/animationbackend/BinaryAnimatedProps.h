/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#ifdef RN_SERIALIZABLE_STATE
#include <jsi/jsi.h>
#include <react/renderer/components/view/BinaryPropIds.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#include <unordered_map>
#include "AnimatedProps.h"

namespace facebook::react {
inline void writeRadius(BinaryPropsWriter &writer, ViewPropId id, const std::optional<ValueUnit> &value)
{
  if (!value) {
    writer.set(id, -1);
  } else if (value->unit == UnitType::Percent) {
    writer.setPercent(id, value->value);
  } else {
    writer.set(id, value->value);
  }
}
inline void writeColor(BinaryPropsWriter &writer, ViewPropId id, const std::optional<SharedColor> &value)
{
  if (value) {
    writer.set(id, **value);
  } else {
    writer.set(id, nullptr);
  }
}
inline void writeShadowColor(BinaryPropsWriter &writer, ViewPropId id, const SharedColor &value)
{
  if (value)
    writer.set(id, *value);
  else
    writer.set(id, nullptr);
}
inline void writeYogaValue(BinaryPropsWriter &writer, ViewPropId id, yoga::FloatOptional value)
{
  if (value.isUndefined()) {
    writer.set(id, nullptr);
  } else {
    writer.set(id, value.unwrap());
  }
}
template <typename T>
  requires std::is_enum_v<T>
inline void writeYogaValue(BinaryPropsWriter &writer, ViewPropId id, T value)
{
  writer.setEnum(id, value);
}
template <typename T>
  requires(!std::is_enum_v<T>)
inline void writeYogaValue(BinaryPropsWriter &writer, ViewPropId id, T value)
{
  if (value.isPoints()) {
    writer.set(id, value.value().unwrap());
  } else if (value.isPercent()) {
    writer.setPercent(id, value.value().unwrap());
  } else if (value.isAuto()) {
    writer.setEnum(id, YogaKeyword::Auto);
  } else if constexpr (std::is_same_v<T, yoga::Style::SizeLength>) {
    if (value.isMaxContent()) {
      writer.setEnum(id, YogaKeyword::MaxContent);
    } else if (value.isFitContent()) {
      writer.setEnum(id, YogaKeyword::FitContent);
    } else if (value.isStretch()) {
      if (value.value().isDefined()) {
        std::vector<float> fraction{value.value().unwrap()};
        writer.set(id, fraction);
      } else {
        writer.setEnum(id, YogaKeyword::Stretch);
      }
    } else {
      writer.set(id, nullptr);
    }
  } else {
    writer.set(id, nullptr);
  }
}

bool useBinaryAnimatedProps();
bool supportsBinaryAnimatedProps(const Props &props);
const std::unordered_map<std::string_view, ViewPropId> &binaryAnimatedPropIds();
bool encodeBinaryAnimatedProps(std::vector<int32_t> &records, const folly::dynamic &props);
bool encodeBinaryAnimatedProps(std::vector<int32_t> &records, jsi::Runtime &runtime, const jsi::Object &props);
void applyBinaryAnimatedProps(BaseViewProps &props, const std::vector<int32_t> &records);
void mergeBinaryAnimatedProps(std::vector<int32_t> &target, const std::vector<int32_t> &incoming);
void removeBinaryAnimatedProps(std::vector<int32_t> &records, const folly::dynamic &props);
void removeRawAnimatedProps(folly::dynamic &props, const std::vector<int32_t> &records);
bool isJavaAnimatedProp(int32_t id);
folly::dynamic decodeBinaryAnimatedProps(const std::vector<int32_t> &records);
} // namespace facebook::react
#endif
