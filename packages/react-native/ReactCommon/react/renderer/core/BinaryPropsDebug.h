/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/renderer/core/BinaryPropsWriter.h>

#include <algorithm>
#include <bit>
#include <cstdlib>
#include <span>

namespace facebook::react {
folly::dynamic decodeBinaryPropForDebug(
    const int32_t *ints,
    size_t position,
    const BinaryPropName &prop,
    int32_t transformPropId = -1);

namespace binaryPropsDebug {
inline bool isPercent(const folly::dynamic &value)
{
  return value.isString() && !value.getString().empty() && value.getString().back() == '%';
}

inline bool isSameValue(const folly::dynamic &a, const folly::dynamic &b)
{
  if (isPercent(a) && isPercent(b)) {
    return std::strtof(a.getString().c_str(), nullptr) == std::strtof(b.getString().c_str(), nullptr);
  }
  if (a.type() != b.type()) {
    return a.isNumber() && b.isNumber() &&
        std::bit_cast<uint64_t>(a.asDouble()) == std::bit_cast<uint64_t>(b.asDouble());
  }
  switch (a.type()) {
    case folly::dynamic::DOUBLE:
      return std::bit_cast<uint64_t>(a.getDouble()) == std::bit_cast<uint64_t>(b.getDouble());
    case folly::dynamic::ARRAY:
      return std::equal(a.begin(), a.end(), b.begin(), b.end(), isSameValue);
    case folly::dynamic::OBJECT:
      return a.size() == b.size() && std::all_of(a.items().begin(), a.items().end(), [&](const auto &item) {
               auto other = b.find(item.first);
               return other != b.items().end() && isSameValue(item.second, other->second);
             });
    default:
      return a == b;
  }
}

} // namespace binaryPropsDebug

inline folly::dynamic decodeBinaryPropsForDebug(
    std::span<const int32_t> ints,
    size_t start,
    size_t end,
    BinaryPropNames names,
    int32_t transformPropId = -1)
{
  folly::dynamic result = folly::dynamic::object();
  for (auto i = start; i < end; i += binaryTokenSize(ints.data(), i)) {
    auto prop = names(ints[i] >> 8);
    if (static_cast<BinaryPropTag>(ints[i] & 0xff) != BinaryPropTag::Raw && !prop.name.empty()) {
      result[std::string(prop.name)] = decodeBinaryPropForDebug(ints.data(), i, prop, transformPropId);
    }
  }
  return result;
}

inline bool binaryPropsMatch(
    std::span<const int32_t> ints,
    size_t start,
    size_t end,
    const folly::dynamic &props,
    BinaryPropNames names,
    int32_t transformPropId = -1)
{
  auto expected = props;
  for (auto i = start; i < end; i += binaryTokenSize(ints.data(), i)) {
    if (static_cast<BinaryPropTag>(ints[i] & 0xff) == BinaryPropTag::Raw) {
      expected.erase(std::string(names(ints[i] >> 8).name));
    }
  }
  return binaryPropsDebug::isSameValue(decodeBinaryPropsForDebug(ints, start, end, names, transformPropId), expected);
}

} // namespace facebook::react
