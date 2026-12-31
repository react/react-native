/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/UmbrellaGuard.h>

#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/core/PropsParserContext.h>
#include <react/renderer/core/RawValue.h>

#include <cstdint>
#include <optional>
#include <string_view>

namespace facebook::react {

/*
 * A tag name, interned: each distinct name is stored once and never freed, and
 * props hold a 4-byte id, which fits in the padding at the end of `ViewProps`
 * on 64-bit targets and copies like an integer. Names are expected to come
 * from a bounded set, such as a catalog of tags.
 */
class ElementTagName final {
 public:
  ElementTagName() = default;
  explicit ElementTagName(std::string_view name);

  // The name, or an empty view when unset
  std::string_view view() const;

  bool operator==(const ElementTagName &other) const = default;

 private:
  uint32_t id_{0};
};

void fromRawValue(const PropsParserContext &context, const RawValue &value, ElementTagName &result);

/*
 * Props of the `element` component: `View`'s props and the tag name the
 * element was authored with, which DOM APIs report as its `tagName` and
 * `nodeName`. An element without `nodeName` reports an empty name.
 *
 * A component that needs more than `View`'s props should extend `element` in
 * C++ rather than wrap it in a JavaScript component: one prop of its own can
 * stand for several `View` props, which JavaScript then neither builds nor
 * diffs (CustomElementCards-benchmark-itest.js measures this). Its props
 * derive from `ElementProps`, with a parsing constructor and a `setProp` that
 * calls `ElementProps::setProp` first, and its shadow node is an
 * `AbstractViewShadowNode` with its own name, which keeps `View`'s
 * flattening. On Android its prop updates are sent as raw props unless it
 * overrides `getDiffPropsImplementationTarget()` to return its own name and
 * `getDiffProps()` to add its props.
 */
class ElementProps : public ViewProps {
 public:
  ElementProps() = default;
  ElementProps(const PropsParserContext &context, const ElementProps &sourceProps, const RawProps &rawProps);

  void
  setProp(const PropsParserContext &context, RawPropsPropNameHash hash, const char *propName, const RawValue &value);

  std::optional<std::string_view> getTagName() const override;

#ifdef RN_SERIALIZABLE_STATE
  ComponentName getDiffPropsImplementationTarget() const override;
#endif

#if RN_DEBUG_STRING_CONVERTIBLE
  SharedDebugStringConvertibleList getDebugProps() const override;
#endif

#pragma mark - Props

  ElementTagName nodeName{};
};

} // namespace facebook::react
