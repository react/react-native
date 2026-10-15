/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <folly/dynamic.h>
#include <react/renderer/components/view/BinaryPropIds.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#include <react/renderer/core/propsConversions.h>

#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace facebook::react {

/*
 * Writes the Props 2.0 payload into a folly::dynamic object, the counterpart of
 * BinaryPropsWriter. A struct is the object its writeFields overload builds;
 * other values that folly::dynamic cannot hold directly go through their
 * toDynamic overload.
 */
struct DynamicPropsSink {
  folly::dynamic &result;

  template <typename Id, typename T>
  void set(Id propId, const T &value)
  {
    result[std::string(propName(propId))] = toPayload(value);
  }

  /*
   * An enum prop as the string its toString overload gives, an enum field as
   * the string its field's values give.
   */
  template <typename Id, typename E>
  void setEnum(Id propId, const E &value)
  {
    if constexpr (requires { binaryField(propId); }) {
      result[std::string(propName(propId))] = std::string(binaryField(propId).values[binaryEnumValue(value)]);
    } else {
      result[std::string(propName(propId))] = toString(value);
    }
  }

  template <typename Id, typename E>
  void setEnum(Id propId, const std::optional<E> &value)
  {
    result[std::string(propName(propId))] =
        value.has_value() ? folly::dynamic(toString(*value)) : folly::dynamic(nullptr);
  }

  template <typename Id>
  void setPercent(Id propId, float value)
  {
    result[std::string(propName(propId))] = std::to_string(value) + "%";
  }

 private:
  template <typename T>
  static folly::dynamic toPayload(const std::optional<T> &value)
  {
    return value.has_value() ? toPayload(*value) : folly::dynamic(nullptr);
  }

  template <typename T>
  static folly::dynamic toPayload(const std::vector<T> &values)
  {
    if constexpr (requires(DynamicPropsSink &sink, const T &value) { writeFields(sink, value); }) {
      folly::dynamic array = folly::dynamic::array();
      for (const auto &value : values) {
        array.push_back(toPayload(value));
      }
      return array;
    } else if constexpr (std::is_constructible_v<folly::dynamic, const std::vector<T> &>) {
      return values;
    } else {
      return toDynamic(values);
    }
  }

  template <typename T>
  static folly::dynamic toPayload(const T &value)
  {
    if constexpr (requires(DynamicPropsSink &sink) { writeFields(sink, value); }) {
      folly::dynamic object = folly::dynamic::object();
      DynamicPropsSink sink{object};
      writeFields(sink, value);
      return object;
    } else if constexpr (std::is_constructible_v<folly::dynamic, const T &>) {
      return value;
    } else if constexpr (requires { value.toDynamic(); }) {
      return value.toDynamic();
    } else {
      return toDynamic(value);
    }
  }
};

} // namespace facebook::react
