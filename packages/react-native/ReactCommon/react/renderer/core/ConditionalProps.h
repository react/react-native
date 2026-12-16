/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/UmbrellaGuard.h>

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <React/Utils.h>
#include <folly/dynamic.h>
#include <react/renderer/core/ConditionalValues.h>
#include <react/renderer/core/Props.h>
#include <react/renderer/core/RawValue.h>

namespace facebook::react {

/*
 * Returns `true` if conditional style values are resolved. They need
 * `enableConditionalStyleValues` and the iterator-setter props path
 * (`enableCppPropsIteratorSetter`); other paths ignore `$conditional`.
 */
bool isConditionalStyleValuesEnabled();

/*
 * Returns the container that holds the `MediaFeaturesStore`: the container of
 * the component descriptor if it has a store, otherwise the container of the
 * parser context. `ShadowNode::clone` passes an empty parser context container
 * when it applies the `setNativeProps` props again.
 */
const ContextContainer *findMediaFeaturesContainer(
    const ContextContainer *descriptorContainer,
    const ContextContainer &contextContainer);

/*
 * The resolved raw value of each conditional prop whose value changed, in the
 * order to apply them.
 */
using ConditionalPropPatches = std::vector<std::pair<std::string, folly::dynamic>>;

/*
 * Removes `$conditional` from the accumulated Android `rawProps` and writes
 * the resolved plain values in its place.
 */
void applyConditionalPatchesToDynamicProps(folly::dynamic &rawProps, const ConditionalPropPatches &patches);

/*
 * Finds the conditional props whose resolved value changes for
 * `mediaFeatures`. Returns the new values as a props patch, and writes the new
 * resolved values to `nextResolved`. Returns `std::nullopt` when no value
 * changes, so the props do not have to be cloned.
 */
std::optional<folly::dynamic> prepareConditionalValuesRefresh(
    const ResolvedConditionalValues &sourceResolved,
    const MediaFeatures &mediaFeatures,
    ResolvedConditionalValues &nextResolved);

/*
 * Sets a copy of `*resolved` as `props.resolvedConditionalValues`. Does
 * nothing if `resolved` is `nullptr`.
 */
void attachResolvedConditionalValues(Props &props, const ResolvedConditionalValues *resolved);

/*
 * Reads the `$conditional` prop and the plain props of one props payload on the
 * iterator-setter path, and merges them with the conditional values of the
 * source props:
 *
 * - An entry in `$conditional` adds or replaces the conditional value of that
 *   prop. An entry without valid conditions applies its default value as a
 *   plain value. An entry that is not an object with a `default` key sets the
 *   prop to `null`.
 * - A plain value (or `null`) for a prop with a conditional value removes the
 *   conditional value.
 * - `$conditional: null` removes all conditional values, and resets the props
 *   that the same payload does not set.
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
   * Reads one prop from `RawProps::forEachItem`. Returns `true` if the prop is
   * `$conditional` (do not set it); returns `false` for a plain prop.
   */
  bool visitProp(std::string_view name, const RawValue &value);

  bool hasChanges() const noexcept;

  /*
   * Stores the merged conditional values in `props.resolvedConditionalValues`,
   * and returns the resolved values to set with `setProp`. New conditional
   * values are resolved for the media features in `contextContainer`.
   */
  ConditionalPropPatches finalize(Props &props, const ContextContainer *contextContainer);

 private:
  struct IncomingProp;
  const ResolvedConditionalValues *sourceResolved_{nullptr};
  const ConditionalValues *sourceValues_{nullptr};
  bool clearedAll_{false};
  std::vector<IncomingProp> incomingProps_;
  std::vector<std::string> replacedPropNames_;
};

} // namespace facebook::react
