/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.textinput

import android.graphics.Rect
import android.os.SystemClock
import android.util.DisplayMetrics
import android.view.KeyEvent
import android.view.View
import android.view.inputmethod.EditorInfo
import android.widget.FrameLayout
import androidx.core.content.res.ResourcesCompat.ID_NULL
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ReactStylesDiffMap
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.testutils.fakes.FakeEventDispatcher
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.Mockito.mockStatic
import org.mockito.stubbing.Answer
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ReactEditTextKeyEventTest {

  private lateinit var manager: TestTextInputManager
  private lateinit var view: ReactEditText
  private lateinit var themedContext: ThemedReactContext

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()
    val context = createTestReactApplicationContext()
    themedContext = ThemedReactContext(context, context.baseContext, null, ID_NULL)
    manager = TestTextInputManager()
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics())
    view = manager.createViewInstance(themedContext)

    val unfocusableView =
        object : View(themedContext) {
          override fun requestFocus(direction: Int, previouslyFocusedRect: Rect?): Boolean = false
        }
    val parent =
        object : FrameLayout(themedContext) {
          override fun focusSearch(focused: View?, direction: Int): View = unfocusableView
        }
    parent.addView(view)
  }

  @Test
  fun testSingleLineNumpadEnterKeyUpIsConsumed() {
    manager.updateProperties(view, ReactStylesDiffMap(JavaOnlyMap.of("multiline", false)))

    assertThat(view.onKeyUp(KeyEvent.KEYCODE_NUMPAD_ENTER, keyUp(KeyEvent.KEYCODE_NUMPAD_ENTER)))
        .isTrue
  }

  @Test
  fun testMultilineEditorActionEnterKeyUpIsConsumed() {
    manager.updateProperties(view, ReactStylesDiffMap(JavaOnlyMap.of("multiline", true)))

    for (keyCode in listOf(KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER)) {
      assertThat(view.onKeyUp(keyCode, keyUp(keyCode, KeyEvent.FLAG_EDITOR_ACTION))).isTrue
    }
  }

  @Test
  fun testMultilineEmailEnterKeyUpIsConsumed() {
    manager.updateProperties(
        view,
        ReactStylesDiffMap(JavaOnlyMap.of("multiline", true, "keyboardType", "email-address")),
    )

    for (keyCode in listOf(KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER)) {
      assertThat(view.onKeyUp(keyCode, keyUp(keyCode))).isTrue
    }
  }

  @Test
  fun testMultilineEnterKeyPressSubmitsOnce() {
    for (submitBehavior in listOf("submit", "blurAndSubmit")) {
      for (keyCode in listOf(KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER)) {
        val submitCount = countSubmits(submitBehavior) { pressKey(keyCode) }

        assertThat(submitCount).describedAs("$submitBehavior, key code $keyCode").isEqualTo(1)
        assertThat(view.text.toString()).isEmpty()
      }
    }
  }

  @Test
  fun testMultilineEnterKeyPressInsertsNewlineWithoutSubmitting() {
    val submitCount = countSubmits("newline") { pressKey(KeyEvent.KEYCODE_ENTER) }

    assertThat(submitCount).isZero
    assertThat(view.text.toString()).isEqualTo("\n")
  }

  @Test
  fun testMultilineImeActionSubmitsOnce() {
    val submitCount = countSubmits("submit") { view.onEditorAction(EditorInfo.IME_ACTION_DONE) }

    assertThat(submitCount).isEqualTo(1)
  }

  private fun countSubmits(submitBehavior: String, action: () -> Unit): Int {
    val eventDispatcher = FakeEventDispatcher()
    val answer = Answer {
      if (it.method.name == "getEventDispatcher") eventDispatcher else it.callRealMethod()
    }
    mockStatic(UIManagerHelper::class.java, answer).use {
      manager.addEventEmitters(themedContext, view)
      manager.updateProperties(
          view,
          ReactStylesDiffMap(
              JavaOnlyMap.of("multiline", true, "submitBehavior", submitBehavior),
          ),
      )
      action()
    }
    return eventDispatcher.getRecordedDispatchedEvents().count {
      it is ReactTextInputSubmitEditingEvent
    }
  }

  private fun pressKey(keyCode: Int) {
    val now = SystemClock.uptimeMillis()
    view.onKeyDown(keyCode, KeyEvent(now, now, KeyEvent.ACTION_DOWN, keyCode, 0))
    view.onKeyUp(keyCode, keyUp(keyCode))
  }

  private fun keyUp(keyCode: Int, flags: Int = 0): KeyEvent {
    val now = SystemClock.uptimeMillis()
    return KeyEvent(now, now, KeyEvent.ACTION_UP, keyCode, 0, 0, 0, 0, flags)
  }

  private class TestTextInputManager : ReactTextInputManager() {
    public override fun addEventEmitters(
        reactContext: ThemedReactContext,
        editText: ReactEditText,
    ) = super.addEventEmitters(reactContext, editText)
  }
}
