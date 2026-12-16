/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/UmbrellaGuard.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <folly/dynamic.h>
#include <react/renderer/core/MediaFeatures.h>

namespace facebook::react {

/*
 * The top-level prop of a props payload that holds the conditional style
 * values, by prop name, in the JavaScript syntax:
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
 * A prop with a conditional value is not sent as a plain prop. The `default`
 * key is required: the prop gets no value (`null`) from a definition without
 * it. The default value is part of the definition, because Android without
 * Props 2.0 needs the raw value to change a view back to its default.
 */
inline constexpr const char *kConditionalPropsKey = "$conditional";

/*
 * The conditions of a node that match, as bits. Bit 0 (the default value) is
 * always set; bit `i + 1` is `ConditionalValues::conditions[i]`.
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
 * Parses a media query, such as `"@media (prefers-color-scheme: dark)"` or
 * `"@media(prefers-color-scheme: dark)"`, with the CSS parser. Names are
 * case-insensitive. Returns `std::nullopt` if the syntax is invalid or the
 * query reads an unsupported media feature.
 */
std::optional<MediaCondition> parseMediaCondition(std::string_view query);

/*
 * The parsed conditional style values of a `Props` object. Immutable, so
 * `Props` objects share it across media feature changes.
 */
struct ConditionalValues {
  struct Entry {
    std::string propName;
    // 0 is the default value; 1..N index into `conditions` (plus one).
    uint16_t conditionIndex{0};
    folly::dynamic rawValue{nullptr};
  };

  MediaFeatureSet dependencies{0};
  // Each condition is stored once, also when several props use it.
  std::vector<MediaCondition> conditions;
  // The entries of a prop are next to each other: the default value first,
  // then the conditions in declaration order (the last one has priority).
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
   * Returns the index of the winning entry in `[groupStart, groupEnd)` for
   * `mask`: the last entry whose condition matches, or `groupStart` (the
   * default value).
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
 * The resolved conditional values of one `Props` object: its shared
 * `ConditionalValues`, and the media features and conditions that its prop
 * values were resolved for.
 */
struct ResolvedConditionalValues {
  std::shared_ptr<const ConditionalValues> values;
  MediaFeatures resolvedFor{};
  ConditionMask activeMask{1ULL};

  bool isOutdatedFor(const MediaFeatures &features) const noexcept
  {
    return values != nullptr && (resolvedFor.differences(features) & values->dependencies) != 0;
  }
};

} // namespace facebook::react
