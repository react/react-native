/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/UmbrellaGuard.h>

#include <jsi/jsi.h>
#include <react/renderer/core/ReactPrimitives.h>
#include <cstdint>
#include <memory>
#include <optional>
#include <variant>

namespace facebook::react {

class InstanceHandle {
 public:
  using Shared = std::shared_ptr<const InstanceHandle>;

  InstanceHandle(jsi::Runtime &runtime, const jsi::Value &instanceHandle, Tag tag);

  /*
   * Creates an opaque `InstanceHandle` without allocating a `jsi::WeakObject`.
   * Intended for hosts that identify shadow nodes by an integer ID rather than
   * a JavaScript object.
   */
  static Shared createOpaque(Tag tag, uint64_t hostNodeId);

  /*
   * Creates and returns the `instanceHandle`.
   * Returns `null` if the `instanceHandle` is not retained at this moment, or
   * if this handle was created via `createOpaque`.
   */
  jsi::Value getInstanceHandle(jsi::Runtime &runtime) const;

  /*
   * Returns the opaque host node ID if this handle was created via
   * `createOpaque`, or `std::nullopt` for JSI-backed handles.
   */
  std::optional<uint64_t> getOpaqueHostNodeId() const;

  /*
   * Deprecated. Do not use.
   */
  Tag getTag() const;

 private:
  InstanceHandle(Tag tag, uint64_t hostNodeId);

  const std::variant<jsi::WeakObject, uint64_t> handle_; // `jsi::WeakObject` is protected by `jsi::Runtime &`.
  const Tag tag_;
};

} // namespace facebook::react
