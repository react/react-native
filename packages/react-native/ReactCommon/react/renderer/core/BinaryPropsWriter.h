/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <folly/dynamic.h>
#include <react/renderer/core/BinaryPropNames.h>
#include <react/renderer/graphics/Color.h>
#include <react/renderer/graphics/Float.h>
#include <react/renderer/graphics/Point.h>
#include <react/renderer/graphics/RectangleEdges.h>
#include <react/renderer/graphics/Size.h>
#include <react/renderer/graphics/ValueUnit.h>

#include <bit>
#include <concepts>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

struct YGValue;

namespace facebook::react {

/*
 * The type of a value token. BinaryProps.kt mirrors these numbers.
 */
enum class BinaryPropTag : int32_t {
  Null = 0,
  Bool = 1,
  Int = 2,
  Float = 3,
  Double = 4,
  Percent = 5,
  String = 6,
  Array = 7,
  Map = 8,
  Raw = 10,
  CompactStruct = 11,
  CompactStructArray = 12,
};

/*
 * The Int value setEnum writes for an enum value: its index in the prop's
 * values.
 */
template <typename E>
  requires std::is_enum_v<E>
constexpr int32_t binaryEnumValue(E value)
{
  return static_cast<int32_t>(value);
}

class BinaryPropsWriter;
class BinaryCompactStruct;

template <typename T>
struct BinaryUnionArm {
  size_t index;
  const T &value;
};

template <typename T>
BinaryUnionArm<T> binaryUnionArm(size_t index, const T &value)
{
  return {index, value};
}

struct BinaryEnumSet {
  uint32_t mask;
  std::span<const std::string_view> values;
};

inline BinaryEnumSet binaryEnumSet(uint32_t mask, std::span<const std::string_view> values)
{
  if (values.size() < 32 && (mask >> values.size()) != 0)
    throw std::invalid_argument("Invalid binary enum set");
  return {mask, values};
}

inline folly::dynamic toDynamic(const BinaryEnumSet &value)
{
  auto result = folly::dynamic::array();
  auto mask = value.mask;
  while (mask) {
    result.push_back(std::string(value.values[std::countr_zero(mask)]));
    mask &= mask - 1;
  }
  return result;
}

template <typename T>
struct BinaryMixedValue {
  const T &value;
};

template <typename T>
BinaryMixedValue<T> binaryMixedValue(const T &value)
{
  return {value};
}

template <typename T>
folly::dynamic toDynamic(const BinaryMixedValue<T> &value)
{
  return toDynamic(value.value);
}

/*
 * The ints of a Raw record, which the component writes directly. A second
 * BinaryPropsWriter over `ints()` writes records into the section; the outer
 * writer writes nothing else until it ends or discards the section.
 */
class BinaryRawSection {
 public:
  std::vector<int32_t> &ints() const
  {
    return ints_;
  }

 private:
  friend class BinaryPropsWriter;

  BinaryRawSection(std::vector<int32_t> &ints, size_t position) : ints_(ints), position_(position) {}

  std::vector<int32_t> &ints_;
  size_t position_;
};

/*
 * Appends Props 2.0 payloads as binary records to an int buffer, such as the
 * instruction buffer of a mount transaction, which crosses JNI once.
 *
 * A record is a value token whose first int also carries the prop id:
 * `propId << 8 | tag`. In arrays and maps the first int is the tag alone.
 * After it come:
 * - Null: nothing
 * - Bool, Int: the value, for an enum the index of its string
 * - Float, Percent: the float bits
 * - Double: the high and the low half of the double bits
 * - String: the number of code points, then one int per code point
 * - Array: the number of elements, the number of ints they take, the elements
 * - Map: the number of entries, the number of ints they take, then per entry a
 *   String key and the value
 * - CompactStruct: the number of ints that follow, the presence masks, then
 *   the bodies of the present fields in descriptor order
 * - CompactStructArray: the number of elements, the number of ints they take,
 *   then the element bodies
 * - Raw: the number of ints, then ints that only the component reads
 */
class BinaryPropsWriter {
 public:
  explicit BinaryPropsWriter(std::vector<int32_t> &ints) : ints_(ints) {}

  template <typename Id, typename T>
  void set(Id propId, const T &value)
  {
    header_ = static_cast<int32_t>(propId) << 8;
    writeValue(*this, value);
  }

  template <typename Id, typename E>
  void setEnum(Id propId, E value)
  {
    set(propId, binaryEnumValue(value));
  }

  template <typename Id, typename E>
  void setEnum(Id propId, const std::optional<E> &value)
  {
    if (value.has_value()) {
      setEnum(propId, *value);
    } else {
      set(propId, nullptr);
    }
  }

  template <typename Id>
  void setPercent(Id propId, float value)
  {
    header_ = static_cast<int32_t>(propId) << 8;
    percent(value);
  }

  /*
   * Starts a Raw record. Append its ints to `ints()` of the section, then pass
   * the section to `end`.
   */
  template <typename Id>
  BinaryRawSection beginRaw(Id propId)
  {
    header_ = static_cast<int32_t>(propId) << 8;
    auto position = ints_.size();
    writeTag(BinaryPropTag::Raw);
    ints_.push_back(0);
    return {ints_, position};
  }

  template <typename Id>
  BinaryCompactStruct beginCompactStruct(Id propId, const BinaryStructDescriptor &descriptor);

  template <typename Id, typename T>
  void setCompact(Id propId, const BinaryValueDescriptor &descriptor, const T &value)
  {
    header_ = static_cast<int32_t>(propId) << 8;
    compactValue(descriptor, value);
  }

  template <typename T>
  void compactValue(const BinaryValueDescriptor &descriptor, const T &value)
  {
    if (descriptor.kind != BinaryValueKind::Struct && !descriptor.isCompactStructArray()) {
      throw std::invalid_argument("Compact prop requires a struct or nullable struct array descriptor");
    }
    auto start = ints_.size();
    writeTag(
        descriptor.kind == BinaryValueKind::Struct ? BinaryPropTag::CompactStruct : BinaryPropTag::CompactStructArray);
    try {
      writeCompactBody(descriptor, value);
    } catch (...) {
      ints_.resize(start);
      throw;
    }
  }

  void end(const BinaryCompactStruct &structure);

 private:
  template <typename T>
  void writeCompactBody(const BinaryValueDescriptor &descriptor, const T &value);

  void writeCompactBody(const BinaryValueDescriptor &descriptor, const ::YGValue &value);

  void writeCompactBody(const BinaryValueDescriptor &descriptor, const SharedColor &value)
  {
    writeCompactBody(descriptor, static_cast<int32_t>(*value));
  }

  template <typename T>
  void writeCompactBody(const BinaryValueDescriptor &descriptor, const BinaryUnionArm<T> &arm)
  {
    if (descriptor.kind != BinaryValueKind::Union || arm.index >= descriptor.arms.size()) {
      throw std::invalid_argument("Invalid binary union arm");
    }
    ints_.push_back(static_cast<int32_t>(arm.index));
    writeCompactBody(descriptor.arms[arm.index], arm.value);
  }

  void writeCompactBody(const BinaryValueDescriptor &descriptor, const BinaryEnumSet &value)
  {
    if (descriptor.kind != BinaryValueKind::Array || !descriptor.element ||
        descriptor.element->kind != BinaryValueKind::Enum)
      throw std::invalid_argument("Expected a binary enum array");
    auto count = static_cast<int32_t>(std::popcount(value.mask));
    ints_.push_back(count);
    ints_.push_back(count);
    auto mask = value.mask;
    while (mask) {
      auto index = std::countr_zero(mask);
      if (static_cast<size_t>(index) >= descriptor.element->values.size())
        throw std::invalid_argument("Invalid binary enum set index");
      ints_.push_back(index);
      mask &= mask - 1;
    }
  }

  template <typename T>
  void writeCompactBody(const BinaryValueDescriptor &descriptor, const BinaryMixedValue<T> &value)
  {
    if (descriptor.kind != BinaryValueKind::Mixed)
      throw std::invalid_argument("Expected a Mixed binary body");
    writeValue(*this, value.value);
  }

  template <typename T>
  void writeCompactBody(const BinaryValueDescriptor &descriptor, const std::optional<T> &value)
  {
    if (value)
      writeCompactBody(descriptor, *value);
    else
      writeCompactBody(descriptor, nullptr);
  }

 public:
  void end(const BinaryRawSection &section);

  /*
   * Drops a Raw record that `beginRaw` started, with everything written since.
   */
  void discard(const BinaryRawSection &section);

  /*
   * Drops the records of these View props written since `start`: a component
   * whose spec declares them again writes its own.
   */
  void removeProps(size_t start, std::span<const int32_t> propIds);

  void null();
  void boolean(bool value);
  void integer(int32_t value);
  void number(float value);
  void number(double value);
  void percent(float value);
  void string(std::string_view value);

  /*
   * Starts an array or a map and returns the position to pass to `end`. Map
   * entries are written as a `string` key followed by the value.
   */
  size_t beginArray();
  size_t beginMap();
  void end(size_t position);

  const std::vector<int32_t> &ints() const
  {
    return ints_;
  }

 private:
  friend class BinaryCompactStruct;
  std::vector<int32_t> &ints_;
  int32_t header_{0};

  BinaryCompactStruct beginCompactBody(const BinaryStructDescriptor &descriptor);
  static int32_t wordCount(size_t count);

  void writeTag(BinaryPropTag tag);
};

class BinaryCompactStruct {
 public:
  template <typename Id, typename T>
  void set(Id fieldId, const T &value)
  {
    auto ordinal = nextOrdinal(static_cast<int32_t>(fieldId));
    auto start = writer_.ints_.size();
    try {
      writer_.writeCompactBody(descriptor_.fields[ordinal].value, value);
    } catch (...) {
      writer_.ints_.resize(start);
      throw;
    }
    writer_.ints_[position_ + 1 + ordinal / 32] |= std::bit_cast<int32_t>(uint32_t{1} << (ordinal % 32));
    next_ = ordinal + 1;
  }

  template <typename Id, typename E>
  void setEnum(Id fieldId, E value)
  {
    set(fieldId, value);
  }

  template <typename Id>
  void setPercent(Id fieldId, float value)
  {
    set(fieldId, ValueUnit{value, UnitType::Percent});
  }

 private:
  friend class BinaryPropsWriter;
  BinaryCompactStruct(BinaryPropsWriter &writer, const BinaryStructDescriptor &descriptor, size_t position)
      : writer_(writer), descriptor_(descriptor), position_(position)
  {
  }
  size_t nextOrdinal(int32_t id) const;
  BinaryPropsWriter &writer_;
  const BinaryStructDescriptor &descriptor_;
  size_t position_;
  size_t next_{};
};

template <typename Id>
BinaryCompactStruct BinaryPropsWriter::beginCompactStruct(Id propId, const BinaryStructDescriptor &descriptor)
{
  header_ = static_cast<int32_t>(propId) << 8;
  writeTag(BinaryPropTag::CompactStruct);
  return beginCompactBody(descriptor);
}

size_t binaryTokenSize(std::span<const int32_t> ints, size_t position);
size_t binaryBodySize(std::span<const int32_t> ints, size_t position, const BinaryValueDescriptor &descriptor);
void validateBinaryDescriptor(const BinaryValueDescriptor &descriptor);

folly::dynamic
decodeBinaryProp(const int32_t *ints, size_t position, const BinaryPropName &prop = {}, int32_t transformPropId = -1);

/*
 * The number of ints of the token at `position`.
 */
size_t binaryTokenSize(const int32_t *ints, size_t position);

/*
 * Appends UTF-8 `value` as a String token's payload, for a string inside a Raw
 * record: the number of code points, then one int per code point, with U+FFFD
 * for each invalid sequence. BinaryPropReader.readCodePoints reads it back.
 */
void appendCodePoints(std::vector<int32_t> &ints, std::string_view value);

inline void writeValue(BinaryPropsWriter &writer, std::nullptr_t /*value*/)
{
  writer.null();
}

inline void writeValue(BinaryPropsWriter &writer, bool value)
{
  writer.boolean(value);
}

inline void writeValue(BinaryPropsWriter &writer, int value)
{
  writer.integer(value);
}

inline void writeValue(BinaryPropsWriter &writer, float value)
{
  writer.number(value);
}

inline void writeValue(BinaryPropsWriter &writer, double value)
{
  writer.number(value);
}

inline void writeValue(BinaryPropsWriter &writer, const char *value)
{
  writer.string(value);
}

inline void writeValue(BinaryPropsWriter &writer, const std::string &value)
{
  writer.string(value);
}

/*
 * ValueUnit::toDynamic: a point value is a number, a percentage the string
 * "<value>%" and an undefined value null.
 */
void writeValue(BinaryPropsWriter &writer, const ValueUnit &value);

/*
 * A struct: a type with a `writeFields<Sink>(sink, value)` overload, which
 * writes each set field with `sink.set(field, value)`, and a
 * `binaryStructDescriptor` overload, which names its fields. The same
 * overloads build the object of the map payload (DynamicPropsSink).
 */
template <typename T>
concept BinaryStruct = requires(BinaryCompactStruct &fields, const T &value) { writeFields(fields, value); };

template <BinaryStruct T>
  requires requires { binaryStructDescriptor(std::type_identity<T>{}); }
void writeValue(BinaryPropsWriter &writer, const T &value)
{
  const auto &layout = binaryStructDescriptor(std::type_identity<T>{});
  writer.compactValue(BinaryValueDescriptor{BinaryValueKind::Struct, &layout}, value);
}

constexpr const BinaryStructDescriptor &binaryStructDescriptor(std::type_identity<EdgeInsets>)
{
  return edgeInsetsLayout;
}

constexpr const BinaryStructDescriptor &binaryStructDescriptor(std::type_identity<Point>)
{
  return pointLayout;
}

constexpr const BinaryStructDescriptor &binaryStructDescriptor(std::type_identity<Size>)
{
  return sizeLayout;
}

template <typename Sink>
void writeFields(Sink &sink, const EdgeInsets &edgeInsets)
{
  sink.set(EdgeInsetsField::Left, edgeInsets.left);
  sink.set(EdgeInsetsField::Top, edgeInsets.top);
  sink.set(EdgeInsetsField::Right, edgeInsets.right);
  sink.set(EdgeInsetsField::Bottom, edgeInsets.bottom);
}

template <typename Sink>
void writeFields(Sink &sink, const Point &point)
{
  sink.set(PointField::X, point.x);
  sink.set(PointField::Y, point.y);
}

template <typename Sink>
void writeFields(Sink &sink, const Size &size)
{
  sink.set(SizeField::Width, size.width);
  sink.set(SizeField::Height, size.height);
}

/*
 * A Mixed prop, which Props holds as folly::dynamic, as self-describing
 * tokens. Only for values that already are folly::dynamic: no other type
 * converts to it here.
 */
void writeDynamic(BinaryPropsWriter &writer, const folly::dynamic &value);

template <typename T>
  requires std::same_as<T, folly::dynamic>
void writeValue(BinaryPropsWriter &writer, const T &value)
{
  writeDynamic(writer, value);
}

template <typename T>
  requires std::same_as<T, SharedColor>
void writeValue(BinaryPropsWriter &writer, const T &value)
{
  writer.integer(static_cast<int32_t>(*value));
}

inline void writeValue(BinaryPropsWriter &writer, const BinaryEnumSet &value)
{
  auto array = writer.beginArray();
  auto mask = value.mask;
  while (mask) {
    writer.integer(std::countr_zero(mask));
    mask &= mask - 1;
  }
  writer.end(array);
}

template <typename T>
void writeValue(BinaryPropsWriter &writer, const BinaryMixedValue<T> &value)
{
  writeValue(writer, value.value);
}

template <typename T>
void writeValue(BinaryPropsWriter &writer, const std::optional<T> &value)
{
  if (value.has_value()) {
    writeValue(writer, *value);
  } else {
    writer.null();
  }
}

template <typename T>
void writeValue(BinaryPropsWriter &writer, const std::vector<T> &values)
{
  if constexpr (BinaryStruct<T> && requires { binaryStructDescriptor(std::type_identity<T>{}); }) {
    const auto &layout = binaryStructDescriptor(std::type_identity<T>{});
    BinaryValueDescriptor element{BinaryValueKind::Struct, &layout};
    writer.compactValue(BinaryValueDescriptor{BinaryValueKind::Array, nullptr, &element}, values);
  } else {
    auto array = writer.beginArray();
    for (const auto &value : values)
      writeValue(writer, value);
    writer.end(array);
  }
}

template <typename T>
void BinaryPropsWriter::writeCompactBody(const BinaryValueDescriptor &descriptor, const T &value)
{
  auto matches = [](BinaryValueKind kind) {
    if constexpr (std::same_as<T, std::nullptr_t>)
      return kind == BinaryValueKind::Null;
    else if constexpr (std::same_as<T, bool>)
      return kind == BinaryValueKind::Bool;
    else if constexpr (std::is_enum_v<T>)
      return kind == BinaryValueKind::Enum;
    else if constexpr (std::integral<T>)
      return kind == BinaryValueKind::Int32;
    else if constexpr (std::same_as<T, float>)
      return kind == BinaryValueKind::Float32 || kind == BinaryValueKind::Percent;
    else if constexpr (std::same_as<T, double>)
      return kind == BinaryValueKind::Float64;
    else if constexpr (std::same_as<T, ValueUnit>)
      return kind == BinaryValueKind::Float32 || kind == BinaryValueKind::Percent || kind == BinaryValueKind::Null;
    else if constexpr (std::convertible_to<T, std::string_view>)
      return kind == BinaryValueKind::String;
    else if constexpr (BinaryStruct<T>)
      return kind == BinaryValueKind::Struct;
    else if constexpr (std::same_as<T, folly::dynamic>)
      return kind == BinaryValueKind::Mixed;
    else
      return kind == BinaryValueKind::Array;
  };
  if (descriptor.kind == BinaryValueKind::Union) {
    size_t selected = descriptor.arms.size();
    for (size_t i = 0; i < descriptor.arms.size(); ++i) {
      auto kind = descriptor.arms[i].kind;
      bool match = matches(kind);
      if constexpr (std::same_as<T, ValueUnit>) {
        match = kind ==
            (value.unit == UnitType::Point         ? BinaryValueKind::Float32
                 : value.unit == UnitType::Percent ? BinaryValueKind::Percent
                                                   : BinaryValueKind::Null);
      }
      if (match) {
        if (selected != descriptor.arms.size())
          throw std::invalid_argument("Ambiguous binary union: select an explicit arm");
        selected = i;
      }
    }
    if (selected == descriptor.arms.size())
      throw std::invalid_argument("No matching binary union arm");
    ints_.push_back(static_cast<int32_t>(selected));
    writeCompactBody(descriptor.arms[selected], value);
    return;
  }
  if (!matches(descriptor.kind))
    throw std::invalid_argument("Binary descriptor type mismatch");
  if constexpr (std::same_as<T, std::nullptr_t>) {
    return;
  } else if constexpr (std::same_as<T, bool>) {
    ints_.push_back(value ? 1 : 0);
  } else if constexpr (std::is_enum_v<T>) {
    auto index = binaryEnumValue(value);
    if (index < 0 || static_cast<size_t>(index) >= descriptor.values.size() + descriptor.numericValues.size())
      throw std::invalid_argument("Invalid binary enum");
    ints_.push_back(index);
  } else if constexpr (std::integral<T>) {
    if (!std::in_range<int32_t>(value))
      throw std::invalid_argument("Binary integer overflow");
    ints_.push_back(static_cast<int32_t>(value));
  } else if constexpr (std::same_as<T, float>) {
    ints_.push_back(std::bit_cast<int32_t>(value));
  } else if constexpr (std::same_as<T, double>) {
    auto bits = std::bit_cast<uint64_t>(value);
    ints_.push_back(std::bit_cast<int32_t>(static_cast<uint32_t>(bits >> 32)));
    ints_.push_back(std::bit_cast<int32_t>(static_cast<uint32_t>(bits)));
  } else if constexpr (std::same_as<T, ValueUnit>) {
    if (descriptor.kind != BinaryValueKind::Null)
      ints_.push_back(std::bit_cast<int32_t>(value.value));
  } else if constexpr (std::convertible_to<T, std::string_view>) {
    appendCodePoints(ints_, value);
  } else if constexpr (BinaryStruct<T>) {
    if (!descriptor.structure)
      throw std::invalid_argument("Missing binary struct descriptor");
    auto structure = beginCompactBody(*descriptor.structure);
    writeFields(structure, value);
    end(structure);
  } else if constexpr (std::same_as<T, folly::dynamic>) {
    writeDynamic(*this, value);
  } else {
    if (!descriptor.element)
      throw std::invalid_argument("Missing binary array element descriptor");
    ints_.push_back(wordCount(value.size()));
    auto length = ints_.size();
    ints_.push_back(0);
    for (const auto &element : value)
      writeCompactBody(*descriptor.element, element);
    ints_[length] = wordCount(ints_.size() - length - 1);
  }
}

} // namespace facebook::react
