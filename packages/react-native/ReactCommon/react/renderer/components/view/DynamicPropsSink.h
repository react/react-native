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
#include <span>
#include <stdexcept>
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
  // The struct whose fields this sink writes; null when it writes props.
  const BinaryStructDescriptor *layout{};

  template <typename Id, typename T>
  void set(Id id, const T &value)
  {
    result[key(id)] = toPayload(value);
  }

  /*
   * An enum prop as the string its toString overload gives, an enum field as
   * the string its layout gives.
   */
  template <typename Id, typename E>
  void setEnum(Id id, const E &value)
  {
    if constexpr (requires { propName(id); }) {
      result[key(id)] = toString(value);
    } else {
      result[key(id)] = std::string(enumValues(field(id).value)[binaryEnumValue(value)]);
    }
  }

  template <typename Id, typename E>
  void setEnum(Id id, const std::optional<E> &value)
  {
    result[key(id)] = value.has_value() ? folly::dynamic(toString(*value)) : folly::dynamic(nullptr);
  }

  template <typename Id>
  void setPercent(Id id, float value)
  {
    result[key(id)] = std::to_string(value) + "%";
  }

 private:
  template <typename Id>
  std::string key(Id id) const
  {
    if constexpr (requires { propName(id); }) {
      return std::string(propName(id));
    } else {
      return std::string(field(id).name);
    }
  }

  template <typename Id>
  const BinaryStructField &field(Id id) const
  {
    for (const auto &entry : layout->fields) {
      if (entry.id == static_cast<int32_t>(id)) {
        return entry;
      }
    }
    throw std::invalid_argument("Unknown binary struct field");
  }

  // An enum, or the enum arm of a union.
  static std::span<const std::string_view> enumValues(const BinaryValueDescriptor &value)
  {
    if (value.kind == BinaryValueKind::Union) {
      for (const auto &arm : value.arms) {
        if (arm.kind == BinaryValueKind::Enum) {
          return arm.values;
        }
      }
    }
    return value.values;
  }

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
    if constexpr (std::is_constructible_v<folly::dynamic, const T &>) {
      return value;
    } else if constexpr (requires(DynamicPropsSink &sink) { writeFields(sink, value); }) {
      folly::dynamic object = folly::dynamic::object();
      DynamicPropsSink sink{object, &binaryStructDescriptor(std::type_identity<T>{})};
      writeFields(sink, value);
      return object;
    } else if constexpr (requires { value.toDynamic(); }) {
      return value.toDynamic();
    } else {
      return toDynamic(value);
    }
  }
};

} // namespace facebook::react
