/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <ReactCommon/RuntimeExecutorSyncUtils.h>

#include <functional>

#include <chrono>

#include <chrono>

namespace facebook::react {

void unsafeExecuteOnMainThreadSync(std::function<void()> work);

/*
 * Runs `work` on the main thread and waits for it, like `unsafeExecuteOnMainThreadSync`, but for at most `timeout`:
 * immediately if called on the main thread. Returns false, and never runs `work`, if the main thread didn't start it
 * in time.
 */
bool executeOnMainThreadSyncWithTimeout(std::function<void()> work, std::chrono::milliseconds timeout);

} // namespace facebook::react
