/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string_view>
namespace facebook::react {
enum class BinaryValueKind {
  Null,
  Bool,
  Int32,
  Float32,
  Float64,
  Percent,
  String,
  Enum,
  Struct,
  Array,
  Union,
  Mixed,
};

struct BinaryStructDescriptor;

struct BinaryValueDescriptor;

class BinaryValueDescriptors {
 public:
  constexpr BinaryValueDescriptors() = default;
  template <size_t N>
  constexpr BinaryValueDescriptors(const std::array<BinaryValueDescriptor, N> &values) : data_(values.data()), size_(N)
  {
  }
  constexpr bool empty() const
  {
    return size_ == 0;
  }
  constexpr size_t size() const
  {
    return size_;
  }
  constexpr const BinaryValueDescriptor *begin() const
  {
    return data_;
  }
  constexpr const BinaryValueDescriptor *end() const;
  constexpr const BinaryValueDescriptor &front() const;
  constexpr const BinaryValueDescriptor &operator[](size_t index) const;

 private:
  const BinaryValueDescriptor *data_{};
  size_t size_{};
};

struct BinaryValueDescriptor {
  BinaryValueKind kind;
  const BinaryStructDescriptor *structure{};
  const BinaryValueDescriptor *element{};
  BinaryValueDescriptors arms{};
  std::span<const std::string_view> values{};
  std::span<const double> numericValues{};
  bool preservePercentPrecision{};

  constexpr bool isCompactStructArray() const
  {
    if (kind != BinaryValueKind::Array || !element)
      return false;
    return element->kind == BinaryValueKind::Struct ||
        (element->kind == BinaryValueKind::Union && element->arms.size() == 2 &&
         element->arms[0].kind == BinaryValueKind::Null && element->arms[1].kind == BinaryValueKind::Struct);
  }

  constexpr int fixedWidth() const
  {
    switch (kind) {
      case BinaryValueKind::Null:
        return 0;
      case BinaryValueKind::Bool:
      case BinaryValueKind::Int32:
      case BinaryValueKind::Float32:
      case BinaryValueKind::Percent:
      case BinaryValueKind::Enum:
        return 1;
      case BinaryValueKind::Float64:
        return 2;
      case BinaryValueKind::Union: {
        if (arms.empty())
          return -1;
        auto width = arms.front().fixedWidth();
        if (width < 0)
          return -1;
        for (const auto &arm : arms) {
          if (arm.fixedWidth() != width)
            return -1;
        }
        return 1 + width;
      }
      default:
        return -1;
    }
  }
};

constexpr const BinaryValueDescriptor *BinaryValueDescriptors::end() const
{
  return data_ + size_;
}
constexpr const BinaryValueDescriptor &BinaryValueDescriptors::front() const
{
  return data_[0];
}
constexpr const BinaryValueDescriptor &BinaryValueDescriptors::operator[](size_t index) const
{
  return data_[index];
}

struct BinaryStructField {
  int32_t id;
  std::string_view name;
  BinaryValueDescriptor value;
  bool optional{};
};

struct BinaryWidthMask {
  size_t width;
  std::span<const uint32_t> masks;
};

struct BinaryStructDescriptor {
  std::span<const BinaryStructField> fields;
  size_t fixedPrefix{};
  std::span<const BinaryWidthMask> widths{};

  constexpr size_t maskWords() const
  {
    return (fields.size() + 31) / 32;
  }

  size_t prefixWords(std::span<const int32_t> masks, size_t before) const
  {
    if (before > fixedPrefix || masks.size() < maskWords())
      throw std::invalid_argument("Invalid binary prefix span");
    size_t result = 0;
    for (const auto &group : widths) {
      for (size_t word = 0; word < (before + 31) / 32; ++word) {
        auto preceding = before - word * 32;
        auto bits = preceding >= 32 ? ~uint32_t{} : (uint32_t{1} << preceding) - 1;
        result += group.width * std::popcount(static_cast<uint32_t>(masks[word]) & group.masks[word] & bits);
      }
    }
    return result;
  }
};

template <const auto &Fields>
struct BinaryStructWidths {
  static constexpr size_t prefix = [] {
    size_t count = 0;
    for (const auto &field : Fields) {
      if (field.value.fixedWidth() < 0)
        break;
      ++count;
    }
    return count;
  }();
  static constexpr size_t groupCount = [] {
    size_t count = 0;
    for (size_t i = 0; i < prefix; ++i) {
      bool first = true;
      for (size_t j = 0; j < i; ++j) {
        if (Fields[i].value.fixedWidth() == Fields[j].value.fixedWidth())
          first = false;
      }
      if (first)
        ++count;
    }
    return count;
  }();
  static constexpr auto widths = [] {
    std::array<size_t, groupCount> result{};
    size_t count = 0;
    for (size_t i = 0; i < prefix; ++i) {
      auto width = static_cast<size_t>(Fields[i].value.fixedWidth());
      bool first = true;
      for (size_t j = 0; j < count; ++j)
        if (result[j] == width)
          first = false;
      if (first)
        result[count++] = width;
    }
    return result;
  }();
  static constexpr auto masks = [] {
    std::array<std::array<uint32_t, (Fields.size() + 31) / 32>, groupCount> result{};
    for (size_t group = 0; group < groupCount; ++group) {
      for (size_t i = 0; i < prefix; ++i) {
        if (static_cast<size_t>(Fields[i].value.fixedWidth()) == widths[group])
          result[group][i / 32] |= uint32_t{1} << (i % 32);
      }
    }
    return result;
  }();
  static constexpr auto groups = [] {
    std::array<BinaryWidthMask, groupCount> result{};
    for (size_t i = 0; i < groupCount; ++i)
      result[i] = {widths[i], masks[i]};
    return result;
  }();
};

template <const auto &Fields>
constexpr BinaryStructDescriptor makeBinaryStructDescriptor()
{
  return {Fields, BinaryStructWidths<Fields>::prefix, BinaryStructWidths<Fields>::groups};
}

inline constexpr BinaryValueDescriptor binaryNull{BinaryValueKind::Null};
inline constexpr BinaryValueDescriptor binaryBool{BinaryValueKind::Bool};
inline constexpr BinaryValueDescriptor binaryInt32{BinaryValueKind::Int32};
inline constexpr BinaryValueDescriptor binaryFloat32{BinaryValueKind::Float32};
inline constexpr BinaryValueDescriptor binaryFloat64{BinaryValueKind::Float64};
inline constexpr BinaryValueDescriptor binaryPercent{BinaryValueKind::Percent};
inline constexpr BinaryValueDescriptor binaryPercentExact{BinaryValueKind::Percent, nullptr, nullptr, {}, {}, {}, true};
inline constexpr BinaryValueDescriptor binaryString{BinaryValueKind::String};
inline constexpr BinaryValueDescriptor binaryMixed{BinaryValueKind::Mixed};

/*
 * A prop of a component: its name, for an enum the strings its Int values
 * stand for, and the descriptor of a compact value.
 * The elements of an array are described by the array's prop.
 */
struct BinaryPropName {
  std::string_view name;
  std::span<const std::string_view> values{};
  const BinaryValueDescriptor *layout{};
};

enum class EdgeInsetsField : int32_t { Left, Top, Right, Bottom };
enum class PointField : int32_t { X, Y };
enum class SizeField : int32_t { Width, Height };

inline constexpr std::array<BinaryStructField, 4> edgeInsetsLayoutFields{
    {{0, "left", binaryFloat32}, {1, "top", binaryFloat32}, {2, "right", binaryFloat32}, {3, "bottom", binaryFloat32}}};
inline constexpr auto edgeInsetsLayout = makeBinaryStructDescriptor<edgeInsetsLayoutFields>();
inline constexpr BinaryValueDescriptor edgeInsetsValue{BinaryValueKind::Struct, &edgeInsetsLayout};
inline constexpr std::array<BinaryStructField, 2> pointLayoutFields{{{0, "x", binaryFloat32}, {1, "y", binaryFloat32}}};
inline constexpr auto pointLayout = makeBinaryStructDescriptor<pointLayoutFields>();
inline constexpr BinaryValueDescriptor pointValue{BinaryValueKind::Struct, &pointLayout};
inline constexpr std::array<BinaryStructField, 2> sizeLayoutFields{
    {{0, "width", binaryFloat32}, {1, "height", binaryFloat32}}};
inline constexpr auto sizeLayout = makeBinaryStructDescriptor<sizeLayoutFields>();
inline constexpr BinaryValueDescriptor sizeValue{BinaryValueKind::Struct, &sizeLayout};

/*
 * Returns the prop with this id for a component, or an empty name for an
 * unknown id.
 */
inline constexpr std::array<std::string_view, 15> transformOperationNames{{
    "translateX",
    "translateY",
    "translateZ",
    "scaleX",
    "scaleY",
    "scaleZ",
    "rotateX",
    "rotateY",
    "rotateZ",
    "skewX",
    "skewY",
    "skewZ",
    "scale",
    "perspective",
    "matrix",
}};

using BinaryPropNames = BinaryPropName (*)(int32_t propId);
} // namespace facebook::react
