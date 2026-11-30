/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

namespace facebook::react {

/*
 * Commits UI updates that JS deferred, such as batched `setNativeProps` calls.
 * `RuntimeScheduler` calls it before and after each microtask checkpoint, so it
 * should return quickly when nothing is pending.
 */
class RuntimeSchedulerDeferredUpdatesDelegate {
 public:
  virtual ~RuntimeSchedulerDeferredUpdatesDelegate() = default;

  virtual void commitDeferredUpdates() = 0;
};

} // namespace facebook::react
