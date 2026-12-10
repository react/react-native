/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <gtest/gtest.h>

#include <react/renderer/core/PropsParserContext.h>
#include <react/renderer/core/RawProps.h>
#include <react/renderer/core/RawPropsParser.h>
#include <react/utils/ContextContainer.h>

#include <cmath>
#include <string_view>
#include <type_traits>
#include <utility>

namespace facebook::react {

/*
 * Builds `PropsT` from `source` and `values` with the classic constructor and
 * with the iterator setter that `ConcreteComponentDescriptor::cloneProps` uses
 * when `enableCppPropsIteratorSetter` is on, and returns both.
 */
template <typename PropsT>
std::pair<PropsT, PropsT> buildClassicAndIteratorProps(const PropsT &source, const folly::dynamic &values)
{
  ContextContainer contextContainer{};
  PropsParserContext context{-1, contextContainer};

  RawPropsParser parser;
  parser.template prepare<PropsT>();
  RawProps classicRawProps{values};
  classicRawProps.parse(parser);
  PropsT classic{context, source, classicRawProps};

  PropsT iterator{source};
  RawProps{values}.forEachItem([&](std::string_view name, const RawValue &value) {
    iterator.setProp(context, RAW_PROPS_KEY_HASH(name), name.data(), value);
  });
  return {std::move(classic), std::move(iterator)};
}

/*
 * Props built from the same values by `buildClassicAndIteratorProps`.
 * `classic` and `iterator` start from default props. `clearedClassic` and
 * `clearedIterator` start from `classic` and receive null for every key, as
 * when JS removes the props.
 */
template <typename PropsT>
struct IteratorSetterParity {
  PropsT defaults;
  PropsT classic;
  PropsT iterator;
  PropsT clearedClassic;
  PropsT clearedIterator;
};

namespace detail {

// Compares floating-point values with NaN equal to NaN, since NaN is the
// default of several props
template <typename T>
bool isSamePropValue(const T &a, const T &b)
{
  if constexpr (std::is_floating_point_v<T>) {
    return a == b || (std::isnan(a) && std::isnan(b));
  } else {
    return a == b;
  }
}

} // namespace detail

template <typename PropsT>
IteratorSetterParity<PropsT> buildIteratorSetterParity(const folly::dynamic &values)
{
  folly::dynamic nullValues = folly::dynamic::object();
  for (const auto &key : values.keys()) {
    nullValues[key] = nullptr;
  }

  PropsT defaults{};
  auto [classic, iterator] = buildClassicAndIteratorProps(defaults, values);
  auto [clearedClassic, clearedIterator] = buildClassicAndIteratorProps(classic, nullValues);
  return {
      .defaults = std::move(defaults),
      .classic = std::move(classic),
      .iterator = std::move(iterator),
      .clearedClassic = std::move(clearedClassic),
      .clearedIterator = std::move(clearedIterator),
  };
}

} // namespace facebook::react

/*
 * Expects the values given to `buildIteratorSetterParity` to set `field` away
 * from its default, and both paths to agree on `field` after setting and after
 * clearing. `field` may be a member path such as `paragraphAttributes.lineBreak`.
 */
#define EXPECT_ITERATOR_SETTER_PARITY(parity, field)                                                             \
  do {                                                                                                           \
    EXPECT_FALSE(facebook::react::detail::isSamePropValue((parity).classic.field, (parity).defaults.field))      \
        << "The values do not set `" #field "`";                                                                 \
    EXPECT_TRUE(facebook::react::detail::isSamePropValue((parity).classic.field, (parity).iterator.field))       \
        << "The iterator setter sets `" #field "` differently";                                                  \
    EXPECT_TRUE(                                                                                                 \
        facebook::react::detail::isSamePropValue((parity).clearedClassic.field, (parity).clearedIterator.field)) \
        << "The iterator setter clears `" #field "` differently";                                                \
  } while (false)
