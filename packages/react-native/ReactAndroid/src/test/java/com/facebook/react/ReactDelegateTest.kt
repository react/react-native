/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION") // Suppressing as we want to test the Legacy Architecture path here

package com.facebook.react

import android.app.Activity
import com.facebook.react.bridge.ReactContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)
class ReactDelegateTest {

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enableBridgelessArchitecture(): Boolean = false
        },
    )
  }

  @After
  fun tearDown() {
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun currentReactContext_withoutAnInstance_isNullAndCreatesNone() {
    val reactNativeHost = mock<ReactNativeHost>()
    whenever(reactNativeHost.hasInstance()).thenReturn(false)

    assertThat(createReactDelegate(reactNativeHost).currentReactContext).isNull()
    verify(reactNativeHost, never()).reactInstanceManager
  }

  @Test
  fun currentReactContext_withAnInstance_answersItsContext() {
    val context = mock<ReactContext>()
    val reactInstanceManager = mock<ReactInstanceManager>()
    whenever(reactInstanceManager.currentReactContext).thenReturn(context)
    val reactNativeHost = mock<ReactNativeHost>()
    whenever(reactNativeHost.hasInstance()).thenReturn(true)
    whenever(reactNativeHost.reactInstanceManager).thenReturn(reactInstanceManager)

    assertThat(createReactDelegate(reactNativeHost).currentReactContext).isSameAs(context)
  }

  private fun createReactDelegate(reactNativeHost: ReactNativeHost): ReactDelegate =
      ReactDelegate(
          Robolectric.buildActivity(Activity::class.java).get(),
          reactNativeHost,
          "Test",
          null,
          false,
      )
}
