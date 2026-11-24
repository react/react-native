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

inline folly::dynamic binaryPropSchema(const BinaryPropName& prop) {
  folly::dynamic values = folly::dynamic::array();
  for (auto value : prop.values) {
    values.push_back(std::string(value));
  }
  folly::dynamic fields = folly::dynamic::array();
  for (const auto& field : prop.fields) {
    fields.push_back(binaryPropSchema(field));
  }
  return folly::dynamic::object("name", std::string(prop.name))(
      "values", std::move(values))("fields", std::move(fields));
}
inline folly::dynamic binaryComponentSchema(
    const ComponentDescriptorRegistry& registry,
    const std::string& componentName,
    const ContextContainer& contextContainer) {
  folly::dynamic schema = folly::dynamic::object();
  const auto& descriptor = registry.at(componentName);
  auto props = descriptor.cloneProps(
      PropsParserContext{0, contextContainer}, nullptr, RawProps{});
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
