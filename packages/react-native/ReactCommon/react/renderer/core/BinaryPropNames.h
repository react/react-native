/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string_view>
namespace facebook::react {
struct BinaryPropName;
/*
 * The fields of a struct by field id: a view of a BinaryPropName array, which
 * std::span cannot be inside BinaryPropName itself.
 */
class BinaryPropFields {
 public:
  constexpr BinaryPropFields() = default;

  template <size_t N>
  constexpr BinaryPropFields(const std::array<BinaryPropName, N> &fields) : data_(fields.data()), size_(N)
  {
  }

  constexpr bool empty() const
  {
    return size_ == 0;
  }

  constexpr const BinaryPropName *begin() const
  {
    return data_;
  }

  constexpr const BinaryPropName *end() const;
  constexpr const BinaryPropName &operator[](size_t fieldId) const;

 private:
  const BinaryPropName *data_{};
  size_t size_{};
};

/*
 * A prop of a component, or a field of a struct: its name, for an enum the
 * strings its Int values stand for, and for a struct its fields by field id.
 * The elements of an array are described by the array's prop.
 */
struct BinaryPropName {
  std::string_view name;
  std::span<const std::string_view> values{};
  BinaryPropFields fields{};
};

constexpr const BinaryPropName *BinaryPropFields::end() const
{
  return data_ + size_;
}

constexpr const BinaryPropName &BinaryPropFields::operator[](size_t fieldId) const
{
  return data_[fieldId];
}

enum class EdgeInsetsField : int32_t { Left, Top, Right, Bottom };
inline constexpr std::array<BinaryPropName, 4> edgeInsetsFields{{{"left"}, {"top"}, {"right"}, {"bottom"}}};
constexpr const BinaryPropName &binaryField(EdgeInsetsField field)
{
  return edgeInsetsFields[static_cast<size_t>(field)];
}

enum class PointField : int32_t { X, Y };
inline constexpr std::array<BinaryPropName, 2> pointFields{{{"x"}, {"y"}}};
constexpr const BinaryPropName &binaryField(PointField field)
{
  return pointFields[static_cast<size_t>(field)];
}

enum class SizeField : int32_t { Width, Height };
inline constexpr std::array<BinaryPropName, 2> sizeFields{{{"width"}, {"height"}}};
constexpr const BinaryPropName &binaryField(SizeField field)
{
  return sizeFields[static_cast<size_t>(field)];
}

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
