/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.core

import android.app.Activity
import android.os.Handler
import android.os.Looper
import com.facebook.react.ReactActivity
import com.facebook.react.ReactActivityDelegate
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.any
import org.mockito.kotlin.mock
import org.mockito.kotlin.whenever
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf

/**
 * The request BackHandler sends arrives on a JavaScript queue thread, while ReactActivity's back
 * callback is UI-thread only. These tests call the module off the UI thread, the way the
 * TurboModule layer does, so the hop it makes is covered.
 */
@RunWith(RobolectricTestRunner::class)
class DeviceEventManagerModuleInterceptTest {

  // onCreate() would need a ReactApplication for its delegate, and none of these tests are about
  // the delegate, so it is stubbed. The callback itself is a plain field of ReactActivity.
  class TestActivity : ReactActivity() {
    override fun createReactActivityDelegate(): ReactActivityDelegate =
        object : ReactActivityDelegate(this, null) {
          override fun onCreate(savedInstanceState: android.os.Bundle?) {}
        }
  }

  private lateinit var reactContext: ReactApplicationContext
  private lateinit var activity: TestActivity
  private lateinit var module: DeviceEventManagerModule

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    reactContext = mock<ReactApplicationContext>()
    whenever(reactContext.hasActiveReactInstance()).thenReturn(true)
    // The module may reach the UI thread through UiThreadUtil or through the context's own UI
    // queue; both post to the looper this test drains. Without this the second route would be
    // silently dropped by the mock, and the test would pin one mechanism instead of the contract.
    whenever(reactContext.runOnUiQueueThread(any())).thenAnswer { invocation ->
      val runnable = invocation.getArgument<Runnable>(0)
      Handler(Looper.getMainLooper()).post(runnable)
      null
    }
    activity = Robolectric.buildActivity(TestActivity::class.java).create().get()
    whenever(reactContext.currentActivity).thenReturn(activity)
    module = DeviceEventManagerModule(reactContext, null)
  }

  @After
  fun tearDown() {
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  private fun onBackgroundThread(block: () -> Unit) {
    var failure: Throwable? = null
    val thread = Thread { runCatching(block).onFailure { failure = it } }
    thread.start()
    thread.join(10_000)
    failure?.let { throw it }
  }

  private fun drainMainLooper() = shadowOf(Looper.getMainLooper()).idle()

  @Test
  fun `the request from a JavaScript thread is applied on the UI thread`() {
    enablePredictiveBack()

    onBackgroundThread { module.setInterceptEnabled(false) }
    // The posted call has not run, so the callback has not been touched off the UI thread.
    assertThat(activity.backPressedCallback.isEnabled).isTrue()

    drainMainLooper()
    assertThat(activity.backPressedCallback.isEnabled).isFalse()

    onBackgroundThread { module.setInterceptEnabled(true) }
    drainMainLooper()
    assertThat(activity.backPressedCallback.isEnabled).isTrue()
  }

  @Test
  fun `the request is ignored while the feature flag is off`() {
    onBackgroundThread { module.setInterceptEnabled(false) }
    drainMainLooper()

    assertThat(activity.backPressedCallback.isEnabled).isTrue()
  }

  @Test
  fun `a request is dropped without a throw while a non-ReactActivity is in front`() {
    // Brownfield apps run with a native activity on top; the callback behind it keeps its state.
    whenever(reactContext.currentActivity)
        .thenReturn(Robolectric.buildActivity(Activity::class.java).create().get())
    enablePredictiveBack()

    onBackgroundThread { module.setInterceptEnabled(false) }
    drainMainLooper()

    assertThat(activity.backPressedCallback.isEnabled).isTrue()
  }

  private fun enablePredictiveBack() {
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enablePredictiveBackAndroid(): Boolean = true
        },
    )
  }
}
