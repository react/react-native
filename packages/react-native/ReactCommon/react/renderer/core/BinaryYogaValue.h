/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/core/BinaryPropsWriter.h>
#include <yoga/Yoga.h>

namespace facebook::react {

enum class BinaryYogaKeyword { Undefined, Auto, MaxContent, FitContent, Stretch };
inline constexpr std::array<std::string_view, 5> binaryYogaKeywords{
    {"undefined", "auto", "max-content", "fit-content", "stretch"}};
inline constexpr BinaryValueDescriptor binaryYogaKeywordValue{
    BinaryValueKind::Enum,
    nullptr,
    nullptr,
    {},
    binaryYogaKeywords};
inline constexpr std::array<BinaryValueDescriptor, 3> binaryYogaArms{
    {binaryFloat32, binaryPercentExact, binaryYogaKeywordValue}};
inline constexpr BinaryValueDescriptor binaryYogaValueDescriptor{
    BinaryValueKind::Union,
    nullptr,
    nullptr,
    binaryYogaArms};

inline BinaryYogaKeyword binaryYogaKeyword(YGUnit unit)
{
  switch (unit) {
    case YGUnitUndefined:
      return BinaryYogaKeyword::Undefined;
    case YGUnitAuto:
      return BinaryYogaKeyword::Auto;
    case YGUnitMaxContent:
      return BinaryYogaKeyword::MaxContent;
    case YGUnitFitContent:
      return BinaryYogaKeyword::FitContent;
    case YGUnitStretch:
      return BinaryYogaKeyword::Stretch;
    default:
      throw std::invalid_argument("Not a Yoga dimension keyword");
  }
}

inline void writeValue(BinaryPropsWriter &writer, const YGValue &value)
{
  if (value.unit == YGUnitPoint)
    writer.number(value.value);
  else if (value.unit == YGUnitPercent)
    writer.percent(value.value);
  else
    writer.string(binaryYogaKeywords[static_cast<size_t>(binaryYogaKeyword(value.unit))]);
}

inline void BinaryPropsWriter::writeCompactBody(const BinaryValueDescriptor &descriptor, const ::YGValue &value)
{
  if (value.unit == YGUnitPoint)
    writeCompactBody(descriptor, binaryUnionArm(0, value.value));
  else if (value.unit == YGUnitPercent)
    writeCompactBody(descriptor, binaryUnionArm(1, value.value));
  else
    writeCompactBody(descriptor, binaryUnionArm(2, binaryYogaKeyword(value.unit)));
}

} // namespace facebook::react
#endif
