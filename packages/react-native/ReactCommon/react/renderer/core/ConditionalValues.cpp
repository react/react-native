/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ConditionalValues.h"

#include <react/featureflags/ReactNativeFeatureFlags.h>

namespace facebook::react {

namespace {

std::optional<MediaFeature> getMediaFeature(const folly::dynamic& name) {
  if (name == "colorScheme") {
    return MediaFeature::ColorScheme;
  }
  return std::nullopt;
}

bool matchesColorScheme(const folly::dynamic& value, ColorScheme colorScheme) {
  if (!value.isString()) {
    return false;
  }
  const auto& name = value.getString();
  return (name == "light" && colorScheme == ColorScheme::Light) ||
      (name == "dark" && colorScheme == ColorScheme::Dark);
}

bool matchesQuery(const folly::dynamic& query, const MediaFeatures& features) {
  if (!query.isObject() || query.empty()) {
    return false;
  }
  for (const auto& [name, value] : query.items()) {
    auto feature = getMediaFeature(name);
    if (!feature) {
      return false;
    }
    switch (*feature) {
      case MediaFeature::ColorScheme:
        if (!matchesColorScheme(value, features.colorScheme)) {
          return false;
        }
        break;
    }
  }
  return true;
}

} // namespace

folly::dynamic resolveConditionalValue(
    const folly::dynamic& conditionalValue,
    const MediaFeatures& features) {
  if (!conditionalValue.isObject()) {
    return nullptr;
  }

  const auto* result = conditionalValue.get_ptr("default");

  const auto* conditions = conditionalValue.get_ptr("conditions");
  if (conditions != nullptr && conditions->isArray()) {
    for (const auto& condition : *conditions) {
      if (!condition.isObject()) {
        continue;
      }
      const auto* query = condition.get_ptr("query");
      const auto* value = condition.get_ptr("value");
      if (query != nullptr && value != nullptr &&
          matchesQuery(*query, features)) {
        result = value;
      }
    }
  }

  return result != nullptr ? *result : nullptr;
}

MediaFeatureSet getMediaFeatureDependencies(
    const folly::dynamic& conditionalValue) {
  const auto* conditions = conditionalValue.isObject()
      ? conditionalValue.get_ptr("conditions")
      : nullptr;
  if (conditions == nullptr || !conditions->isArray()) {
    return 0;
  }

  MediaFeatureSet dependencies = 0;
  for (const auto& condition : *conditions) {
    const auto* query =
        condition.isObject() ? condition.get_ptr("query") : nullptr;
    if (query == nullptr || !query->isObject()) {
      continue;
    }
    for (const auto& name : query->keys()) {
      if (auto feature = getMediaFeature(name)) {
        dependencies |= static_cast<MediaFeatureSet>(*feature);
      }
    }
  }
  return dependencies;
}

// Keep ordinary props in their original representation. Only the definitions
// that outlive the JS call need to be copied out of the runtime.
class ConditionalPropsResolver {
 public:
  static RawProps resolve(
      const RawProps& rawProps,
      folly::dynamic& conditions,
      const ContextContainer* contextContainer,
      std::optional<MediaFeatures>& features) {
    auto resolveValue = [&](const auto& name, folly::dynamic definition) {
      if (!features) {
        features = getMediaFeatures(contextContainer);
      }
      auto& stored = conditions[name];
      stored = std::move(definition);
      return resolveConditionalValue(stored, *features);
    };

    if (const auto* dynamic = rawProps.getDynamic()) {
      auto values = *dynamic;
      values.erase(kHasConditionalValuesPropName);
      for (auto& [name, value] : values.items()) {
        auto* definition =
            value.isObject() ? value.get_ptr(kConditionalValueKey) : nullptr;
        if (definition != nullptr) {
          value = resolveValue(name, std::move(*definition));
        } else {
          conditions.erase(name);
        }
      }
      return RawProps(std::move(values));
    }

    // Make a shallow copy so parsing never mutates the caller's payload.
    auto& runtime = *rawProps.runtime_;
    auto object = rawProps.value_.getObject(runtime);
    auto names = object.getPropertyNames(runtime);
    auto resolved = jsi::Object::create(runtime, jsi::Value::null());
    for (size_t i = 0, count = names.size(runtime); i < count; ++i) {
      auto key = names.getValueAtIndex(runtime, i).getString(runtime);
      auto name = key.utf8(runtime);
      if (name == kHasConditionalValuesPropName) {
        continue;
      }
      auto value = object.getProperty(runtime, key);
      if (value.isUndefined()) {
        continue;
      }
      if (value.isObject()) {
        auto definition =
            value.getObject(runtime).getProperty(runtime, kConditionalValueKey);
        if (!definition.isUndefined()) {
          auto result =
              resolveValue(name, jsi::dynamicFromValue(runtime, definition));
          resolved.setProperty(
              runtime, key, jsi::valueFromDynamic(runtime, result));
          continue;
        }
      }
      conditions.erase(name);
      resolved.setProperty(runtime, key, value);
    }
    return RawProps(runtime, jsi::Value(std::move(resolved)));
  }

  static void
  setValue(RawProps& props, const folly::dynamic& name, folly::dynamic value) {
    if (props.mode_ == RawProps::Mode::Dynamic) {
      props.dynamic_[name] = std::move(value);
    } else {
      auto& runtime = *props.runtime_;
      props.value_.getObject(runtime).setProperty(
          runtime, name.c_str(), jsi::valueFromDynamic(runtime, value));
    }
  }
};

std::optional<ConditionalValuesResolution> resolveConditionalValues(
    const Props* sourceProps,
    const RawProps& rawProps,
    const ContextContainer* contextContainer,
    std::optional<MediaFeatures> mediaFeaturesForRefresh) {
  if (!ReactNativeFeatureFlags::enableConditionalStyleValues()) {
    return std::nullopt;
  }

  const auto* sourceConditionalValues =
      sourceProps != nullptr ? sourceProps->conditionalValues.get() : nullptr;

  // A media change supplies no new styles. Keep the definitions and their
  // dependencies, and send only the resolved values to the props parser.
  if (mediaFeaturesForRefresh && sourceConditionalValues &&
      rawProps.isEmpty()) {
    auto updated =
        std::make_shared<ConditionalValues>(*sourceConditionalValues);
    updated->resolvedFor = *mediaFeaturesForRefresh;
    folly::dynamic values = folly::dynamic::object();
    for (const auto& [name, definition] : updated->values->items()) {
      values[name] = resolveConditionalValue(definition, updated->resolvedFor);
    }
    return ConditionalValuesResolution{
        .rawProps = RawProps(std::move(values)),
        .conditionalValues = std::move(updated)};
  }

  // JavaScript adds the flag to each payload with a conditional value.
  if (!rawProps.hasProperty(kHasConditionalValuesPropName)) {
    if (sourceConditionalValues == nullptr) {
      return std::nullopt;
    }
    // Only a new value for a prop with a conditional value changes something.
    auto isAnyReplaced = false;
    for (const auto& item : sourceConditionalValues->values->items()) {
      if (rawProps.hasProperty(item.first.c_str())) {
        isAnyReplaced = true;
        break;
      }
    }
    if (!isAnyReplaced) {
      return std::nullopt;
    }
  }

  auto conditionalValues = sourceConditionalValues != nullptr
      ? *sourceConditionalValues->values
      : folly::dynamic(folly::dynamic::object());
  std::optional<MediaFeatures> features;
  auto values = ConditionalPropsResolver::resolve(
      rawProps, conditionalValues, contextContainer, features);

  if (conditionalValues.empty()) {
    return ConditionalValuesResolution{
        .rawProps = std::move(values), .conditionalValues = nullptr};
  }

  auto result = std::make_shared<ConditionalValues>();
  if (features) {
    // All values of the props must be resolved for the same media features.
    if (sourceConditionalValues != nullptr &&
        sourceConditionalValues->isOutdatedFor(*features)) {
      for (const auto& item : conditionalValues.items()) {
        if (!values.hasProperty(item.first.c_str())) {
          ConditionalPropsResolver::setValue(
              values,
              item.first,
              resolveConditionalValue(item.second, *features));
        }
      }
    }
    result->resolvedFor = *features;
  } else {
    // Only stored values are left, so `sourceConditionalValues` is not null.
    result->resolvedFor = sourceConditionalValues->resolvedFor;
  }
  for (const auto& item : conditionalValues.items()) {
    result->dependencies |= getMediaFeatureDependencies(item.second);
  }
  result->values =
      std::make_shared<const folly::dynamic>(std::move(conditionalValues));

  return ConditionalValuesResolution{
      .rawProps = std::move(values), .conditionalValues = std::move(result)};
}

} // namespace facebook::react
