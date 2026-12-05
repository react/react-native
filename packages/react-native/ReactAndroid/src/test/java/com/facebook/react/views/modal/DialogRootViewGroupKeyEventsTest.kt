/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.modal

import android.view.KeyEvent
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.events.Event
import com.facebook.react.uimanager.events.EventDispatcher
import com.facebook.react.views.view.ReactViewGroup
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.any
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.times
import org.mockito.kotlin.verify
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config

/** Tests that views inside a Modal receive key events when key events are enabled. */
@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class DialogRootViewGroupKeyEventsTest {

  private lateinit var eventDispatcher: EventDispatcher
  private lateinit var root: ReactModalHostView.DialogRootViewGroup
  private lateinit var firstChild: ReactViewGroup
  private lateinit var secondChild: ReactViewGroup

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    eventDispatcher = mock()
  }

  @After
  fun tearDown() {
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  /**
   * Builds the view hierarchy. Feature flags must be overridden before anything reads them, so
   * every test sets them through this method before creating any view or context.
   */
  private fun setUpViews(enableKeyEvents: Boolean, attachEventDispatcher: Boolean = true) {
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enableKeyEvents(): Boolean = enableKeyEvents
        },
    )

    val reactContext = createTestReactApplicationContext(RuntimeEnvironment.getApplication())
    val themedContext = ThemedReactContext(reactContext, reactContext, null, SURFACE_ID)

    root = ReactModalHostView.DialogRootViewGroup(themedContext)
    root.id = ROOT_TAG
    if (attachEventDispatcher) {
      root.eventDispatcher = eventDispatcher
    }

    firstChild = ReactViewGroup(themedContext)
    firstChild.id = FIRST_CHILD_TAG
    root.addView(firstChild)

    secondChild = ReactViewGroup(themedContext)
    secondChild.id = SECOND_CHILD_TAG
    root.addView(secondChild)
  }

  private fun keyEvent(action: Int, keyCode: Int = KeyEvent.KEYCODE_A): KeyEvent =
      KeyEvent(action, keyCode)

  @Test
  fun dispatchesKeyDownAndKeyUpToTheFocusedView() {
    setUpViews(enableKeyEvents = true)
    root.requestChildFocus(firstChild, firstChild)

    root.dispatchKeyEvent(keyEvent(KeyEvent.ACTION_DOWN))
    root.dispatchKeyEvent(keyEvent(KeyEvent.ACTION_UP))

    val captor = argumentCaptor<Event<*>>()
    verify(eventDispatcher, times(2)).dispatchEvent(captor.capture())
    assertThat(captor.allValues.map { it.getEventName() }).containsExactly("topKeyDown", "topKeyUp")
    assertThat(captor.allValues.map { it.viewTag })
        .containsExactly(FIRST_CHILD_TAG, FIRST_CHILD_TAG)
    assertThat(captor.allValues.map { it.surfaceId }).containsExactly(SURFACE_ID, SURFACE_ID)
  }

  @Test
  fun targetsTheNewlyFocusedViewAfterFocusMoves() {
    setUpViews(enableKeyEvents = true)
    root.requestChildFocus(firstChild, firstChild)
    root.requestChildFocus(secondChild, secondChild)

    root.dispatchKeyEvent(keyEvent(KeyEvent.ACTION_DOWN))

    val captor = argumentCaptor<Event<*>>()
    verify(eventDispatcher).dispatchEvent(captor.capture())
    assertThat(captor.firstValue.viewTag).isEqualTo(SECOND_CHILD_TAG)
  }

  @Test
  fun dispatchJSKeyEventReachesTheFocusedView() {
    // ReactModalHostView calls this for key events that its dialog consumes before they reach
    // the dialog's views, such as the BACK and ESCAPE key ups that close the Modal.
    setUpViews(enableKeyEvents = true)
    root.requestChildFocus(firstChild, firstChild)

    root.dispatchJSKeyEvent(keyEvent(KeyEvent.ACTION_UP, KeyEvent.KEYCODE_ESCAPE))

    val captor = argumentCaptor<Event<*>>()
    verify(eventDispatcher).dispatchEvent(captor.capture())
    assertThat(captor.firstValue.getEventName()).isEqualTo("topKeyUp")
    assertThat(captor.firstValue.viewTag).isEqualTo(FIRST_CHILD_TAG)
  }

  @Test
  fun dispatchesNothingWhenNoViewIsFocused() {
    setUpViews(enableKeyEvents = true)

    root.dispatchKeyEvent(keyEvent(KeyEvent.ACTION_DOWN))

    verify(eventDispatcher, never()).dispatchEvent(any())
  }

  @Test
  fun dispatchesNothingWhenKeyEventsAreDisabled() {
    setUpViews(enableKeyEvents = false)
    root.requestChildFocus(firstChild, firstChild)

    root.dispatchKeyEvent(keyEvent(KeyEvent.ACTION_DOWN))
    root.dispatchJSKeyEvent(keyEvent(KeyEvent.ACTION_UP))

    verify(eventDispatcher, never()).dispatchEvent(any())
  }

  @Test
  fun doesNotThrowWithoutAnEventDispatcher() {
    setUpViews(enableKeyEvents = true, attachEventDispatcher = false)
    root.requestChildFocus(firstChild, firstChild)

    root.dispatchKeyEvent(keyEvent(KeyEvent.ACTION_DOWN))
    root.dispatchJSKeyEvent(keyEvent(KeyEvent.ACTION_UP))

    verify(eventDispatcher, never()).dispatchEvent(any())
  }

  private companion object {
    const val SURFACE_ID = 11
    const val ROOT_TAG = 100
    const val FIRST_CHILD_TAG = 101
    const val SECOND_CHILD_TAG = 102
  }
}
