/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.scroll

import android.content.Context
import android.view.View
import android.view.ViewGroup
import com.facebook.react.bridge.ReactContext
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.events.Event
import com.facebook.react.uimanager.events.EventDispatcher
import com.facebook.react.views.scroll.ReactScrollViewHelper.HasScrollEventThrottle
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.MockedStatic
import org.mockito.Mockito.mockStatic
import org.mockito.kotlin.any
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.atLeast
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.times
import org.mockito.kotlin.verify
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import org.robolectric.annotation.LooperMode

/**
 * Tests for [ReactScrollViewHelper.emitFinalScrollEventIfThrottled]: once scrolling settles, a
 * throttled scroll view sends its final position if the throttle dropped it, and nothing otherwise.
 */
@RunWith(RobolectricTestRunner::class)
@LooperMode(LooperMode.Mode.PAUSED)
@Config(shadows = [ShadowSoLoader::class, ShadowNativeLoader::class])
class ReactScrollViewHelperFinalScrollEventTest {

  private lateinit var scrollView: TestScrollView
  private lateinit var eventDispatcher: EventDispatcher
  private lateinit var context: ReactContext
  private lateinit var uiManagerHelperMock: MockedStatic<UIManagerHelper>

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    eventDispatcher = mock()
    context = ReactTestHelper.createTestReactApplicationContext()
    scrollView = TestScrollView(context)

    uiManagerHelperMock = mockStatic(UIManagerHelper::class.java)
    uiManagerHelperMock
        .`when`<ReactContext> { UIManagerHelper.getReactContext(any()) }
        .thenReturn(context)
    uiManagerHelperMock.`when`<Int> { UIManagerHelper.getSurfaceId(any<Context>()) }.thenReturn(1)
    uiManagerHelperMock
        .`when`<EventDispatcher?> { UIManagerHelper.getEventDispatcher(any()) }
        .thenReturn(eventDispatcher)
  }

  @After
  fun tearDown() {
    uiManagerHelperMock.close()
  }

  @Test
  fun withoutThrottle_sendsNothing() {
    scrollView.scrollEventThrottle = 0
    scrollView.scrollTo(0, 100)

    ReactScrollViewHelper.emitFinalScrollEventIfThrottled(scrollView)

    verify(eventDispatcher, never()).dispatchEvent(any())
  }

  @Test
  fun withThrottle_sendsThePositionWhenNoEventWasSent() {
    scrollView.scrollEventThrottle = 100
    scrollView.scrollTo(0, 100)

    ReactScrollViewHelper.emitFinalScrollEventIfThrottled(scrollView)

    val captor = argumentCaptor<Event<*>>()
    verify(eventDispatcher, times(1)).dispatchEvent(captor.capture())
    assertThat(captor.firstValue.eventName).isEqualTo("topScroll")
  }

  @Test
  fun withThrottle_sendsNothingWhenTheLastEventHadThisPosition() {
    scrollView.scrollEventThrottle = 100
    scrollView.scrollTo(0, 100)
    ReactScrollViewHelper.emitScrollEvent(scrollView, 0f, 0f)

    ReactScrollViewHelper.emitFinalScrollEventIfThrottled(scrollView)

    verify(eventDispatcher, times(1)).dispatchEvent(any())
  }

  @Test
  fun withThrottle_sendsThePositionTheThrottleDropped() {
    scrollView.scrollEventThrottle = 100
    scrollView.scrollTo(0, 100)
    ReactScrollViewHelper.emitScrollEvent(scrollView, 0f, 0f)
    // Within the throttle interval: this event is dropped.
    scrollView.scrollTo(0, 150)
    ReactScrollViewHelper.emitScrollEvent(scrollView, 0f, 0f)

    ReactScrollViewHelper.emitFinalScrollEventIfThrottled(scrollView)

    val captor = argumentCaptor<Event<*>>()
    verify(eventDispatcher, atLeast(2)).dispatchEvent(captor.capture())
    assertThat(captor.allValues).hasSize(2)
  }

  private class TestScrollView(context: Context) : ViewGroup(context), HasScrollEventThrottle {
    override var scrollEventThrottle: Int = 0
    override var lastScrollDispatchTime: Long = 0

    init {
      addView(View(RuntimeEnvironment.getApplication()))
    }

    override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) = Unit
  }
}
