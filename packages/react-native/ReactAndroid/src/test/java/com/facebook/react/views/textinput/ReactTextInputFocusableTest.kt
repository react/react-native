/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.textinput

import android.app.Activity
import android.os.SystemClock
import android.util.DisplayMetrics
import android.view.MotionEvent
import android.view.View
import android.widget.LinearLayout
import androidx.core.content.res.ResourcesCompat.ID_NULL
import androidx.test.platform.app.InstrumentationRegistry
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ReactStylesDiffMap
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ReactTextInputFocusableTest {

  private lateinit var manager: ReactTextInputManager
  private lateinit var root: LinearLayout
  private lateinit var before: View
  private lateinit var input: ReactEditText
  private lateinit var after: View

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics())
    val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    val context = createTestReactApplicationContext()
    val themedContext = ThemedReactContext(context, activity, null, ID_NULL)
    manager = ReactTextInputManager()
    input = manager.createViewInstance(themedContext)
    before = focusableView(activity)
    after = focusableView(activity)
    root = LinearLayout(activity).apply { orientation = LinearLayout.VERTICAL }
    for (view in listOf(before, input, after)) {
      root.addView(view, LinearLayout.LayoutParams(100, 50))
    }
    activity.setContentView(root)
    root.measure(
        View.MeasureSpec.makeMeasureSpec(100, View.MeasureSpec.EXACTLY),
        View.MeasureSpec.makeMeasureSpec(150, View.MeasureSpec.EXACTLY),
    )
    root.layout(0, 0, 100, 150)
    setInTouchMode(false)
  }

  @After
  fun tearDown() {
    setInTouchMode(false)
  }

  @Test
  fun inputIsInKeyboardFocusOrderByDefault() {
    before.requestFocus()

    assertThat(before.focusSearch(View.FOCUS_DOWN)).isSameAs(input)
    assertThat(before.focusSearch(View.FOCUS_FORWARD)).isSameAs(input)
    assertThat(after.focusSearch(View.FOCUS_UP)).isSameAs(input)
  }

  @Test
  fun unfocusableInputIsSkippedByKeyboardFocus() {
    setFocusable(false)
    before.requestFocus()

    assertThat(before.focusSearch(View.FOCUS_DOWN)).isSameAs(after)
    assertThat(before.focusSearch(View.FOCUS_FORWARD)).isSameAs(after)
    assertThat(after.focusSearch(View.FOCUS_UP)).isSameAs(before)
    assertThat(after.focusSearch(View.FOCUS_BACKWARD)).isSameAs(before)
  }

  @Test
  fun unfocusableInputIsSkippedWhenTheFirstKeyPressPicksTheDefaultFocus() {
    root.removeView(before)
    setFocusable(false)

    assertThat(root.requestFocus(View.FOCUS_DOWN)).isTrue

    assertThat(input.isFocused).isFalse
    assertThat(after.isFocused).isTrue
  }

  @Test
  fun unfocusableInputNamedAsNextFocusHandsFocusOn() {
    before.id = 1
    input.id = 2
    before.nextFocusDownId = input.id
    setFocusable(false)
    before.requestFocus()

    val next = before.focusSearch(View.FOCUS_DOWN)

    assertThat(next.requestFocus(View.FOCUS_DOWN, null)).isTrue
    assertThat(input.isFocused).isFalse
    assertThat(after.isFocused).isTrue
  }

  @Test
  fun unfocusableInputsThatNameEachOtherDoNotTakeFocus() {
    val other = manager.createViewInstance(input.context as ThemedReactContext)
    root.addView(other, LinearLayout.LayoutParams(100, 50))
    input.id = 1
    other.id = 2
    input.nextFocusDownId = other.id
    other.nextFocusDownId = input.id
    setFocusable(false)
    setFocusable(false, other)

    assertThat(input.requestFocus(View.FOCUS_DOWN, null)).isFalse
    assertThat(input.isFocused).isFalse
    assertThat(other.isFocused).isFalse
  }

  @Test
  fun unfocusableInputTakesFocusFromJS() {
    setFocusable(false)

    input.requestFocusFromJS()

    assertThat(input.isFocused).isTrue
    // Keyboard navigation continues from the input's own position.
    assertThat(input.focusSearch(View.FOCUS_FORWARD)).isSameAs(after)
    assertThat(input.focusSearch(View.FOCUS_BACKWARD)).isSameAs(before)
  }

  @Test
  fun unfocusableInputTakesFocusFromTouchAndMouse() {
    setFocusable(false)
    for (inTouchMode in listOf(true, false)) {
      setInTouchMode(inTouchMode)
      before.requestFocus()

      tap(input)

      assertThat(input.isFocused).describedAs("in touch mode: $inTouchMode").isTrue
      input.clearFocus()
    }
  }

  @Test
  fun inputReturnsToKeyboardFocusOrder() {
    setFocusable(false)
    setFocusable(true)
    assertThat(before.focusSearch(View.FOCUS_DOWN)).isSameAs(input)

    setFocusable(false)
    setFocusable(null)
    assertThat(before.focusSearch(View.FOCUS_DOWN)).isSameAs(input)
  }

  private fun setFocusable(focusable: Boolean?, view: ReactEditText = input) {
    manager.updateProperties(view, ReactStylesDiffMap(JavaOnlyMap.of("focusable", focusable)))
  }

  private fun setInTouchMode(inTouchMode: Boolean) {
    InstrumentationRegistry.getInstrumentation().setInTouchMode(inTouchMode)
  }

  private fun focusableView(activity: Activity) =
      View(activity).apply {
        isFocusable = true
        isFocusableInTouchMode = true
      }

  private fun tap(view: View) {
    val now = SystemClock.uptimeMillis()
    for (action in listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP)) {
      val event = MotionEvent.obtain(now, now, action, 10f, 10f, 0)
      view.dispatchTouchEvent(event)
      event.recycle()
    }
  }
}
