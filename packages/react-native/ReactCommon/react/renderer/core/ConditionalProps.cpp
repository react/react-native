/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ConditionalProps.h"

#include <algorithm>

#include <react/featureflags/ReactNativeFeatureFlags.h>

namespace facebook::react {

struct ConditionalPropsCollector::IncomingProp {
  std::string propName;
  // `true` for an object with a `default` key. Other definitions set the prop
  // to `null`.
  bool isValid{false};
  folly::dynamic defaultValue{nullptr};
  std::vector<std::pair<MediaCondition, folly::dynamic>> conditions;
};

namespace {

uint16_t internCondition(
    std::vector<MediaCondition>& conditions,
    const MediaCondition& condition) {
  for (size_t i = 0; i < conditions.size(); ++i) {
    if (conditions[i] == condition) {
      return static_cast<uint16_t>(i + 1);
    }
  }
  if (conditions.size() >= kMaxMediaConditions) {
    return 0;
  }
  conditions.push_back(condition);
  return static_cast<uint16_t>(conditions.size());
}

bool containsPropName(
    const std::vector<std::string>& names,
    std::string_view target) {
  return std::find(names.begin(), names.end(), target) != names.end();
}

void appendPropGroupFromSource(
    const ConditionalValues& source,
    size_t groupStart,
    size_t groupEnd,
    ConditionalValues& target) {
  for (size_t i = groupStart; i < groupEnd && i < source.entries.size(); ++i) {
    const auto& srcEntry = source.entries[i];
    uint16_t newConditionIndex = 0;
    if (srcEntry.conditionIndex > 0 &&
        srcEntry.conditionIndex <= source.conditions.size()) {
      const auto& cond = source.conditions[srcEntry.conditionIndex - 1];
      newConditionIndex = internCondition(target.conditions, cond);
      if (newConditionIndex == 0) {
        continue;
      }
      target.dependencies |= cond.features;
    }
    target.entries.push_back(
        ConditionalValues::Entry{
            .propName = srcEntry.propName,
            .conditionIndex = newConditionIndex,
            .rawValue = srcEntry.rawValue,
        });
  }
}

template <typename Fn>
void forEachPropGroup(const ConditionalValues& values, const Fn& fn) {
  size_t i = 0;
  while (i < values.entries.size()) {
    const auto& propName = values.entries[i].propName;
    size_t end = i + 1;
    while (end < values.entries.size() &&
           values.entries[end].propName == propName) {
      ++end;
    }
    fn(i, end);
    i = end;
  }
}

} // namespace

bool isConditionalStyleValuesEnabled() {
  return ReactNativeFeatureFlags::enableConditionalStyleValues() &&
      ReactNativeFeatureFlags::enableCppPropsIteratorSetter();
}

const ContextContainer* findMediaFeaturesContainer(
    const ContextContainer* descriptorContainer,
    const ContextContainer& contextContainer) {
  if (descriptorContainer != nullptr &&
      descriptorContainer
          ->find<std::shared_ptr<MediaFeaturesStore>>(kMediaFeaturesStoreKey)
          .has_value()) {
    return descriptorContainer;
  }
  return &contextContainer;
}

std::optional<folly::dynamic> prepareConditionalValuesRefresh(
    const ResolvedConditionalValues& sourceResolved,
    const MediaFeatures& mediaFeatures,
    ResolvedConditionalValues& nextResolved) {
  if (!isConditionalStyleValuesEnabled() ||
      !sourceResolved.isOutdatedFor(mediaFeatures)) {
    return std::nullopt;
  }

  const auto& values = *sourceResolved.values;
  const ConditionMask activeMask = values.evaluate(mediaFeatures);
  if (activeMask == sourceResolved.activeMask) {
    return std::nullopt;
  }

  folly::dynamic patch = folly::dynamic::object();
  forEachPropGroup(values, [&](size_t start, size_t end) {
    const size_t oldWinner =
        values.selectWinner(start, end, sourceResolved.activeMask);
    const size_t newWinner = values.selectWinner(start, end, activeMask);
    if (oldWinner != newWinner) {
      const auto& entry = values.entries[newWinner];
      patch[entry.propName] = entry.rawValue;
    }
  });

  if (patch.empty()) {
    return std::nullopt;
  }

  nextResolved = ResolvedConditionalValues{
      .values = sourceResolved.values,
      .resolvedFor = mediaFeatures,
      .activeMask = activeMask,
  };
  return patch;
}

void attachResolvedConditionalValues(
    Props& props,
    const ResolvedConditionalValues* resolved) {
  if (resolved != nullptr) {
    props.resolvedConditionalValues =
        std::make_shared<const ResolvedConditionalValues>(*resolved);
  }
}

void applyConditionalPatchesToDynamicProps(
    folly::dynamic& rawProps,
    const ConditionalPropPatches& patches) {
  if (!rawProps.isObject()) {
    return;
  }
  rawProps.erase(kConditionalPropsKey);
  for (const auto& [propName, rawValue] : patches) {
    rawProps[propName] = rawValue;
  }
}

ConditionalPropsCollector::ConditionalPropsCollector(const Props* sourceProps)
    : sourceResolved_(
          sourceProps != nullptr ? sourceProps->resolvedConditionalValues.get()
                                 : nullptr),
      sourceValues_(
          sourceResolved_ != nullptr ? sourceResolved_->values.get()
                                     : nullptr) {}

ConditionalPropsCollector::~ConditionalPropsCollector() = default;

bool ConditionalPropsCollector::visitProp(
    std::string_view name,
    const RawValue& value) {
  if (name == kConditionalPropsKey) {
    if (!value.hasValue()) {
      clearedAll_ = true;
      incomingProps_.clear();
      return true;
    }

    clearedAll_ = false;
    value.forEachEntry([&](std::string_view propName,
                           const RawValue& propDefinition) {
      IncomingProp incoming{};
      incoming.propName = std::string(propName);
      bool hasDefault = false;
      const bool isObject = propDefinition.forEachEntry(
          [&](std::string_view conditionKey, const RawValue& conditionValue) {
            if (conditionKey == "default") {
              hasDefault = true;
              incoming.defaultValue =
                  static_cast<folly::dynamic>(conditionValue);
              return;
            }
            if (auto parsed = parseMediaCondition(conditionKey);
                parsed.has_value()) {
              incoming.conditions.emplace_back(
                  *parsed, static_cast<folly::dynamic>(conditionValue));
            }
          });
      incoming.isValid = isObject && hasDefault;
      incomingProps_.push_back(std::move(incoming));
    });
    return true;
  }
  if (sourceValues_ != nullptr && sourceValues_->containsProp(name)) {
    replacedPropNames_.emplace_back(name);
  }
  return false;
}

bool ConditionalPropsCollector::hasChanges() const noexcept {
  return clearedAll_ || !incomingProps_.empty() || !replacedPropNames_.empty();
}

ConditionalPropPatches ConditionalPropsCollector::finalize(
    Props& props,
    const ContextContainer* contextContainer) {
  ConditionalPropPatches patches;

  // Clearing `$conditional` to null drops all stored conditional definitions
  // and resets any conditional props not replaced by a plain value in the same
  // update.
  if (clearedAll_) {
    if (sourceValues_ != nullptr) {
      forEachPropGroup(*sourceValues_, [&](size_t start, size_t /*end*/) {
        const auto& propName = sourceValues_->entries[start].propName;
        if (!containsPropName(replacedPropNames_, propName)) {
          patches.emplace_back(propName, nullptr);
        }
      });
    }
    props.resolvedConditionalValues = nullptr;
    return patches;
  }

  auto hasIncomingProp = [&](std::string_view propName) {
    for (const auto& incoming : incomingProps_) {
      if (incoming.propName == propName) {
        return true;
      }
    }
    return false;
  };

  auto merged = std::make_shared<ConditionalValues>();

  if (sourceValues_ != nullptr) {
    forEachPropGroup(*sourceValues_, [&](size_t start, size_t end) {
      const auto& propName = sourceValues_->entries[start].propName;
      if (containsPropName(replacedPropNames_, propName) ||
          hasIncomingProp(propName)) {
        return;
      }
      appendPropGroupFromSource(*sourceValues_, start, end, *merged);
    });
  }

  const size_t keptEntriesCount = merged->entries.size();

  for (const auto& incoming : incomingProps_) {
    if (!incoming.isValid) {
      patches.emplace_back(incoming.propName, nullptr);
      continue;
    }
    if (incoming.conditions.empty()) {
      patches.emplace_back(incoming.propName, incoming.defaultValue);
      continue;
    }

    const size_t groupStart = merged->entries.size();
    merged->entries.push_back(
        ConditionalValues::Entry{
            .propName = incoming.propName,
            .conditionIndex = 0,
            .rawValue = incoming.defaultValue,
        });

    bool addedCondition = false;
    for (const auto& [condition, value] : incoming.conditions) {
      const uint16_t condIndex = internCondition(merged->conditions, condition);
      if (condIndex == 0) {
        continue;
      }
      merged->dependencies |= condition.features;
      merged->entries.push_back(
          ConditionalValues::Entry{
              .propName = incoming.propName,
              .conditionIndex = condIndex,
              .rawValue = value,
          });
      addedCondition = true;
    }

    if (!addedCondition) {
      patches.emplace_back(
          incoming.propName, std::move(merged->entries[groupStart].rawValue));
      merged->entries.resize(groupStart);
    }
  }

  if (merged->entries.empty()) {
    props.resolvedConditionalValues = nullptr;
    return patches;
  }

  const bool hasIncoming = !incomingProps_.empty();
  const MediaFeatures targetFeatures = hasIncoming
      ? getMediaFeatures(contextContainer)
      : sourceResolved_->resolvedFor;
  const ConditionMask activeMask = merged->evaluate(targetFeatures);

  // If kept props were resolved for different media features, refresh only
  // those whose winning entry changed under `targetFeatures`.
  const bool shouldCheckKeptProps = hasIncoming && sourceResolved_ != nullptr &&
      sourceResolved_->isOutdatedFor(targetFeatures);
  const ConditionMask previousMaskInMerged = shouldCheckKeptProps
      ? merged->evaluate(sourceResolved_->resolvedFor)
      : activeMask;

  forEachPropGroup(*merged, [&](size_t start, size_t end) {
    const bool isNewlyAdded = start >= keptEntriesCount;
    const size_t newWinner = merged->selectWinner(start, end, activeMask);
    if (isNewlyAdded) {
      const auto& winner = merged->entries[newWinner];
      patches.emplace_back(winner.propName, winner.rawValue);
      return;
    }

    if (shouldCheckKeptProps) {
      const size_t oldWinner =
          merged->selectWinner(start, end, previousMaskInMerged);
      if (oldWinner != newWinner) {
        const auto& winner = merged->entries[newWinner];
        patches.emplace_back(winner.propName, winner.rawValue);
      }
    }
  });

  props.resolvedConditionalValues =
      std::make_shared<const ResolvedConditionalValues>(
          ResolvedConditionalValues{
              .values = std::move(merged),
              .resolvedFor = targetFeatures,
              .activeMask = activeMask,
          });

  return patches;
}

} // namespace facebook::react
