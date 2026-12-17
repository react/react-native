/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.defaults

import com.facebook.react.common.ReleaseLevel
import com.facebook.react.common.annotations.FrameworkAPI
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsOverrides_RNOSS_Canary_Android
import org.assertj.core.api.Assertions.assertThat
import org.assertj.core.api.Assertions.assertThatThrownBy
import org.junit.After
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.shadows.ShadowLog

@RunWith(RobolectricTestRunner::class)
@OptIn(FrameworkAPI::class)
class DefaultNewArchitectureEntryPointTest {

  @After
  fun tearDown() {
    DefaultNewArchitectureEntryPoint.releaseLevel = ReleaseLevel.STABLE
    DefaultNewArchitectureEntryPoint.featureFlagOverrides = emptyMap()
  }

  @Test
  fun getDefaultFeatureFlagsProvider_withoutOverrides_returnsReleaseLevelProvider() {
    DefaultNewArchitectureEntryPoint.releaseLevel = ReleaseLevel.CANARY

    assertThat(DefaultNewArchitectureEntryPoint.getDefaultFeatureFlagsProvider())
        .isInstanceOf(ReactNativeFeatureFlagsOverrides_RNOSS_Canary_Android::class.java)
  }

  @Test
  fun getDefaultFeatureFlagsProvider_withOverrides_layersOverReleaseLevelProvider() {
    DefaultNewArchitectureEntryPoint.releaseLevel = ReleaseLevel.CANARY
    DefaultNewArchitectureEntryPoint.featureFlagOverrides =
        mapOf("enableAccessibilityOrder" to false, "preparedTextCacheSize" to 10)

    val provider = DefaultNewArchitectureEntryPoint.getDefaultFeatureFlagsProvider()
    val canary = ReactNativeFeatureFlagsOverrides_RNOSS_Canary_Android()

    assertThat(canary.enableAccessibilityOrder()).isTrue()
    assertThat(provider.enableAccessibilityOrder()).isFalse()
    assertThat(provider.preparedTextCacheSize()).isEqualTo(10.0)
    assertThat(provider.enableImperativeEvents()).isEqualTo(canary.enableImperativeEvents())
  }

  @Test
  fun getDefaultFeatureFlagsProvider_withOverrides_takesPrecedenceAtEveryReleaseLevel() {
    DefaultNewArchitectureEntryPoint.featureFlagOverrides =
        mapOf("enableResizeObserverByDefault" to false, "commonTestFlag" to true)

    for (releaseLevel in ReleaseLevel.entries) {
      DefaultNewArchitectureEntryPoint.releaseLevel = releaseLevel
      val provider = DefaultNewArchitectureEntryPoint.getDefaultFeatureFlagsProvider()

      assertThat(provider.enableResizeObserverByDefault()).isFalse()
      assertThat(provider.commonTestFlag()).isTrue()
      assertThat(provider.enableIntersectionObserverByDefault())
          .isEqualTo(releaseLevel != ReleaseLevel.STABLE)
    }
  }

  @Test
  fun getDefaultFeatureFlagsProvider_withOverrides_logsAppliedOverrides() {
    DefaultNewArchitectureEntryPoint.featureFlagOverrides =
        mapOf("preparedTextCacheSize" to 10, "removedFlag" to true, "commonTestFlag" to true)

    DefaultNewArchitectureEntryPoint.getDefaultFeatureFlagsProvider()

    assertThat(ShadowLog.getLogs().map { it.msg })
        .contains(
            "Applying ReactNativeFeatureFlags overrides: commonTestFlag=true, preparedTextCacheSize=10"
        )
  }

  @Test
  fun getDefaultFeatureFlagsProvider_withUnknownOverride_warns() {
    DefaultNewArchitectureEntryPoint.featureFlagOverrides =
        mapOf("enableAccessibilityOrder" to true, "removedFlag" to true)

    DefaultNewArchitectureEntryPoint.getDefaultFeatureFlagsProvider()

    assertThat(ShadowLog.getLogs().map { it.msg })
        .contains("Ignoring unknown ReactNativeFeatureFlags override: removedFlag")
  }

  @Test
  fun getDefaultFeatureFlagsProvider_withMistypedOverride_throws() {
    DefaultNewArchitectureEntryPoint.featureFlagOverrides =
        mapOf("enableAccessibilityOrder" to "true", "preparedTextCacheSize" to 10)

    assertThatThrownBy { DefaultNewArchitectureEntryPoint.getDefaultFeatureFlagsProvider() }
        .isInstanceOf(IllegalArgumentException::class.java)
        .hasMessage(
            "ReactNativeFeatureFlags overrides have the wrong type: [enableAccessibilityOrder]"
        )
  }
}
