/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "BinaryPropsWriter.h"

#include <react/debug/react_native_assert.h>
#include <react/renderer/core/BinaryPropNames.h>
#include <react/renderer/debug/DebugStringConvertible.h>

#include <algorithm>
#include <bit>
#include <format>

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

// The value of the token at `position`, which `prop` describes.
folly::dynamic decodeCompactBody(
    const int32_t* ints,
    size_t& position,
    const BinaryValueDescriptor& descriptor,
    bool preservePercentPrecision);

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
      if (prop.layout && prop.layout->kind == BinaryValueKind::Enum) {
        auto index = payload[0];
        if (index < 0 ||
            static_cast<size_t>(index) >=
                prop.layout->values.size() + prop.layout->numericValues.size())
          throw std::invalid_argument("Invalid binary enum index");
        if (!prop.layout->numericValues.empty())
          return prop.layout->numericValues[index];
        return std::string(prop.layout->values[index]);
      }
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
      if (preservePercentPrecision)
        return std::format("{}%", value);
      if (prop.layout) {
        if (prop.layout->kind == BinaryValueKind::Percent &&
            prop.layout->preservePercentPrecision)
          return std::format("{}%", value);
        if (prop.layout->kind == BinaryValueKind::Union)
          for (const auto& arm : prop.layout->arms)
            if (arm.kind == BinaryValueKind::Percent &&
                arm.preservePercentPrecision)
              return std::format("{}%", value);
      }
      return std::to_string(value) + "%";
    }
    case BinaryPropTag::String:
      return toUtf8(payload + 1, payload[0]);
    case BinaryPropTag::Array: {
      folly::dynamic result = folly::dynamic::array();
      auto end = position + binaryTokenSize(ints, position);
      auto element = prop;
      if (prop.layout && prop.layout->kind == BinaryValueKind::Array)
        element.layout = prop.layout->element;
      for (auto i = position + 3; i < end; i += binaryTokenSize(ints, i)) {
        result.push_back(
            decodeToken(ints, i, element, preservePercentPrecision));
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
    case BinaryPropTag::CompactStruct:
    case BinaryPropTag::CompactStructArray: {
      if (!prop.layout)
        throw std::invalid_argument("Compact binary prop has no descriptor");
      auto layout = prop.layout;
      if (layout->kind == BinaryValueKind::Union) {
        const BinaryValueDescriptor* selected = nullptr;
        auto kind = tagAt(ints, position) == BinaryPropTag::CompactStruct
            ? BinaryValueKind::Struct
            : BinaryValueKind::Array;
        for (const auto& arm : layout->arms) {
          if (arm.kind == kind) {
            if (selected)
              throw std::invalid_argument("Ambiguous tagged binary union");
            selected = &arm;
          }
        }
        if (!selected)
          throw std::invalid_argument("No matching tagged binary union arm");
        layout = selected;
      }
      if (tagAt(ints, position) == BinaryPropTag::CompactStruct
              ? layout->kind != BinaryValueKind::Struct
              : !layout->isCompactStructArray())
        throw std::invalid_argument(
            "Compact binary tag does not match descriptor");
      auto size = binaryTokenSize(ints, position);
      binaryBodySize(std::span{ints, position + size}, position + 1, *layout);
      auto cursor = position + 1;
      return decodeCompactBody(ints, cursor, *layout, preservePercentPrecision);
    }
    case BinaryPropTag::Raw:
      break;
  }
  react_native_assert(false && "Unknown binary prop tag");
  return nullptr;
}

folly::dynamic decodeCompactBody(
    const int32_t* ints,
    size_t& position,
    const BinaryValueDescriptor& descriptor,
    bool preservePercentPrecision) {
  switch (descriptor.kind) {
    case BinaryValueKind::Null:
      return nullptr;
    case BinaryValueKind::Bool:
      return ints[position++] != 0;
    case BinaryValueKind::Int32:
      return ints[position++];
    case BinaryValueKind::Float32:
      return std::bit_cast<float>(ints[position++]);
    case BinaryValueKind::Float64: {
      auto bits =
          (static_cast<uint64_t>(static_cast<uint32_t>(ints[position])) << 32) |
          static_cast<uint32_t>(ints[position + 1]);
      position += 2;
      return std::bit_cast<double>(bits);
    }
    case BinaryValueKind::Percent: {
      auto value = std::bit_cast<float>(ints[position++]);
      return (preservePercentPrecision || descriptor.preservePercentPrecision)
          ? std::format("{}%", value)
          : toString(value, '%');
    }
    case BinaryValueKind::String: {
      auto count = ints[position++];
      auto result = toUtf8(ints + position, count);
      position += count;
      return result;
    }
    case BinaryValueKind::Enum: {
      auto index = ints[position++];
      if (!descriptor.numericValues.empty())
        return descriptor.numericValues[index];
      return std::string(descriptor.values[index]);
    }
    case BinaryValueKind::Union: {
      auto arm = ints[position++];
      return decodeCompactBody(
          ints, position, descriptor.arms[arm], preservePercentPrecision);
    }
    case BinaryValueKind::Struct: {
      auto masks = ++position;
      position += descriptor.structure->maskWords();
      folly::dynamic result = folly::dynamic::object();
      for (size_t i = 0; i < descriptor.structure->fields.size(); ++i) {
        if ((static_cast<uint32_t>(ints[masks + i / 32]) &
             (uint32_t{1} << (i % 32))) != 0) {
          const auto& field = descriptor.structure->fields[i];
          result[std::string(field.name)] = decodeCompactBody(
              ints, position, field.value, preservePercentPrecision);
        }
      }
      return result;
    }
    case BinaryValueKind::Array: {
      auto count = ints[position];
      position += 2;
      folly::dynamic result = folly::dynamic::array();
      for (int32_t i = 0; i < count; ++i)
        result.push_back(decodeCompactBody(
            ints, position, *descriptor.element, preservePercentPrecision));
      return result;
    }
    case BinaryValueKind::Mixed: {
      auto result = decodeToken(ints, position, {}, preservePercentPrecision);
      position += binaryTokenSize(ints, position);
      return result;
    }
  }
  throw std::invalid_argument("Unknown compact binary kind");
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
    case BinaryPropTag::CompactStruct:
      return 2 + ints[position + 1];
    case BinaryPropTag::Array:
    case BinaryPropTag::Map:
    case BinaryPropTag::CompactStructArray:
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

namespace {

size_t checkedEnd(
    std::span<const int32_t> ints,
    size_t position,
    size_t header,
    size_t lengthOffset) {
  if (position > ints.size() || header > ints.size() - position) {
    throw std::invalid_argument("Truncated binary header");
  }
  auto length = ints[position + lengthOffset];
  if (length < 0 ||
      static_cast<size_t>(length) > ints.size() - position - header) {
    throw std::invalid_argument("Invalid binary payload length");
  }
  return position + header + static_cast<size_t>(length);
}

bool fieldPresent(std::span<const int32_t> ints, size_t masks, size_t ordinal) {
  return (static_cast<uint32_t>(ints[masks + ordinal / 32]) &
          (uint32_t{1} << (ordinal % 32))) != 0;
}

void validateStructMask(
    std::span<const int32_t> ints,
    size_t masks,
    const BinaryStructDescriptor& descriptor) {
  auto words = descriptor.maskWords();
  if (masks > ints.size() || words > ints.size() - masks)
    throw std::invalid_argument("Truncated binary presence mask");
  auto count = descriptor.fields.size();
  if (count % 32 &&
      (static_cast<uint32_t>(ints[masks + words - 1]) >> (count % 32))) {
    throw std::invalid_argument("Invalid unused binary presence bits");
  }
  for (size_t i = 0; i < count; ++i) {
    if (!descriptor.fields[i].optional && !fieldPresent(ints, masks, i)) {
      throw std::invalid_argument("Missing required binary field");
    }
  }
}

size_t validateMixedToken(std::span<const int32_t> ints, size_t position) {
  auto size = binaryTokenSize(ints, position);
  auto end = position + size;
  auto tag = tagAt(ints.data(), position);
  if (tag == BinaryPropTag::Array || tag == BinaryPropTag::Map) {
    auto cursor = position + 3;
    auto count = ints[position + 1];
    for (int32_t i = 0; i < count; ++i) {
      if (tag == BinaryPropTag::Map) {
        if (cursor >= end ||
            tagAt(ints.data(), cursor) != BinaryPropTag::String)
          throw std::invalid_argument("Binary Mixed map requires string keys");
        cursor += binaryTokenSize(ints.first(end), cursor);
      }
      cursor += validateMixedToken(ints.first(end), cursor);
    }
    if (cursor != end)
      throw std::invalid_argument("Binary Mixed count mismatch");
  } else if (
      tag == BinaryPropTag::Raw || tag == BinaryPropTag::CompactStruct ||
      tag == BinaryPropTag::CompactStructArray) {
    throw std::invalid_argument("Binary Mixed must be self-describing");
  } else if (
      tag == BinaryPropTag::Bool && ints[position + 1] != 0 &&
      ints[position + 1] != 1) {
    throw std::invalid_argument("Invalid binary Mixed boolean");
  }
  return size;
}

} // namespace

void validateBinaryDescriptor(const BinaryValueDescriptor& descriptor) {
  switch (descriptor.kind) {
    case BinaryValueKind::Struct:
      if (!descriptor.structure)
        throw std::invalid_argument("Missing binary struct descriptor");
      for (size_t i = 0; i < descriptor.structure->fields.size(); ++i) {
        const auto& field = descriptor.structure->fields[i];
        if (field.id < 0 || field.name.empty())
          throw std::invalid_argument("Invalid binary field");
        for (size_t j = 0; j < i; ++j) {
          const auto& previous = descriptor.structure->fields[j];
          if (previous.id == field.id || previous.name == field.name)
            throw std::invalid_argument("Duplicate binary field");
        }
        validateBinaryDescriptor(field.value);
      }
      break;
    case BinaryValueKind::Array:
      if (!descriptor.element)
        throw std::invalid_argument("Missing binary array descriptor");
      validateBinaryDescriptor(*descriptor.element);
      break;
    case BinaryValueKind::Union:
      if (descriptor.arms.empty())
        throw std::invalid_argument("Empty binary union");
      for (const auto& arm : descriptor.arms)
        validateBinaryDescriptor(arm);
      break;
    case BinaryValueKind::Enum:
      if (descriptor.values.empty() == descriptor.numericValues.empty())
        throw std::invalid_argument("Binary enum requires one value table");
      break;
    default:
      break;
  }
}

size_t binaryTokenSize(std::span<const int32_t> ints, size_t position) {
  if (position >= ints.size())
    throw std::invalid_argument("Missing binary token");
  size_t size;
  switch (tagAt(ints.data(), position)) {
    case BinaryPropTag::Null:
      size = 1;
      break;
    case BinaryPropTag::Bool:
    case BinaryPropTag::Int:
    case BinaryPropTag::Float:
    case BinaryPropTag::Percent:
      size = 2;
      break;
    case BinaryPropTag::Double:
      size = 3;
      break;
    case BinaryPropTag::String:
    case BinaryPropTag::Raw:
    case BinaryPropTag::CompactStruct:
      return checkedEnd(ints, position, 2, 1) - position;
    case BinaryPropTag::Array:
    case BinaryPropTag::Map:
    case BinaryPropTag::CompactStructArray: {
      auto end = checkedEnd(ints, position, 3, 2);
      if (ints[position + 1] < 0)
        throw std::invalid_argument("Negative binary count");
      return end - position;
    }
    default:
      throw std::invalid_argument("Unknown binary tag");
  }
  if (size > ints.size() - position)
    throw std::invalid_argument("Truncated binary scalar");
  return size;
}

size_t binaryBodySize(
    std::span<const int32_t> ints,
    size_t position,
    const BinaryValueDescriptor& descriptor) {
  if (position > ints.size())
    throw std::invalid_argument("Truncated binary body");
  auto width = descriptor.fixedWidth();
  if (width >= 0 && static_cast<size_t>(width) > ints.size() - position)
    throw std::invalid_argument("Truncated binary field");
  switch (descriptor.kind) {
    case BinaryValueKind::Null:
      return 0;
    case BinaryValueKind::Bool:
      if (ints[position] != 0 && ints[position] != 1)
        throw std::invalid_argument("Invalid binary boolean");
      return 1;
    case BinaryValueKind::Int32:
    case BinaryValueKind::Float32:
    case BinaryValueKind::Percent:
      return 1;
    case BinaryValueKind::Float64:
      return 2;
    case BinaryValueKind::Enum:
      if (ints[position] < 0 ||
          static_cast<size_t>(ints[position]) >=
              descriptor.values.size() + descriptor.numericValues.size())
        throw std::invalid_argument("Invalid binary enum index");
      return 1;
    case BinaryValueKind::String:
      return checkedEnd(ints, position, 1, 0) - position;
    case BinaryValueKind::Union: {
      if (position == ints.size() || ints[position] < 0 ||
          static_cast<size_t>(ints[position]) >= descriptor.arms.size())
        throw std::invalid_argument("Invalid binary union selector");
      return 1 +
          binaryBodySize(ints, position + 1, descriptor.arms[ints[position]]);
    }
    case BinaryValueKind::Struct: {
      if (!descriptor.structure)
        throw std::invalid_argument("Missing binary struct descriptor");
      auto end = checkedEnd(ints, position, 1, 0);
      auto span = ints.first(end);
      validateStructMask(span, position + 1, *descriptor.structure);
      auto cursor = position + 1 + descriptor.structure->maskWords();
      for (size_t i = 0; i < descriptor.structure->fields.size(); ++i) {
        if (fieldPresent(span, position + 1, i))
          cursor += binaryBodySize(
              span, cursor, descriptor.structure->fields[i].value);
      }
      if (cursor != end)
        throw std::invalid_argument("Binary struct length mismatch");
      return end - position;
    }
    case BinaryValueKind::Array: {
      if (!descriptor.element)
        throw std::invalid_argument("Missing binary array descriptor");
      auto end = checkedEnd(ints, position, 2, 1);
      auto count = ints[position];
      if (count < 0)
        throw std::invalid_argument("Negative binary array count");
      auto cursor = position + 2;
      if (descriptor.element->fixedWidth() != 0) {
        for (int32_t i = 0; i < count; ++i)
          cursor +=
              binaryBodySize(ints.first(end), cursor, *descriptor.element);
      }
      if (cursor != end)
        throw std::invalid_argument("Binary array length mismatch");
      return end - position;
    }
    case BinaryValueKind::Mixed:
      return validateMixedToken(ints, position);
  }
  throw std::invalid_argument("Unknown binary descriptor kind");
}

int32_t BinaryPropsWriter::wordCount(size_t count) {
  if (count > static_cast<size_t>(std::numeric_limits<int32_t>::max()))
    throw std::length_error("Binary value too large");
  return static_cast<int32_t>(count);
}

BinaryCompactStruct BinaryPropsWriter::beginCompactBody(
    const BinaryStructDescriptor& descriptor) {
  auto position = ints_.size();
  ints_.insert(ints_.end(), 1 + descriptor.maskWords(), 0);
  return {*this, descriptor, position};
}

size_t BinaryCompactStruct::nextOrdinal(int32_t id) const {
  for (size_t i = next_; i < descriptor_.fields.size(); ++i) {
    if (descriptor_.fields[i].id == id)
      return i;
  }
  throw std::invalid_argument("Unknown or out-of-order binary field");
}

void BinaryPropsWriter::end(const BinaryCompactStruct& structure) {
  validateStructMask(ints_, structure.position_ + 1, structure.descriptor_);
  ints_[structure.position_] =
      wordCount(ints_.size() - structure.position_ - 1);
}

} // namespace facebook::react
