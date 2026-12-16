/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/UmbrellaGuard.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <folly/dynamic.h>
#include <react/renderer/core/MediaFeatures.h>
#include <react/renderer/core/Props.h>
#include <react/renderer/core/RawValue.h>

namespace facebook::react {

/*
 * Top-level key in a props payload containing a per-key patch of conditional
 * style definitions keyed by prop name, matching the JS syntax:
 *
 *   {
 *     "$conditional": {
 *       "opacity": {
 *         "default": 1.0,
 *         "@media (prefers-color-scheme: dark)": 0.25
 *       }
 *     }
 *   }
 *
 * Updates merge with existing conditional definitions on `sourceProps`. To
 * remove a single conditional prop, send a plain value (or `null`) for that
 * prop name; to clear all conditional definitions on a node, send
 * `"$conditional": null`.
 */
inline constexpr const char *kConditionalPropsKey = "$conditional";

/*
 * Bitmask of matching conditions on a node. Bit 0 is always 1 (default layer);
 * bit (i + 1) corresponds to `ConditionalValues::conditions[i]`.
 */
using ConditionMask = uint64_t;

inline constexpr size_t kMaxMediaConditions = 63;

struct MediaCondition {
  MediaFeatureSet features{0};
  std::optional<ColorScheme> colorScheme{};

  bool operator==(const MediaCondition &other) const = default;

  bool matches(const MediaFeatures &current) const noexcept
  {
    if (features == 0) {
      return false;
    }
    if (colorScheme.has_value() && current.colorScheme != *colorScheme) {
      return false;
    }
    return true;
  }
};

/*
 * Parses a CSS media query string (for example
 * `"@media (prefers-color-scheme: dark)"` or
 * `"@media(prefers-color-scheme: dark)"`) using the Fabric CSS parser. Returns
 * `std::nullopt` if the syntax is invalid or references an unsupported media
 * feature.
 */
std::optional<MediaCondition> parseMediaCondition(std::string_view query);

/*
 * Immutable compiled conditional style definitions for a single `Props` object.
 * Shared across media feature switches without copying.
 */
struct ConditionalValues {
  struct Entry {
    std::string propName;
    // 0 represents the default value; 1..N index into `conditions`.
    uint16_t conditionIndex{0};
    folly::dynamic rawValue{nullptr};
  };

  MediaFeatureSet dependencies{0};
  std::vector<MediaCondition> conditions;
  // Entries are grouped contiguously by `propName` and ordered from lowest to
  // highest cascade priority (default entry first, followed by conditions).
  std::vector<Entry> entries;

  ConditionMask evaluate(const MediaFeatures &features) const noexcept
  {
    ConditionMask mask = 1ULL;
    for (size_t i = 0; i < conditions.size(); ++i) {
      if (conditions[i].matches(features)) {
        mask |= (1ULL << (i + 1));
      }
    }
    return mask;
  }

  bool containsProp(std::string_view propName) const noexcept
  {
    for (const auto &entry : entries) {
      if (entry.propName == propName) {
        return true;
      }
    }
    return false;
  }

  /*
   * Selects the winning entry index within `[groupStart, groupEnd)` for `mask`,
   * applying last-matching-condition-wins semantics.
   */
  size_t selectWinner(size_t groupStart, size_t groupEnd, ConditionMask mask) const noexcept
  {
    for (size_t j = groupEnd; j-- > groupStart;) {
      if ((mask & (1ULL << entries[j].conditionIndex)) != 0) {
        return j;
      }
    }
    return groupStart;
  }
};

/*
 * Per-`Props` state linking shared `ConditionalValues` to the media features
 * and active condition mask that the `Props` object was resolved for.
 */
struct ConditionalPropsState {
  std::shared_ptr<const ConditionalValues> values;
  MediaFeatures resolvedFor{};
  ConditionMask activeMask{1ULL};

  bool isOutdatedFor(const MediaFeatures &features) const noexcept
  {
    return values != nullptr && (resolvedFor.differences(features) & values->dependencies) != 0;
  }
};

using ConditionalPropPatches = std::vector<std::pair<std::string, folly::dynamic>>;

/*
 * Returns whether conditional style values are active (requires both
 * `enableConditionalStyleValues` and `enableCppPropsIteratorSetter`).
 */
bool isConditionalStyleValuesEnabled();

/*
 * Computes the minimal patch object of conditional props whose winning value
 * changed for `mediaFeatures`, populating `nextState`. Returns `std::nullopt`
 * when no selection changed and cloning can be skipped.
 */
std::optional<folly::dynamic> prepareConditionalValuesRefresh(
    const ConditionalPropsState &sourceState,
    const MediaFeatures &mediaFeatures,
    ConditionalPropsState &nextState);

/*
 * Attaches a copy of `*refreshState` to `props.conditionalPropsState` out of
 * line so `ConcreteComponentDescriptor` templates do not emit `make_shared`.
 */
void attachConditionalRefreshState(Props &props, const ConditionalPropsState *refreshState);

/*
 * Strips `$conditional` from accumulated Android dynamic `rawProps` and writes
 * the resolved plain values in its place.
 */
void applyConditionalPatchesToDynamicProps(folly::dynamic &rawProps, const ConditionalPropPatches &patches);

/*
 * Out-of-line collector used by `ConcreteComponentDescriptor::cloneProps` on
 * the iterator-setter path so conditional bookkeeping is not duplicated across
 * every component template instantiation.
 */
class ConditionalPropsCollector final {
 public:
  explicit ConditionalPropsCollector(const Props *sourceProps);
  ~ConditionalPropsCollector();

  ConditionalPropsCollector(const ConditionalPropsCollector &) = delete;
  ConditionalPropsCollector &operator=(const ConditionalPropsCollector &) = delete;
  ConditionalPropsCollector(ConditionalPropsCollector &&) = delete;
  ConditionalPropsCollector &operator=(ConditionalPropsCollector &&) = delete;

  /*
   * Inspects one prop from `RawProps::forEachItem`. Returns `true` if the prop
   * is `$conditional` and was consumed; otherwise records whether a plain prop
   * replaced an existing conditional prop and returns `false`.
   */
  bool visitProp(std::string_view name, const RawValue &value);

  bool hasChanges() const noexcept;

  /*
   * Merges collected conditional updates onto `props.conditionalPropsState` and
   * returns the resolved `(propName, rawValue)` patches to apply via `setProp`.
   */
  ConditionalPropPatches finalize(Props &props, const ContextContainer *contextContainer);

 private:
  struct IncomingProp;
  const ConditionalPropsState *sourceState_{nullptr};
  const ConditionalValues *sourceValues_{nullptr};
  bool clearedAll_{false};
  std::vector<IncomingProp> incomingProps_;
  std::vector<std::string> replacedPropNames_;
};

} // namespace facebook::react
