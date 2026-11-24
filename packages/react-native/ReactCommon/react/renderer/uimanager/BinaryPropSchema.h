/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#if defined(ANDROID) && defined(RN_SERIALIZABLE_STATE)

#include <folly/dynamic.h>
#include <react/renderer/componentregistry/ComponentDescriptorRegistry.h>
#include <react/renderer/core/BinaryPropNames.h>
#include <react/renderer/core/PropsParserContext.h>
#include <react/renderer/core/RawProps.h>

namespace facebook::react {

inline folly::dynamic binaryValueSchema(const BinaryValueDescriptor &value)
{
  folly::dynamic result = folly::dynamic::object("version", 1)("kind", static_cast<int>(value.kind));
  if (value.preservePercentPrecision)
    result["preservePercentPrecision"] = true;
  if (value.structure) {
    folly::dynamic fields = folly::dynamic::array();
    for (const auto &field : value.structure->fields) {
      fields.push_back(
          folly::dynamic::object("id", field.id)("name", std::string(field.name))("optional", field.optional)(
              "value", binaryValueSchema(field.value)));
    }
    result["fields"] = std::move(fields);
  }
  if (value.element)
    result["element"] = binaryValueSchema(*value.element);
  if (!value.arms.empty()) {
    folly::dynamic arms = folly::dynamic::array();
    for (const auto &arm : value.arms)
      arms.push_back(binaryValueSchema(arm));
    result["arms"] = std::move(arms);
  }
  if (value.kind == BinaryValueKind::Enum) {
    folly::dynamic values = folly::dynamic::array();
    for (auto item : value.values)
      values.push_back(std::string(item));
    for (auto item : value.numericValues)
      values.push_back(item);
    result["values"] = std::move(values);
  }
  return result;
}

inline folly::dynamic binaryPropSchema(const BinaryPropName &prop)
{
  folly::dynamic values = folly::dynamic::array();
  for (auto value : prop.values) {
    values.push_back(std::string(value));
  }
  folly::dynamic result = folly::dynamic::object("name", std::string(prop.name))("values", std::move(values));
  if (prop.layout)
    result["layout"] = binaryValueSchema(*prop.layout);
  return result;
}
inline folly::dynamic binaryComponentSchema(
    const ComponentDescriptorRegistry &registry,
    const std::string &componentName,
    const ContextContainer &contextContainer)
{
  folly::dynamic schema = folly::dynamic::object();
  const auto &descriptor = registry.at(componentName);
  auto props = descriptor.cloneProps(PropsParserContext{0, contextContainer}, nullptr, RawProps{});
  auto names = props->getBinaryPropNames();
  if (names == nullptr) {
    return schema;
  }
  for (int32_t id = 512;; ++id) {
    auto prop = names(id);
    if (prop.name.empty()) {
      break;
    }
    schema[std::to_string(id)] = binaryPropSchema(prop);
  }
  return schema;
}

} // namespace facebook::react

#endif
