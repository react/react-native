/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <folly/dynamic.h>
#include <react/renderer/core/BinaryPropNames.h>
#include <react/renderer/graphics/Float.h>
#include <react/renderer/graphics/Point.h>
#include <react/renderer/graphics/RectangleEdges.h>
#include <react/renderer/graphics/Size.h>
#include <react/renderer/graphics/ValueUnit.h>

#include <concepts>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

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
  Struct = 9,
  Raw = 10,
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
 * `propId << 8 | tag`. A struct field carries its field id the same way. In
 * arrays and maps the first int is the tag alone. After it come:
 * - Null: nothing
 * - Bool, Int: the value, for an enum the index of its string
 * - Float, Percent: the float bits
 * - Double: the high and the low half of the double bits
 * - String: the number of code points, then one int per code point
 * - Array: the number of elements, the number of ints they take, the elements
 * - Map: the number of entries, the number of ints they take, then per entry a
 *   String key and the value
 * - Struct: the number of fields, the number of ints they take, then the set
 *   fields in field id order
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
   * Starts an array, a map or a struct and returns the position to pass to
   * `end`. Map entries are written as a `string` key followed by the value,
   * struct fields with `set(field, value)`.
   */
  size_t beginArray();
  size_t beginMap();
  size_t beginStruct();
  void end(size_t position);

  const std::vector<int32_t> &ints() const
  {
    return ints_;
  }

 private:
  std::vector<int32_t> &ints_;
  int32_t header_{0};

  void writeTag(BinaryPropTag tag);
};

/*
 * The value of the record at `position`, which `prop` describes, as raw props
 * hold it: an enum's Int as its string, a struct as an object, and a
 * transform as its operation objects.
 */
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
 * writes each set field with `sink.set(field, value)`. The same overload
 * builds the object of the map payload (DynamicPropsSink).
 */
template <typename T>
concept BinaryStruct = requires(BinaryPropsWriter &writer, const T &value) { writeFields(writer, value); };

template <BinaryStruct T>
void writeValue(BinaryPropsWriter &writer, const T &value)
{
  auto fields = writer.beginStruct();
  writeFields(writer, value);
  writer.end(fields);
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
  auto array = writer.beginArray();
  for (const auto &value : values) {
    writeValue(writer, value);
  }
  writer.end(array);
}

} // namespace facebook::react
