/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ComponentDescriptor.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

#include <react/utils/ContextContainer.h>

namespace facebook::react {

namespace {

bool isPrimitive(const jsi::Value& value) {
  return value.isUndefined() || value.isNull() || value.isBool() ||
      value.isNumber() || value.isString();
}

} // namespace

ComponentDescriptor::ComponentDescriptor(
    const ComponentDescriptorParameters& parameters,
    RawPropsParser&& rawPropsParser)
    : eventDispatcher_(parameters.eventDispatcher),
      contextContainer_(parameters.contextContainer),
      flavor_(parameters.flavor),
      rawPropsParser_(std::move(rawPropsParser)) {}

const std::shared_ptr<const ContextContainer>&
ComponentDescriptor::getContextContainer() const {
  return contextContainer_;
}

bool ComponentDescriptor::readSharedPropsEntries(
    SurfaceId surfaceId,
    const RawProps& rawProps,
    std::vector<RawProps::JsiEntry>& entries,
    SharedPropsKey& key) {
  auto& runtime = *rawProps.runtime_;
  auto object = rawProps.value_.asObject(runtime);
  auto names = object.getPropertyNames(runtime);
  auto count = names.size(runtime);
  entries.reserve(count);

  bool primitive = true;
  for (size_t i = 0; i < count; i++) {
    auto name = names.getValueAtIndex(runtime, i).getString(runtime);
    auto value = object.getProperty(runtime, name);
    primitive = primitive && isPrimitive(value);
    entries.push_back({.name = name.utf8(runtime), .value = std::move(value)});
  }
  if (!primitive) {
    return false;
  }

  auto append = [&key](const void* bytes, size_t size) {
    if (size > key.bytes.size() - key.size) {
      return false;
    }
    std::memcpy(key.bytes.data() + key.size, bytes, size);
    key.size += size;
    return true;
  };
  auto appendString = [&append](std::string_view string) {
    auto size = static_cast<uint32_t>(string.size());
    return append(&size, sizeof(size)) && append(string.data(), string.size());
  };

  // Parsing reads the surface from `PropsParserContext`, so `Props` are shared
  // only within a surface
  append(&surfaceId, sizeof(surfaceId));
  for (const auto& entry : entries) {
    const auto& value = entry.value;
    bool appended = appendString(entry.name);
    // Tell `undefined` from `null`: on Android, `Props::rawProps` omits
    // properties whose value is `undefined`
    if (value.isUndefined()) {
      appended = appended && append("u", 1);
    } else if (value.isNull()) {
      appended = appended && append("n", 1);
    } else if (value.isBool()) {
      appended = appended && append(value.getBool() ? "t" : "f", 1);
    } else if (value.isNumber()) {
      double number = value.getNumber();
      appended = appended && append("d", 1) && append(&number, sizeof(number));
    } else {
      appended = appended && append("s", 1) &&
          appendString(value.getString(runtime).utf8(runtime));
    }
    if (!appended) {
      return false;
    }
  }
  return true;
}

Props::Shared ComponentDescriptor::SharedPropsTable::find(
    std::string_view key) const {
  std::lock_guard lock(mutex_);
  auto it = entries_.find(key);
  return it != entries_.end() ? it->second.lock() : nullptr;
}

Props::Shared ComponentDescriptor::SharedPropsTable::insert(
    std::string_view key,
    Props::Shared props) {
  std::lock_guard lock(mutex_);
  if (auto it = entries_.find(key); it != entries_.end()) {
    if (auto existing = it->second.lock()) {
      return existing;
    }
    it->second = props;
    return props;
  }
  entries_.emplace(std::string(key), props);

  // Remove the entries of released `Props` once the table has doubled since
  // the last sweep, which keeps the cost of sweeping constant per insertion
  if (entries_.size() >= sweepThreshold_) {
    std::erase_if(
        entries_, [](const auto& entry) { return entry.second.expired(); });
    sweepThreshold_ = std::max(kMinSweepThreshold, 2 * entries_.size());
  }
  return props;
}

size_t ComponentDescriptor::SharedPropsTable::size() const {
  std::lock_guard lock(mutex_);
  return entries_.size();
}

} // namespace facebook::react
