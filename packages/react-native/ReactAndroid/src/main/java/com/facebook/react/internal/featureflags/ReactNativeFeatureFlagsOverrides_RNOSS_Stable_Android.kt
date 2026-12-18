/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.internal.featureflags

public open class ReactNativeFeatureFlagsOverrides_RNOSS_Stable_Android() :
    ReactNativeNewArchitectureFeatureFlagsDefaults() {
  override fun enableImmediateUpdateModeForScrollContentView(): Boolean = true

  override fun optimizedAnimatedPropUpdates(): Boolean = true

  override fun useSharedAnimatedBackend(): Boolean = true
}
