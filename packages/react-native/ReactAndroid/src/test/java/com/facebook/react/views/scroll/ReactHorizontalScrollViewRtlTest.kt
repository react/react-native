/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// The deprecated APIs exercised here remain public and required by this Robolectric setup.
@file:Suppress("DEPRECATION")

package com.facebook.react.views.scroll

import android.annotation.SuppressLint
import android.util.DisplayMetrics
import android.view.View
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.events.EventDispatcher
import com.facebook.react.views.scroll.ReactScrollViewCommandHelper.ScrollToCommandData
import com.facebook.soloader.SoLoader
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

/** Verifies where a horizontal ScrollView in RTL is scrolled to when its content is laid out. */
@SuppressLint("DeprecatedClass", "DeprecatedMethod")
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34], shadows = [ShadowSoLoader::class])
class ReactHorizontalScrollViewRtlTest {

  private lateinit var viewManager: ReactHorizontalScrollViewManager
  private lateinit var themedContext: ThemedReactContext
  private lateinit var uiManagerHelperMock: MockedStatic<UIManagerHelper>

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()
    SoLoader.setInTestMode()
    val context = createTestReactApplicationContext()
    themedContext = ThemedReactContext(context, context, null, -1)
    viewManager = ReactHorizontalScrollViewManager()
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics())
    uiManagerHelperMock = mockStatic(UIManagerHelper::class.java)
    uiManagerHelperMock
        .`when`<EventDispatcher?> { UIManagerHelper.getEventDispatcher(any()) }
        .thenReturn(mock())
  }

  @After
  fun teardown() {
    uiManagerHelperMock.close()
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
  }

  @Test
  fun testContentStartsAtRightEdge() {
    val view = createRtlScrollView()
    val content = addContent(view)

    content.layout(0, 0, CONTENT_WIDTH, VIEWPORT_SIZE)
    view.layout(0, 0, VIEWPORT_SIZE, VIEWPORT_SIZE)

    assertThat(view.scrollX).isEqualTo(CONTENT_WIDTH - VIEWPORT_SIZE)
  }

  @Test
  fun testContentGrowthKeepsDistanceFromRightEdge() {
    val view = createRtlScrollView()
    val content = addContent(view)
    content.layout(0, 0, CONTENT_WIDTH, VIEWPORT_SIZE)
    view.layout(0, 0, VIEWPORT_SIZE, VIEWPORT_SIZE)
    view.scrollTo(SCROLL_X, 0)

    content.layout(0, 0, CONTENT_WIDTH + ADDED_WIDTH, VIEWPORT_SIZE)

    assertThat(view.scrollX).isEqualTo(SCROLL_X + ADDED_WIDTH)
  }

  @Test
  fun testScrollToCommandBeforeContentIsLaidOutIsKept() {
    val view = createRtlScrollView()
    viewManager.scrollTo(view, ScrollToCommandData(SCROLL_X, 0, false))
    val content = addContent(view)

    content.layout(0, 0, CONTENT_WIDTH, VIEWPORT_SIZE)
    view.layout(0, 0, VIEWPORT_SIZE, VIEWPORT_SIZE)

    assertThat(view.scrollX).isEqualTo(SCROLL_X)
  }

  @Test
  fun testOtherScrollBeforeContentIsLaidOutStartsAtRightEdge() {
    val view = createRtlScrollView()
    view.scrollTo(SCROLL_X, 0)
    val content = addContent(view)

    content.layout(0, 0, CONTENT_WIDTH, VIEWPORT_SIZE)
    view.layout(0, 0, VIEWPORT_SIZE, VIEWPORT_SIZE)

    assertThat(view.scrollX).isEqualTo(CONTENT_WIDTH - VIEWPORT_SIZE)
  }

  private fun createRtlScrollView(): ReactHorizontalScrollView {
    val view = viewManager.createViewInstance(themedContext)
    view.layoutDirection = View.LAYOUT_DIRECTION_RTL
    return view
  }

  private fun addContent(view: ReactHorizontalScrollView): View {
    val content = View(themedContext)
    content.layoutDirection = View.LAYOUT_DIRECTION_RTL
    view.addView(content)
    return content
  }

  private companion object {
    const val VIEWPORT_SIZE = 1000
    const val CONTENT_WIDTH = 5000
    const val ADDED_WIDTH = 2000
    const val SCROLL_X = 2000
  }
}
