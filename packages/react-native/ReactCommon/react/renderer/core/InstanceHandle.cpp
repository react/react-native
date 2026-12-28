/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "InstanceHandle.h"

namespace facebook::react {

InstanceHandle::InstanceHandle(
    jsi::Runtime& runtime,
    const jsi::Value& instanceHandle,
    Tag tag)
    : handle_(
          std::in_place_type<jsi::WeakObject>,
          runtime,
          instanceHandle.asObject(runtime)),
      tag_(tag) {}

InstanceHandle::InstanceHandle(Tag tag, uint64_t hostNodeId)
    : handle_(std::in_place_type<uint64_t>, hostNodeId), tag_(tag) {}

/* static */ InstanceHandle::Shared InstanceHandle::createOpaque(
    Tag tag,
    uint64_t hostNodeId) {
  return Shared(new InstanceHandle(tag, hostNodeId));
}

jsi::Value InstanceHandle::getInstanceHandle(jsi::Runtime& runtime) const {
  if (const auto* weakInstanceHandle = std::get_if<jsi::WeakObject>(&handle_)) {
    return weakInstanceHandle->lock(runtime);
  }
  return jsi::Value::null();
}

std::optional<uint64_t> InstanceHandle::getOpaqueHostNodeId() const {
  if (const auto* hostNodeId = std::get_if<uint64_t>(&handle_)) {
    return *hostNodeId;
  }
  return std::nullopt;
}

Tag InstanceHandle::getTag() const {
  return tag_;
}

} // namespace facebook::react
