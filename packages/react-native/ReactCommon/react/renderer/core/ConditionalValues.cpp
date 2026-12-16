/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ConditionalValues.h"

#include <algorithm>

#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/renderer/css/CSSSyntaxParser.h>
#include <react/utils/iequals.h>

namespace facebook::react {

struct ConditionalPropsCollector::IncomingProp {
  std::string propName;
  bool isValidObject{false};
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

std::optional<MediaCondition> parseMediaFeatureBlock(
    CSSSyntaxParser& blockParser) {
  const auto featureName = blockParser.consumeComponentValue<std::string_view>(
      CSSDelimiter::OptionalWhitespace,
      [](const CSSPreservedToken& token) -> std::string_view {
        if (token.type() == CSSTokenType::Ident) {
          return token.stringValue();
        }
        return {};
      });
  if (featureName.empty()) {
    return std::nullopt;
  }

  const bool hasColon = blockParser.consumeComponentValue<bool>(
      CSSDelimiter::OptionalWhitespace,
      [](const CSSPreservedToken& token) -> bool {
        return token.type() == CSSTokenType::Delim &&
            token.stringValue() == ":";
      });
  if (!hasColon) {
    return std::nullopt;
  }

  const auto featureValue = blockParser.consumeComponentValue<std::string_view>(
      CSSDelimiter::OptionalWhitespace,
      [](const CSSPreservedToken& token) -> std::string_view {
        if (token.type() == CSSTokenType::Ident) {
          return token.stringValue();
        }
        return {};
      });
  if (featureValue.empty()) {
    return std::nullopt;
  }

  if (iequals(featureName, "prefers-color-scheme")) {
    MediaCondition condition{};
    condition.features |=
        static_cast<MediaFeatureSet>(MediaFeature::ColorScheme);
    if (iequals(featureValue, "light")) {
      condition.colorScheme = ColorScheme::Light;
      return condition;
    }
    if (iequals(featureValue, "dark")) {
      condition.colorScheme = ColorScheme::Dark;
      return condition;
    }
    return std::nullopt;
  }

  return std::nullopt;
}

} // namespace

std::optional<MediaCondition> parseMediaCondition(std::string_view query) {
  CSSSyntaxParser parser(query);

  const bool hasAt = parser.consumeComponentValue<bool>(
      CSSDelimiter::OptionalWhitespace,
      [](const CSSPreservedToken& token) -> bool {
        return token.type() == CSSTokenType::Delim &&
            token.stringValue() == "@";
      });
  if (!hasAt) {
    return std::nullopt;
  }

  // Handle `@media(...)` where `media(` is tokenized as a CSS Function token.
  auto condition = parser.consumeComponentValue<std::optional<MediaCondition>>(
      CSSDelimiter::None,
      [](const CSSFunctionBlock& func,
         CSSSyntaxParser& blockParser) -> std::optional<MediaCondition> {
        if (!iequals(func.name, "media")) {
          return std::nullopt;
        }
        return parseMediaFeatureBlock(blockParser);
      });

  // Otherwise handle `@media (...)` where `media` is an Ident followed by a
  // parenthesized simple block.
  if (!condition.has_value()) {
    const bool hasMediaIdent = parser.consumeComponentValue<bool>(
        CSSDelimiter::None, [](const CSSPreservedToken& token) -> bool {
          return token.type() == CSSTokenType::Ident &&
              iequals(token.stringValue(), "media");
        });
    if (!hasMediaIdent) {
      return std::nullopt;
    }

    condition = parser.consumeComponentValue<std::optional<MediaCondition>>(
        CSSDelimiter::OptionalWhitespace,
        [](const CSSSimpleBlock& block,
           CSSSyntaxParser& blockParser) -> std::optional<MediaCondition> {
          if (block.openBracketType != CSSTokenType::OpenParen) {
            return std::nullopt;
          }
          return parseMediaFeatureBlock(blockParser);
        });
  }

  if (!condition.has_value()) {
    return std::nullopt;
  }

  parser.consumeWhitespace();
  if (!parser.isFinished()) {
    return std::nullopt;
  }

  return condition;
}

bool isConditionalStyleValuesEnabled() {
  return ReactNativeFeatureFlags::enableConditionalStyleValues() &&
      ReactNativeFeatureFlags::enableCppPropsIteratorSetter();
}

std::optional<folly::dynamic> prepareConditionalValuesRefresh(
    const ConditionalPropsState& sourceState,
    const MediaFeatures& mediaFeatures,
    ConditionalPropsState& nextState) {
  if (!isConditionalStyleValuesEnabled()) {
    return std::nullopt;
  }

  if (!sourceState.isOutdatedFor(mediaFeatures)) {
    return std::nullopt;
  }

  const auto& values = *sourceState.values;
  const ConditionMask newMask = values.evaluate(mediaFeatures);
  if (newMask == sourceState.activeMask) {
    return std::nullopt;
  }

  folly::dynamic patch = folly::dynamic::object();
  forEachPropGroup(values, [&](size_t start, size_t end) {
    const size_t oldWinner =
        values.selectWinner(start, end, sourceState.activeMask);
    const size_t newWinner = values.selectWinner(start, end, newMask);
    if (oldWinner != newWinner) {
      const auto& entry = values.entries[newWinner];
      patch[entry.propName] = entry.rawValue;
    }
  });

  if (patch.empty()) {
    return std::nullopt;
  }

  nextState = ConditionalPropsState{
      .values = sourceState.values,
      .resolvedFor = mediaFeatures,
      .activeMask = newMask,
  };
  return patch;
}

void attachConditionalRefreshState(
    Props& props,
    const ConditionalPropsState* refreshState) {
  if (refreshState != nullptr) {
    props.conditionalPropsState =
        std::make_shared<const ConditionalPropsState>(*refreshState);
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
    : sourceState_(
          sourceProps != nullptr ? sourceProps->conditionalPropsState.get()
                                 : nullptr),
      sourceValues_(
          sourceState_ != nullptr ? sourceState_->values.get() : nullptr) {}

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
      incoming.isValidObject = propDefinition.forEachEntry(
          [&](std::string_view conditionKey, const RawValue& conditionValue) {
            if (conditionKey == "default") {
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
    props.conditionalPropsState = nullptr;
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
    if (!incoming.isValidObject) {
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
    props.conditionalPropsState = nullptr;
    return patches;
  }

  const bool hasIncoming = !incomingProps_.empty();
  const MediaFeatures targetFeatures = hasIncoming
      ? getMediaFeatures(contextContainer)
      : sourceState_->resolvedFor;
  const ConditionMask activeMask = merged->evaluate(targetFeatures);

  // If kept props were resolved for different media features, refresh only
  // those whose winning entry changed under `targetFeatures`.
  const bool shouldCheckKeptProps = hasIncoming && sourceState_ != nullptr &&
      sourceState_->isOutdatedFor(targetFeatures);
  const ConditionMask previousMaskInMerged = shouldCheckKeptProps
      ? merged->evaluate(sourceState_->resolvedFor)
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

  props.conditionalPropsState =
      std::make_shared<const ConditionalPropsState>(ConditionalPropsState{
          .values = std::move(merged),
          .resolvedFor = targetFeatures,
          .activeMask = activeMask,
      });

  return patches;
}

} // namespace facebook::react
