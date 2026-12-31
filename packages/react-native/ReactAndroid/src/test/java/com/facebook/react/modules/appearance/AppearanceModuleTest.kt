/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.appearance

import android.app.Activity
import android.content.res.Configuration
import android.content.res.Resources
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowNativeMap
import com.facebook.testutils.shadows.ShadowReadableNativeMap
import com.facebook.testutils.shadows.ShadowSoLoader
import com.facebook.testutils.shadows.ShadowWritableNativeMap
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.ArgumentCaptor
import org.mockito.ArgumentMatchers
import org.mockito.kotlin.any
import org.mockito.kotlin.atLeast
import org.mockito.kotlin.doNothing
import org.mockito.kotlin.doReturn
import org.mockito.kotlin.mock
import org.mockito.kotlin.spy
import org.mockito.kotlin.times
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(
    shadows =
        [
            ShadowSoLoader::class,
            ShadowNativeLoader::class,
            ShadowNativeMap::class,
            ShadowWritableNativeMap::class,
            ShadowReadableNativeMap::class,
        ],
    qualifiers = "notnight",
)
class AppearanceModuleTest {
  private lateinit var reactContext: ReactApplicationContext
  private lateinit var appearanceModule: AppearanceModule

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    reactContext = spy(createTestReactApplicationContext())
    doReturn(true).whenever(reactContext).hasActiveReactInstance()
    doNothing()
        .whenever(reactContext)
        .emitDeviceEvent(ArgumentMatchers.anyString(), ArgumentMatchers.any())
    appearanceModule = AppearanceModule(reactContext)
  }

  @After
  fun tearDown() {
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun onHostResume_emitsNewScheme_whenRecreatedActivityChangesFromDarkToLight() {
    val darkActivity = activityWithNightMode(Configuration.UI_MODE_NIGHT_YES)
    val lightActivity = activityWithNightMode(Configuration.UI_MODE_NIGHT_NO)

    reactContext.onHostResume(darkActivity)
    reactContext.onHostPause()
    reactContext.onHostDestroy()
    reactContext.onHostResume(lightActivity)

    assertThat(emittedColorSchemes()).containsExactly("dark", "light")

    appearanceModule.onConfigurationChanged(darkActivity)

    assertThat(emittedColorSchemes()).containsExactly("dark", "light", "dark")
  }

  @Test
  fun onHostResume_emitsNewScheme_whenRecreatedActivityChangesFromLightToDark() {
    val lightActivity = activityWithNightMode(Configuration.UI_MODE_NIGHT_NO)
    val darkActivity = activityWithNightMode(Configuration.UI_MODE_NIGHT_YES)

    reactContext.onHostResume(lightActivity)
    reactContext.onHostPause()
    reactContext.onHostDestroy()
    reactContext.onHostResume(darkActivity)

    assertThat(emittedColorSchemes()).containsExactly("dark")

    appearanceModule.onConfigurationChanged(lightActivity)

    assertThat(emittedColorSchemes()).containsExactly("dark", "light")
  }

  @Test
  fun onHostResume_doesNotEmit_whenSchemeMatchesInitialScheme() {
    val lightActivity = activityWithNightMode(Configuration.UI_MODE_NIGHT_NO)

    reactContext.onHostResume(lightActivity)

    verify(reactContext, times(0))
        .emitDeviceEvent(ArgumentMatchers.anyString(), ArgumentMatchers.any())
  }

  @Test
  fun onHostResume_doesNotEmitDuplicateEvent_whenSchemeIsUnchanged() {
    val darkActivity = activityWithNightMode(Configuration.UI_MODE_NIGHT_YES)
    val recreatedDarkActivity = activityWithNightMode(Configuration.UI_MODE_NIGHT_YES)

    reactContext.onHostResume(darkActivity)
    reactContext.onHostPause()
    reactContext.onHostDestroy()
    reactContext.onHostResume(recreatedDarkActivity)
    appearanceModule.onConfigurationChanged(recreatedDarkActivity)

    assertThat(emittedColorSchemes()).containsExactly("dark")
  }

  @Test
  fun onConfigurationChanged_emitsOnlyWhenSchemeChanges() {
    val darkActivity = activityWithNightMode(Configuration.UI_MODE_NIGHT_YES)
    val lightActivity = activityWithNightMode(Configuration.UI_MODE_NIGHT_NO)

    appearanceModule.onConfigurationChanged(darkActivity)
    appearanceModule.onConfigurationChanged(darkActivity)
    appearanceModule.onConfigurationChanged(lightActivity)
    appearanceModule.onConfigurationChanged(lightActivity)

    assertThat(emittedColorSchemes()).containsExactly("dark", "light")
  }

  @Test
  fun invalidate_stopsListeningForHostResume() {
    val darkActivity = activityWithNightMode(Configuration.UI_MODE_NIGHT_YES)

    appearanceModule.invalidate()
    reactContext.onHostResume(darkActivity)

    verify(reactContext, times(0))
        .emitDeviceEvent(ArgumentMatchers.anyString(), ArgumentMatchers.any())
  }

  private fun activityWithNightMode(nightMode: Int): Activity {
    val configuration = Configuration().apply { uiMode = nightMode }
    val resources = mock<Resources>()
    whenever(resources.configuration).thenReturn(configuration)
    val activity = mock<Activity>()
    whenever(activity.resources).thenReturn(resources)
    return activity
  }

  private fun emittedColorSchemes(): List<String?> {
    val captor = ArgumentCaptor.forClass(ReadableMap::class.java)
    verify(reactContext, atLeast(1))
        .emitDeviceEvent(ArgumentMatchers.eq("appearanceChanged"), captor.capture())
    return captor.allValues.map { it.getString("colorScheme") }
  }
}
