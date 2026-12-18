/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.defaults

import com.facebook.react.common.ReleaseLevel
import com.facebook.react.common.annotations.FrameworkAPI
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsJsOnlyOverrides
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsOverrides_RNOSS_Canary_Android
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsProvider
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Test

@OptIn(FrameworkAPI::class)
class DefaultNewArchitectureEntryPointTest {

  private class FrameworkFeatureFlags(
      private val releaseLevelProvider: ReactNativeFeatureFlagsProvider
  ) : ReactNativeFeatureFlagsProvider by releaseLevelProvider {
    override fun commonTestFlag(): Boolean = true

    override fun jsOnlyFlagOverrides(): ReactNativeFeatureFlagsJsOnlyOverrides =
        releaseLevelProvider.jsOnlyFlagOverrides().apply { jsOnlyTestFlag = true }
  }

  @After
  fun tearDown() {
    DefaultNewArchitectureEntryPoint.releaseLevel = ReleaseLevel.STABLE
    DefaultNewArchitectureEntryPoint.featureFlagsProviderFactory = null
  }

  @Test
  fun getDefaultFeatureFlagsProvider_withoutFactory_returnsReleaseLevelProvider() {
    DefaultNewArchitectureEntryPoint.releaseLevel = ReleaseLevel.CANARY

    assertThat(DefaultNewArchitectureEntryPoint.getDefaultFeatureFlagsProvider())
        .isInstanceOf(ReactNativeFeatureFlagsOverrides_RNOSS_Canary_Android::class.java)
  }

  @Test
  fun getDefaultFeatureFlagsProvider_withFactory_layersOverReleaseLevelProvider() {
    for (releaseLevel in ReleaseLevel.entries) {
      DefaultNewArchitectureEntryPoint.releaseLevel = releaseLevel
      DefaultNewArchitectureEntryPoint.featureFlagsProviderFactory = null
      val releaseLevelProvider = DefaultNewArchitectureEntryPoint.getDefaultFeatureFlagsProvider()
      DefaultNewArchitectureEntryPoint.featureFlagsProviderFactory = ::FrameworkFeatureFlags

      val provider = DefaultNewArchitectureEntryPoint.getDefaultFeatureFlagsProvider()

      assertThat(releaseLevelProvider.commonTestFlag()).isFalse()
      assertThat(provider.commonTestFlag()).isTrue()
      assertThat(provider.useTurboModuleInterop()).isTrue()
    }
  }

  @Test
  fun getDefaultFeatureFlagsProvider_withFactory_providesJsOnlyFlagOverrides() {
    DefaultNewArchitectureEntryPoint.featureFlagsProviderFactory = ::FrameworkFeatureFlags

    val overrides =
        DefaultNewArchitectureEntryPoint.getDefaultFeatureFlagsProvider().jsOnlyFlagOverrides()

    assertThat(overrides.jsOnlyTestFlag).isTrue()
    assertThat(overrides.animatedForceNativeDriver).isNull()
  }
}
