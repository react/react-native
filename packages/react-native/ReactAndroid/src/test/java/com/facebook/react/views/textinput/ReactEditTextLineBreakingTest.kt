/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.textinput

import android.util.DisplayMetrics
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class], sdk = [35])
class ReactEditTextLineBreakingTest {

  private lateinit var context: ThemedReactContext

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()
    val reactContext = createTestReactApplicationContext()
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics())
    context = ThemedReactContext(reactContext, reactContext, null, -1)
  }

  @Test
  fun breaksLinesOnAdvancesLikeMeasurement() {
    // TextLayoutManager measures with an advance-based StaticLayout; on API 35+ a TextView in an
    // app targeting 35+ defaults to bounds-based breaking, which can wrap one more line than was
    // measured and scroll the first line out of view. The view must opt out so both agree.
    val view = ReactTextInputManager().createViewInstance(context)

    assertThat(view.useBoundsForWidth).isFalse()
  }
}
