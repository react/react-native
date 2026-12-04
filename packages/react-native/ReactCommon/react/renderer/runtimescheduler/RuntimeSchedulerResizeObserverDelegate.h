/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <jsi/jsi.h>
#include <functional>

namespace facebook::react {

class RuntimeSchedulerResizeObserverDelegate {
 public:
  using CallbackInvoker = std::function<void(const std::function<void()> &)>;

  virtual ~RuntimeSchedulerResizeObserverDelegate() = default;

  // Invocations are synchronous and include callback cleanup. Do not retain
  // the invoker or use it before the previous author callback has returned.
  virtual void runResizeObservations(jsi::Runtime &runtime, const CallbackInvoker &invokeCallback) = 0;
};

} // namespace facebook::react
