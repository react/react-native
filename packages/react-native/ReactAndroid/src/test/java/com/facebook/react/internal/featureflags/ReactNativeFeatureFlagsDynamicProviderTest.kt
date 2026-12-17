/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.internal.featureflags

import org.assertj.core.api.Assertions.assertThat
import org.junit.Test

class ReactNativeFeatureFlagsDynamicProviderTest {

  @Test
  fun jsOnlyFlagOverrides_providesValuesForJsOnlyFlags() {
    val provider =
        ReactNativeFeatureFlagsDynamicProvider(
            mapOf("commonTestFlag" to true, "jsOnlyTestFlag" to true)
        )

    assertThat(provider.jsOnlyFlagOverrides()).isEqualTo(mapOf("jsOnlyTestFlag" to true))
  }

  @Test
  fun jsOnlyFlagOverrides_layersOverBaseProvider() {
    val base =
        object : ReactNativeFeatureFlagsDefaults() {
          override fun jsOnlyFlagOverrides(): Map<String, Any> =
              mapOf("jsOnlyTestFlag" to true, "flagFromBaseProvider" to 2.0)
        }
    val provider = ReactNativeFeatureFlagsDynamicProvider(mapOf("jsOnlyTestFlag" to false), base)

    assertThat(provider.jsOnlyFlagOverrides())
        .isEqualTo(mapOf("jsOnlyTestFlag" to false, "flagFromBaseProvider" to 2.0))
  }

  @Test
  fun jsOnlyFlagOverrides_withoutValues_isEmpty() {
    assertThat(ReactNativeFeatureFlagsDefaults().jsOnlyFlagOverrides()).isEmpty()
  }

  @Test
  fun unknownAndMistypedFlagNames_coverJsOnlyFlags() {
    val provider =
        ReactNativeFeatureFlagsDynamicProvider(
            mapOf("jsOnlyTestFlag" to "true", "removedFlag" to true)
        )

    assertThat(provider.unknownFlagNames).containsExactly("removedFlag")
    assertThat(provider.mistypedFlagNames).containsExactly("jsOnlyTestFlag")
  }
}
