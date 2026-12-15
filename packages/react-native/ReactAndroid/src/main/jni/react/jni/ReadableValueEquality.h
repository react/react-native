/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <folly/dynamic.h>
#include <cmath>

namespace facebook::react {

inline bool readableValuesEqual(const folly::dynamic &left, const folly::dynamic &right)
{
  if (left.isNumber() && right.isNumber()) {
    auto a = left.asDouble();
    auto b = right.asDouble();
    return (std::isnan(a) && std::isnan(b)) || (a == b && (a != 0 || std::signbit(a) == std::signbit(b)));
  }
  if (left.type() != right.type())
    return false;
  if (left.isArray()) {
    if (left.size() != right.size())
      return false;
    for (size_t i = 0; i < left.size(); ++i) {
      if (!readableValuesEqual(left[i], right[i]))
        return false;
    }
    return true;
  }
  if (left.isObject()) {
    if (left.size() != right.size())
      return false;
    for (const auto &entry : left.items()) {
      auto value = right.get_ptr(entry.first);
      if (!value || !readableValuesEqual(entry.second, *value))
        return false;
    }
    return true;
  }
  return left == right;
}

} // namespace facebook::react
