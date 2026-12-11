/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<6ce0e0cc78457e188f32dda5be32a4db>>
 */

/**
 * IMPORTANT: Do NOT modify this file directly.
 *
 * To change the definition of the flags, edit
 *   packages/react-native/scripts/featureflags/ReactNativeFeatureFlags.config.js.
 *
 * To regenerate this code, run the following script from the repo root:
 *   yarn featureflags --update
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <react/featureflags/ReactNativeFeatureFlagsOverridesOSSCanary.h>

namespace facebook::react {

class ReactNativeFeatureFlagsOverridesOSSExperimental : public ReactNativeFeatureFlagsOverridesOSSCanary {
 public:
    ReactNativeFeatureFlagsOverridesOSSExperimental() = default;

  bool disableIdleEventDispatchFrameCallbackRearmAndroid() override {
    return true;
  }

  bool disableIdleMountItemFrameCallbackRearmAndroid() override {
    return true;
  }

  bool enableFlexboxAutoMinSizeInStrictMode() override {
    return true;
  }

  bool enableIOSPartialTextSelection() override {
    return true;
  }

  bool preventShadowTreeCommitExhaustion() override {
    return true;
  }
};

} // namespace facebook::react
