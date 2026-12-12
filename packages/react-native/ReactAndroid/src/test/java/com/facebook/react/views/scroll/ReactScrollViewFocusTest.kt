/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.scroll

import android.os.Build
import android.util.DisplayMetrics
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import androidx.annotation.RequiresApi
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.events.EventDispatcher
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.MockedStatic
import org.mockito.Mockito.mockStatic
import org.mockito.kotlin.any
import org.mockito.kotlin.mock
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
@RequiresApi(Build.VERSION_CODES.N_MR1)
class ReactScrollViewFocusTest {
  private lateinit var context: ThemedReactContext
  private lateinit var uiManagerHelperMock: MockedStatic<UIManagerHelper>

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val reactContext = createTestReactApplicationContext()
    context = ThemedReactContext(reactContext, reactContext, null, -1)
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics().apply { density = 1f })
    uiManagerHelperMock = mockStatic(UIManagerHelper::class.java)
    uiManagerHelperMock
        .`when`<EventDispatcher?> { UIManagerHelper.getEventDispatcher(any()) }
        .thenReturn(mock())
  }

  @After
  fun tearDown() {
    uiManagerHelperMock.close()
    ReactNativeFeatureFlags.dangerouslyReset()
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
  }

  @Test
  fun verticalScrollRespectsRevealOnFocusHint() {
    assertRevealOnFocusHint(ReactScrollView(context)) { it.scrollY }
  }

  @Test
  fun horizontalScrollRespectsRevealOnFocusHint() {
    assertRevealOnFocusHint(ReactHorizontalScrollView(context)) { it.scrollX }
  }

  @Test
  fun nestedScrollRespectsRevealOnFocusHint() {
    assertRevealOnFocusHint(ReactNestedScrollView(context)) { it.scrollY }
  }

  private fun assertRevealOnFocusHint(scrollView: ViewGroup, offset: (ViewGroup) -> Int) {
    val content = FrameLayout(context)
    val focused = View(context)
    scrollView.addView(content)
    content.addView(focused)
    scrollView.layout(0, 0, 100, 100)
    content.layout(0, 0, 500, 500)
    focused.layout(400, 400, 450, 450)

    focused.revealOnFocusHint = false
    scrollView.requestChildFocus(content, focused)
    assertThat(offset(scrollView)).isZero()
    assertThat(scrollView.focusedChild).isSameAs(content)

    focused.revealOnFocusHint = true
    scrollView.requestChildFocus(content, focused)
    assertThat(offset(scrollView)).isPositive()
  }
}
