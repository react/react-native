/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.internal.featureflags

import org.assertj.core.api.Assertions.assertThat
import org.junit.Test

class ReactNativeFeatureFlagsOverridesRNOSSAndroidTest {

  @Test
  fun canary_keepsStableValues() {
    val stable = ReactNativeFeatureFlagsOverrides_RNOSS_Stable_Android()
    val canary = ReactNativeFeatureFlagsOverrides_RNOSS_Canary_Android()

    assertThat(ReactNativeFeatureFlagsDefaults().useTurboModuleInterop()).isFalse()
    assertThat(stable.useTurboModuleInterop()).isTrue()
    assertThat(canary.useTurboModuleInterop()).isTrue()
  }

  @Test
  fun experimental_keepsStableValues() {
    val experimental = ReactNativeFeatureFlagsOverrides_RNOSS_Experimental_Android()

    assertThat(experimental.useTurboModuleInterop()).isTrue()
  }
}
