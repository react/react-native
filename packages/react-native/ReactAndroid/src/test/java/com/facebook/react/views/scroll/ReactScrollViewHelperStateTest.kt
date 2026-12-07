/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.scroll

import android.annotation.SuppressLint
import android.app.Activity
import android.os.Looper
import android.util.DisplayMetrics
import android.view.View
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.bridge.ReadableNativeMap
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.StateWrapper
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowNativeMap
import com.facebook.testutils.shadows.ShadowReadableNativeMap
import com.facebook.testutils.shadows.ShadowSoLoader
import com.facebook.testutils.shadows.ShadowWritableNativeMap
import java.time.Duration
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.any
import org.mockito.kotlin.doReturn
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.times
import org.mockito.kotlin.verify
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config

/** Verifies when a ScrollView sends its scroll offset to the Fabric state. */
@SuppressLint("DeprecatedClass", "DeprecatedMethod")
@RunWith(RobolectricTestRunner::class)
@Config(
    shadows =
        [
            ShadowNativeLoader::class,
            ShadowSoLoader::class,
            ShadowNativeMap::class,
            ShadowReadableNativeMap::class,
            ShadowWritableNativeMap::class,
        ],
)
class ReactScrollViewHelperStateTest {

  // Created on first use, so a test can override the feature flags before anything reads them.
  private val context: ReactApplicationContext by lazy { createTestReactApplicationContext() }
  private val view: ReactScrollView by lazy {
    ReactScrollViewManager().createViewInstance(ThemedReactContext(context, context, null, -1))
  }

  /** Scrolls like a drag or a fling does, without going through [ReactScrollView.scrollTo]. */
  private class UserScrolledScrollView(context: ThemedReactContext) : ReactScrollView(context) {
    fun scrollYByUser(y: Int) = onOverScrolled(0, y, false, false)
  }

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics().apply { density = 1f })
  }

  @After
  fun teardown() {
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
  }

  private fun stateWrapperWithOffset(x: Double, y: Double): StateWrapper {
    val stateData =
        mock<ReadableNativeMap> {
          on { getDouble("contentOffsetLeft") } doReturn x
          on { getDouble("contentOffsetTop") } doReturn y
        }
    return mock { on { this.stateData } doReturn stateData }
  }

  @Test
  fun testFirstUpdateMatchingTheStateIsNotSent() {
    val stateWrapper = stateWrapperWithOffset(0.0, 0.0)
    view.stateWrapper = stateWrapper

    ReactScrollViewHelper.updateFabricScrollState(view, 0, 0)

    verify(stateWrapper, never()).updateState(any())
  }

  @Test
  fun testFirstUpdateDifferingFromTheStateIsSent() {
    val stateWrapper = stateWrapperWithOffset(0.0, 500.0)
    view.stateWrapper = stateWrapper

    ReactScrollViewHelper.updateFabricScrollState(view, 0, 0)

    verify(stateWrapper, times(1)).updateState(any())
  }

  @Test
  fun testFirstUpdateIsSentWithoutStateData() {
    val stateWrapper = mock<StateWrapper> { on { stateData } doReturn null }
    view.stateWrapper = stateWrapper

    ReactScrollViewHelper.updateFabricScrollState(view, 0, 0)

    verify(stateWrapper, times(1)).updateState(any())
  }

  @Test
  fun testLaterUpdatesAreSentOncePerOffset() {
    val stateWrapper = stateWrapperWithOffset(0.0, 0.0)
    view.stateWrapper = stateWrapper

    ReactScrollViewHelper.updateFabricScrollState(view, 0, 0)
    ReactScrollViewHelper.updateFabricScrollState(view, 0, 100)
    ReactScrollViewHelper.updateFabricScrollState(view, 0, 100)

    verify(stateWrapper, times(1)).updateState(any())
    verify(stateWrapper, times(1)).stateData
  }

  private fun attachedUserScrolledScrollView(
      enableScrollStateUpdateThrottling: Boolean,
      enableViewCulling: Boolean = false,
  ): UserScrolledScrollView {
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enableScrollStateUpdateThrottling(): Boolean =
              enableScrollStateUpdateThrottling

          override fun enableViewCulling(): Boolean = enableViewCulling
        },
    )
    val scrollView = UserScrolledScrollView(ThemedReactContext(context, context, null, -1))
    Robolectric.buildActivity(Activity::class.java).setup().get().setContentView(scrollView)
    return scrollView
  }

  private fun idleFor(milliseconds: Long) {
    shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(milliseconds))
  }

  @Test
  fun testScrollUpdatesAreSentOnEveryScrollByDefault() {
    val scrollView = attachedUserScrolledScrollView(enableScrollStateUpdateThrottling = false)
    val stateWrapper = stateWrapperWithOffset(0.0, 0.0)
    scrollView.stateWrapper = stateWrapper

    scrollView.scrollYByUser(10)
    scrollView.scrollYByUser(20)
    scrollView.scrollYByUser(30)

    verify(stateWrapper, times(3)).updateState(any())
  }

  @Test
  fun testScrollUpdatesAreThrottledWhileScrolling() {
    val scrollView = attachedUserScrolledScrollView(enableScrollStateUpdateThrottling = true)
    val stateWrapper = stateWrapperWithOffset(0.0, 0.0)
    scrollView.stateWrapper = stateWrapper

    scrollView.scrollYByUser(10)
    scrollView.scrollYByUser(20)
    scrollView.scrollYByUser(30)

    verify(stateWrapper, times(1)).updateState(any())

    idleFor(100)

    verify(stateWrapper, times(2)).updateState(any())
    assertThat(scrollView.reactScrollViewScrollState.lastStateUpdateScroll.y).isEqualTo(30)

    idleFor(1000)

    verify(stateWrapper, times(2)).updateState(any())
  }

  @Test
  fun testScrollUpdateIsSentAtOnceAfterTheInterval() {
    val scrollView = attachedUserScrolledScrollView(enableScrollStateUpdateThrottling = true)
    val stateWrapper = stateWrapperWithOffset(0.0, 0.0)
    scrollView.stateWrapper = stateWrapper

    scrollView.scrollYByUser(10)
    idleFor(100)
    scrollView.scrollYByUser(20)

    verify(stateWrapper, times(2)).updateState(any())
  }

  @Test
  fun testScrollToIsNotThrottled() {
    val scrollView = attachedUserScrolledScrollView(enableScrollStateUpdateThrottling = true)
    // `scrollTo` only moves a ScrollView whose content is taller than itself.
    scrollView.addView(View(scrollView.context).apply { layout(0, 0, 100, 1000) })
    scrollView.layout(0, 0, 100, 100)
    val stateWrapper = stateWrapperWithOffset(0.0, 0.0)
    scrollView.stateWrapper = stateWrapper

    scrollView.scrollYByUser(10)
    scrollView.scrollYByUser(20)
    scrollView.scrollTo(0, 30)

    verify(stateWrapper, times(2)).updateState(any())
    assertThat(scrollView.reactScrollViewScrollState.lastStateUpdateScroll.y).isEqualTo(30)
  }

  @Test
  fun testDirectUpdateDropsTheTrailingUpdateAndRestartsTheInterval() {
    val scrollView = attachedUserScrolledScrollView(enableScrollStateUpdateThrottling = true)
    val stateWrapper = stateWrapperWithOffset(0.0, 0.0)
    scrollView.stateWrapper = stateWrapper

    scrollView.scrollYByUser(10)
    idleFor(50)
    scrollView.scrollYByUser(20)
    // As at the end of a drag or of momentum.
    ReactScrollViewHelper.updateFabricScrollState(scrollView)

    verify(stateWrapper, times(2)).updateState(any())

    idleFor(50)
    scrollView.scrollYByUser(30)

    verify(stateWrapper, times(2)).updateState(any())

    idleFor(50)

    verify(stateWrapper, times(3)).updateState(any())
    assertThat(scrollView.reactScrollViewScrollState.lastStateUpdateScroll.y).isEqualTo(30)
  }

  @Test
  fun testScrollUpdatesAreNotThrottledWithViewCulling() {
    val scrollView =
        attachedUserScrolledScrollView(
            enableScrollStateUpdateThrottling = true,
            enableViewCulling = true,
        )
    val stateWrapper = stateWrapperWithOffset(0.0, 0.0)
    scrollView.stateWrapper = stateWrapper

    scrollView.scrollYByUser(10)
    scrollView.scrollYByUser(20)
    scrollView.scrollYByUser(30)

    verify(stateWrapper, times(3)).updateState(any())
  }
}
