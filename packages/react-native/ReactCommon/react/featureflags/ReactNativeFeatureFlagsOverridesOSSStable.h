/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>

namespace facebook::react {

class ReactNativeFeatureFlagsOverridesOSSStable : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableImmediateUpdateModeForScrollContentView() override
  {
    return true;
  }

  bool optimizedAnimatedPropUpdates() override
  {
    return true;
  }

  bool useNativeViewConfigsInBridgelessMode() override
  {
    return true;
  }

  bool useSharedAnimatedBackend() override
  {
    return true;
  }
};
} // namespace facebook::react
