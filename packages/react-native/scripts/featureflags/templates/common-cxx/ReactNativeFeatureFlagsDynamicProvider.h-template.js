/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

import type {FeatureFlagDefinitions, FeatureFlagValue} from '../../types';

import {
  DO_NOT_MODIFY_COMMENT,
  getCxxTypeFromDefaultValue,
  getCxxValueFromFollyDynamic,
} from '../../utils';
import signedsource from 'signedsource';

function getFollyDynamicTypeFromDefaultValue(
  defaultValue: FeatureFlagValue,
): string {
  switch (typeof defaultValue) {
    case 'boolean':
      return 'folly::dynamic::BOOL';
    case 'number':
      return 'folly::dynamic::DOUBLE';
    case 'string':
      return 'folly::dynamic::STRING';
    default:
      throw new Error(`Unsupported default value type: ${typeof defaultValue}`);
  }
}

export default function (definitions: FeatureFlagDefinitions): string {
  return signedsource.signFile(`/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * ${signedsource.getSigningToken()}
 */

${DO_NOT_MODIFY_COMMENT}

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <folly/dynamic.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/featureflags/ReactNativeFeatureFlagsProvider.h>

#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace facebook::react {

/**
 * This class is a ReactNativeFeatureFlags provider that takes the values for
 * feature flags from a folly::dynamic object (e.g. from a JSON object), if
 * they are defined. For the flags not defined in the object, it falls back to
 * the base provider, which is ReactNativeFeatureFlagsDefaults unless given.
 *
 * The API is strict about typing. It ignores null values from the
 * folly::dynamic object, but if the key is defined, the value must have the
 * correct type or otherwise throws an exception.
 */
class ReactNativeFeatureFlagsDynamicProvider : public ReactNativeFeatureFlagsProvider {
 private:
  folly::dynamic values_;
  std::unique_ptr<ReactNativeFeatureFlagsProvider> base_;

  static const std::unordered_map<std::string, folly::dynamic::Type>& flagTypes() {
    static const std::unordered_map<std::string, folly::dynamic::Type> flagTypes = {
${Object.entries(definitions.common)
  .map(
    ([flagName, flagConfig]) =>
      `        {"${flagName}", ${getFollyDynamicTypeFromDefaultValue(flagConfig.defaultValue)}},`,
  )
  .join('\n')}
    };
    return flagTypes;
  }

  static const std::unordered_map<std::string, folly::dynamic::Type>& jsOnlyFlagTypes() {
    static const std::unordered_map<std::string, folly::dynamic::Type> jsOnlyFlagTypes = {
${Object.entries(definitions.jsOnly)
  .map(
    ([flagName, flagConfig]) =>
      `        {"${flagName}", ${getFollyDynamicTypeFromDefaultValue(flagConfig.defaultValue)}},`,
  )
  .join('\n')}
    };
    return jsOnlyFlagTypes;
  }

  static std::optional<folly::dynamic::Type> typeOfFlag(const std::string& flagName) {
    if (auto flagType = flagTypes().find(flagName); flagType != flagTypes().end()) {
      return flagType->second;
    }
    if (auto flagType = jsOnlyFlagTypes().find(flagName); flagType != jsOnlyFlagTypes().end()) {
      return flagType->second;
    }
    return std::nullopt;
  }

 public:
  ReactNativeFeatureFlagsDynamicProvider(
      folly::dynamic values,
      std::unique_ptr<ReactNativeFeatureFlagsProvider> base = std::make_unique<ReactNativeFeatureFlagsDefaults>())
      : values_(std::move(values)), base_(std::move(base)) {
    if (!values_.isObject()) {
      throw std::invalid_argument("ReactNativeFeatureFlagsDynamicProvider: values must be an object");
    }
  }

  std::vector<std::string> getUnknownFlagNames() const {
    std::vector<std::string> unknownFlagNames;
    for (const auto& key : values_.keys()) {
      if (!typeOfFlag(key.asString()).has_value()) {
        unknownFlagNames.push_back(key.asString());
      }
    }
    return unknownFlagNames;
  }

  std::vector<std::string> getMistypedFlagNames() const {
    std::vector<std::string> mistypedFlagNames;
    for (const auto& [key, value] : values_.items()) {
      auto flagType = typeOfFlag(key.asString());
      if (!flagType.has_value() || value.isNull()) {
        continue;
      }
      bool isWholeNumberForNumberFlag = *flagType == folly::dynamic::DOUBLE && value.isInt();
      if (value.type() != *flagType && !isWholeNumberForNumberFlag) {
        mistypedFlagNames.push_back(key.asString());
      }
    }
    return mistypedFlagNames;
  }

  ReactNativeFeatureFlagsJsOnlyOverrides jsOnlyFlagOverrides() override {
    auto overrides = base_->jsOnlyFlagOverrides();
    for (const auto& [flagName, flagType] : jsOnlyFlagTypes()) {
      auto value = values_.get_ptr(flagName);
      if (value == nullptr || value->isNull()) {
        continue;
      }
      switch (flagType) {
        case folly::dynamic::BOOL:
          overrides[flagName] = value->getBool();
          break;
        case folly::dynamic::DOUBLE:
          overrides[flagName] = value->isInt() ? static_cast<double>(value->getInt()) : value->getDouble();
          break;
        default:
          overrides[flagName] = value->getString();
      }
    }
    return overrides;
  }

${Object.entries(definitions.common)
  .map(
    ([flagName, flagConfig]) =>
      `  ${getCxxTypeFromDefaultValue(
        flagConfig.defaultValue,
      )} ${flagName}() override {
    auto value = values_["${flagName}"];
    if (!value.isNull()) {
      return ${getCxxValueFromFollyDynamic(flagConfig.defaultValue, 'value')};
    }

    return base_->${flagName}();
  }`,
  )
  .join('\n\n')}
};

} // namespace facebook::react
`);
}
