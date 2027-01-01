/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")

package com.facebook.react.views.swiperefresh

import android.view.View
import android.view.View.MeasureSpec
import com.facebook.react.bridge.BridgeReactContext
import com.facebook.react.uimanager.DisplayMetricsHolder
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment

@RunWith(RobolectricTestRunner::class)
class ReactSwipeRefreshLayoutTest {
  private lateinit var layout: TestSwipeRefreshLayout

  @Before
  fun setUp() {
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(RuntimeEnvironment.getApplication())
    layout = TestSwipeRefreshLayout(BridgeReactContext(RuntimeEnvironment.getApplication()))
    // React Native mounts the scrollable child at index 0, ahead of the progress circle.
    layout.addView(View(layout.context), 0)
    layout.measure(
        MeasureSpec.makeMeasureSpec(100, MeasureSpec.EXACTLY),
        MeasureSpec.makeMeasureSpec(100, MeasureSpec.EXACTLY),
    )
  }

  @After
  fun tearDown() {
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
  }

  @Test
  fun drawsTheCircleLastAfterMeasure() {
    assertThat(layout.childCount).isEqualTo(2)
    assertThat(layout.drawingOrder(0)).isEqualTo(0)
    assertThat(layout.drawingOrder(1)).isEqualTo(1)
  }

  @Test
  fun returnsAValidIndexAfterAChildIsRemovedWithoutMeasure() {
    layout.removeViewAt(0)

    assertThat(layout.childCount).isEqualTo(1)
    assertThat(layout.drawingOrder(0)).isEqualTo(0)
  }

  private class TestSwipeRefreshLayout(context: BridgeReactContext) :
      ReactSwipeRefreshLayout(context) {
    fun drawingOrder(drawingPosition: Int): Int = getChildDrawingOrder(childCount, drawingPosition)
  }
}
