/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "BinaryPropsWriter.h"

#include <react/debug/react_native_assert.h>
#include <react/renderer/core/BinaryPropNames.h>

#include <algorithm>
#include <bit>
#include <charconv>

namespace facebook::react {

void BinaryPropsWriter::removeProps(
    size_t start,
    std::span<const int32_t> propIds) {
  auto output = start;
  auto end = ints_.size();
  for (auto input = start; input < end;) {
    auto size = binaryTokenSize(ints_.data(), input);
    auto propId = ints_[input] >> 8;
    if (std::find(propIds.begin(), propIds.end(), propId) == propIds.end()) {
      std::move(
          ints_.begin() + input,
          ints_.begin() + input + size,
          ints_.begin() + output);
      output += size;
    }
    input += size;
  }
  ints_.resize(output);
}

namespace {

std::string toUtf8(const int32_t* codePoints, size_t count) {
  std::string result;
  for (size_t i = 0; i < count; i++) {
    auto c = static_cast<uint32_t>(codePoints[i]);
    if (c < 0x80) {
      result += static_cast<char>(c);
    } else if (c < 0x800) {
      result += static_cast<char>(0xc0 | (c >> 6));
      result += static_cast<char>(0x80 | (c & 0x3f));
    } else if (c < 0x10000) {
      result += static_cast<char>(0xe0 | (c >> 12));
      result += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
      result += static_cast<char>(0x80 | (c & 0x3f));
    } else {
      result += static_cast<char>(0xf0 | (c >> 18));
      result += static_cast<char>(0x80 | ((c >> 12) & 0x3f));
      result += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
      result += static_cast<char>(0x80 | (c & 0x3f));
    }
  }
  return result;
}

BinaryPropTag tagAt(const int32_t* ints, size_t position) {
  return static_cast<BinaryPropTag>(ints[position] & 0xff);
}

// The value of the token at `position`, which `prop` describes. Raw props
// keep the shortest percentage that reads back as the same float.
folly::dynamic decodeToken(
    const int32_t* ints,
    size_t position,
    const BinaryPropName& prop,
    bool preservePercentPrecision) {
  const auto* payload = ints + position + 1;
  switch (tagAt(ints, position)) {
    case BinaryPropTag::Null:
      return nullptr;
    case BinaryPropTag::Bool:
      return payload[0] != 0;
    case BinaryPropTag::Int:
      if (!prop.values.empty()) {
        return std::string(prop.values[payload[0]]);
      }
      return payload[0];
    case BinaryPropTag::Float:
      return std::bit_cast<float>(payload[0]);
    case BinaryPropTag::Double:
      return std::bit_cast<double>(
          (static_cast<uint64_t>(static_cast<uint32_t>(payload[0])) << 32) |
          static_cast<uint32_t>(payload[1]));
    case BinaryPropTag::Percent: {
      auto value = std::bit_cast<float>(payload[0]);
      if (!preservePercentPrecision) {
        return std::to_string(value) + "%";
      }
      char buffer[64];
      auto result = std::to_chars(std::begin(buffer), std::end(buffer), value);
      return std::string(buffer, result.ptr) + "%";
    }
    case BinaryPropTag::String:
      return toUtf8(payload + 1, payload[0]);
    case BinaryPropTag::Array: {
      folly::dynamic result = folly::dynamic::array();
      auto end = position + binaryTokenSize(ints, position);
      for (auto i = position + 3; i < end; i += binaryTokenSize(ints, i)) {
        result.push_back(decodeToken(ints, i, prop, preservePercentPrecision));
      }
      return result;
    }
    case BinaryPropTag::Map: {
      folly::dynamic result = folly::dynamic::object();
      auto end = position + binaryTokenSize(ints, position);
      auto i = position + 3;
      while (i < end) {
        auto key = decodeToken(ints, i, {}, preservePercentPrecision);
        i += binaryTokenSize(ints, i);
        result[std::move(key)] =
            decodeToken(ints, i, {}, preservePercentPrecision);
        i += binaryTokenSize(ints, i);
      }
      return result;
    }
    case BinaryPropTag::Struct: {
      folly::dynamic result = folly::dynamic::object();
      auto end = position + binaryTokenSize(ints, position);
      for (auto i = position + 3; i < end; i += binaryTokenSize(ints, i)) {
        const auto& field = prop.fields[ints[i] >> 8];
        result[std::string(field.name)] =
            decodeToken(ints, i, field, preservePercentPrecision);
      }
      return result;
    }
    case BinaryPropTag::Raw:
      break;
  }
  react_native_assert(false && "Unknown binary prop tag");
  return nullptr;
}

// The single-key operation objects of updateTransformProps.
folly::dynamic decodeTransform(
    const int32_t* ints,
    size_t position,
    bool preservePercentPrecision) {
  folly::dynamic result = folly::dynamic::array();
  auto end = position + binaryTokenSize(ints, position);
  for (auto i = position + 3; i < end; i += binaryTokenSize(ints, i)) {
    auto name = transformOperationNames[ints[i + 1]];
    i += 2;
    result.push_back(
        folly::dynamic::object(
            std::string(name),
            decodeToken(ints, i, {}, preservePercentPrecision)));
  }
  return result;
}

folly::dynamic decodeRecord(
    const int32_t* ints,
    size_t position,
    const BinaryPropName& prop,
    bool preservePercentPrecision,
    int32_t transformPropId) {
  if (tagAt(ints, position) == BinaryPropTag::Array &&
      ints[position] >> 8 == transformPropId) {
    return decodeTransform(ints, position, preservePercentPrecision);
  }
  return decodeToken(ints, position, prop, preservePercentPrecision);
}

} // namespace

void appendCodePoints(std::vector<int32_t>& ints, std::string_view value) {
  auto countPosition = ints.size();
  ints.push_back(0);
  size_t i = 0;
  while (i < value.size()) {
    auto byte = static_cast<uint8_t>(value[i]);
    int length = byte < 0x80  ? 1
        : (byte >> 5) == 0x6  ? 2
        : (byte >> 4) == 0xe  ? 3
        : (byte >> 3) == 0x1e ? 4
                              : 0;
    if (length == 0 || i + length > value.size()) {
      ints.push_back(0xfffd);
      i++;
      continue;
    }
    int32_t codePoint = length == 1 ? byte : byte & (0x7f >> length);
    bool valid = true;
    for (int k = 1; k < length; k++) {
      auto next = static_cast<uint8_t>(value[i + k]);
      valid = valid && (next >> 6) == 0x2;
      codePoint = (codePoint << 6) | (next & 0x3f);
    }
    ints.push_back(valid && codePoint <= 0x10ffff ? codePoint : 0xfffd);
    i += valid ? length : 1;
  }
  ints[countPosition] = static_cast<int32_t>(ints.size() - countPosition - 1);
}

folly::dynamic decodeBinaryPropForDebug(
    const int32_t* ints,
    size_t position,
    const BinaryPropName& prop,
    int32_t transformPropId) {
  return decodeRecord(ints, position, prop, false, transformPropId);
}

folly::dynamic decodeBinaryProp(
    const int32_t* ints,
    size_t position,
    const BinaryPropName& prop,
    int32_t transformPropId) {
  return decodeRecord(ints, position, prop, true, transformPropId);
}

size_t binaryTokenSize(const int32_t* ints, size_t position) {
  switch (tagAt(ints, position)) {
    case BinaryPropTag::Null:
      return 1;
    case BinaryPropTag::Bool:
    case BinaryPropTag::Int:
    case BinaryPropTag::Float:
    case BinaryPropTag::Percent:
      return 2;
    case BinaryPropTag::Double:
      return 3;
    case BinaryPropTag::String:
    case BinaryPropTag::Raw:
      return 2 + ints[position + 1];
    case BinaryPropTag::Array:
    case BinaryPropTag::Map:
    case BinaryPropTag::Struct:
      return 3 + ints[position + 2];
  }
  react_native_assert(false && "Unknown binary prop tag");
  return 1;
}

void writeValue(BinaryPropsWriter& writer, const ValueUnit& value) {
  switch (value.unit) {
    case UnitType::Point:
      writer.number(value.value);
      break;
    case UnitType::Percent:
      writer.percent(value.value);
      break;
    default:
      writer.null();
      break;
  }
}

void writeDynamic(BinaryPropsWriter& writer, const folly::dynamic& value) {
  switch (value.type()) {
    case folly::dynamic::NULLT:
      writer.null();
      break;
    case folly::dynamic::BOOL:
      writer.boolean(value.getBool());
      break;
    case folly::dynamic::INT64: {
      auto number = value.getInt();
      if (number == static_cast<int32_t>(number)) {
        writer.integer(static_cast<int32_t>(number));
      } else {
        writer.number(static_cast<double>(number));
      }
      break;
    }
    case folly::dynamic::DOUBLE:
      writer.number(value.getDouble());
      break;
    case folly::dynamic::STRING:
      writer.string(value.getString());
      break;
    case folly::dynamic::ARRAY: {
      auto array = writer.beginArray();
      for (const auto& element : value) {
        writeDynamic(writer, element);
      }
      writer.end(array);
      break;
    }
    case folly::dynamic::OBJECT: {
      auto map = writer.beginMap();
      for (const auto& [key, element] : value.items()) {
        writer.string(key.asString());
        writeDynamic(writer, element);
      }
      writer.end(map);
      break;
    }
  }
}

void BinaryPropsWriter::writeTag(BinaryPropTag tag) {
  ints_.push_back(header_ | static_cast<int32_t>(tag));
  header_ = 0;
}

void BinaryPropsWriter::null() {
  writeTag(BinaryPropTag::Null);
}

void BinaryPropsWriter::boolean(bool value) {
  writeTag(BinaryPropTag::Bool);
  ints_.push_back(value ? 1 : 0);
}

void BinaryPropsWriter::integer(int32_t value) {
  writeTag(BinaryPropTag::Int);
  ints_.push_back(value);
}

void BinaryPropsWriter::number(float value) {
  writeTag(BinaryPropTag::Float);
  ints_.push_back(std::bit_cast<int32_t>(value));
}

void BinaryPropsWriter::number(double value) {
  writeTag(BinaryPropTag::Double);
  auto bits = std::bit_cast<uint64_t>(value);
  ints_.push_back(static_cast<int32_t>(bits >> 32));
  ints_.push_back(static_cast<int32_t>(bits));
}

void BinaryPropsWriter::percent(float value) {
  writeTag(BinaryPropTag::Percent);
  ints_.push_back(std::bit_cast<int32_t>(value));
}

void BinaryPropsWriter::string(std::string_view value) {
  writeTag(BinaryPropTag::String);
  appendCodePoints(ints_, value);
}

size_t BinaryPropsWriter::beginArray() {
  auto position = ints_.size();
  writeTag(BinaryPropTag::Array);
  ints_.insert(ints_.end(), {0, 0});
  return position;
}

size_t BinaryPropsWriter::beginMap() {
  auto position = ints_.size();
  writeTag(BinaryPropTag::Map);
  ints_.insert(ints_.end(), {0, 0});
  return position;
}

size_t BinaryPropsWriter::beginStruct() {
  auto position = ints_.size();
  writeTag(BinaryPropTag::Struct);
  ints_.insert(ints_.end(), {0, 0});
  return position;
}

void BinaryPropsWriter::end(const BinaryRawSection& section) {
  ints_[section.position_ + 1] =
      static_cast<int32_t>(ints_.size() - section.position_ - 2);
}

void BinaryPropsWriter::discard(const BinaryRawSection& section) {
  ints_.resize(section.position_);
}

void BinaryPropsWriter::end(size_t position) {
  int32_t tokens = 0;
  for (auto i = position + 3; i < ints_.size();
       i += binaryTokenSize(ints_.data(), i)) {
    tokens++;
  }
  ints_[position + 1] =
      tagAt(ints_.data(), position) == BinaryPropTag::Map ? tokens / 2 : tokens;
  ints_[position + 2] = static_cast<int32_t>(ints_.size() - position - 3);
}

} // namespace facebook::react
