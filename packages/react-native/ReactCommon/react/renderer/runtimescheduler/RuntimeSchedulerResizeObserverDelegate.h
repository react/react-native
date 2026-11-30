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
  virtual ~RuntimeSchedulerResizeObserverDelegate() = default;

  /*
   * Runs the resize observation steps of "update the rendering", calling
   * `cleanUpAfterRunningScript` after each call into JS. The hook is only
   * valid during this call.
   */
  virtual void runResizeObservations(jsi::Runtime &runtime, const std::function<void()> &cleanUpAfterRunningScript) = 0;
};

} // namespace facebook::react
