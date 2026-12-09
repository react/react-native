/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ElementProps.h"

#include <react/renderer/components/view/ElementShadowNode.h>
#include <react/renderer/core/propsConversions.h>
#include <react/renderer/debug/debugStringConvertibleUtils.h>

#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>

namespace facebook::react {

namespace {

// Never destroyed, so names stay valid for the life of the process
struct TagNameTable {
  std::mutex mutex;
  // A deque keeps each name at a fixed address as names are added
  std::deque<std::string> names;
  std::unordered_map<std::string_view, uint32_t> ids;
};

TagNameTable& tagNameTable() {
  static auto* table = new TagNameTable();
  return *table;
}

} // namespace

ElementTagName::ElementTagName(std::string_view name) {
  if (name.empty()) {
    return;
  }
  // Looks the name up in this thread's copy of the table first, so that
  // parsing a name the thread has seen before takes no lock
  thread_local std::unordered_map<std::string_view, uint32_t> knownIds;
  if (auto it = knownIds.find(name); it != knownIds.end()) {
    id_ = it->second;
    return;
  }
  auto& table = tagNameTable();
  std::lock_guard lock(table.mutex);
  auto it = table.ids.find(name);
  if (it == table.ids.end()) {
    const auto& storedName = table.names.emplace_back(name);
    it =
        table.ids.emplace(storedName, static_cast<uint32_t>(table.names.size()))
            .first;
  }
  id_ = it->second;
  knownIds.emplace(it->first, id_);
}

std::string_view ElementTagName::view() const {
  if (id_ == 0) {
    return {};
  }
  auto& table = tagNameTable();
  std::lock_guard lock(table.mutex);
  return table.names[id_ - 1];
}

void fromRawValue(
    const PropsParserContext& /*context*/,
    const RawValue& value,
    ElementTagName& result) {
  result = value.hasType<std::string>()
      ? ElementTagName(static_cast<std::string>(value))
      : ElementTagName();
}

ElementProps::ElementProps(
    const PropsParserContext& context,
    const ElementProps& sourceProps,
    const RawProps& rawProps)
    : ViewProps(context, sourceProps, rawProps),
      nodeName(convertRawProp(
          context,
          rawProps,
          "nodeName",
          sourceProps.nodeName,
          {})) {}

void ElementProps::setProp(
    const PropsParserContext& context,
    RawPropsPropNameHash hash,
    const char* propName,
    const RawValue& value) {
  ViewProps::setProp(context, hash, propName, value);

  static auto defaults = ElementProps{};

  switch (hash) { RAW_SET_PROP_SWITCH_CASE_BASIC(nodeName); }
}

std::optional<std::string_view> ElementProps::getTagName() const {
  return nodeName.view();
}

#ifdef RN_SERIALIZABLE_STATE
// Sends `element`'s prop updates to Android as a diff of `View`'s props, as
// `View` does under `enablePropsUpdateReconciliationAndroid`. The diff leaves
// out `nodeName`, which the native view does not use, so Debug builds log a
// props diff validation error when an element's `nodeName` changes in place.
ComponentName ElementProps::getDiffPropsImplementationTarget() const {
  return ElementComponentName;
}
#endif

#if RN_DEBUG_STRING_CONVERTIBLE
SharedDebugStringConvertibleList ElementProps::getDebugProps() const {
  auto debugProps = ViewProps::getDebugProps();
  debugProps.push_back(debugStringConvertibleItem(
      "nodeName", std::string(nodeName.view()), std::string{}));
  return debugProps;
}
#endif

} // namespace facebook::react
