/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.textinput

import android.text.SpannableString
import android.util.DisplayMetrics
import android.view.Gravity
import androidx.core.content.res.ResourcesCompat.ID_NULL
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactSoftExceptionLogger
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.mapbuffer.WritableMapBuffer
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.StateWrapper
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.views.text.ReactTextUpdate
import com.facebook.react.views.text.TextLayoutManager
import com.facebook.yoga.YogaMeasureMode
import com.facebook.yoga.YogaMeasureOutput
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.mock
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment

@RunWith(RobolectricTestRunner::class)
class ReactEditTextSpannableCacheTest {

  private val oldRuntime = mock<ReactApplicationContext>()
  private val newRuntime = mock<ReactApplicationContext>()
  private val softExceptions = mutableListOf<Throwable>()
  private val softExceptionListener =
      ReactSoftExceptionLogger.ReactSoftExceptionListener { _, cause -> softExceptions.add(cause) }

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics())
    ReactSoftExceptionLogger.addListener(softExceptionListener)
  }

  @After
  fun tearDown() {
    ReactSoftExceptionLogger.removeListener(softExceptionListener)
    TextLayoutManager.destroySpannableCache(oldRuntime)
    TextLayoutManager.destroySpannableCache(newRuntime)
  }

  @Test
  fun `a view from a destroyed runtime does not evict a new runtime's spannable for the same tag`() {
    TextLayoutManager.createSpannableCache(oldRuntime)
    val staleView = createViewWithCachedText(oldRuntime)
    TextLayoutManager.destroySpannableCache(oldRuntime)
    TextLayoutManager.createSpannableCache(newRuntime)
    createViewWithCachedText(newRuntime)

    runFinalizer(staleView)

    assertThat(YogaMeasureOutput.getHeight(measureCachedText(newRuntime))).isPositive()
  }

  @Test
  fun `measuring after the runtime's cache is destroyed returns zero`() {
    TextLayoutManager.createSpannableCache(oldRuntime)
    createViewWithCachedText(oldRuntime)
    TextLayoutManager.destroySpannableCache(oldRuntime)

    assertThat(measureCachedText(oldRuntime)).isEqualTo(YogaMeasureOutput.make(0f, 0f))
    assertThat(softExceptions).isEmpty()
  }

  @Test
  fun `measuring after the view's finalizer evicted it returns zero and logs a soft exception`() {
    TextLayoutManager.createSpannableCache(newRuntime)
    runFinalizer(createViewWithCachedText(newRuntime))

    assertThat(measureCachedText(newRuntime)).isEqualTo(YogaMeasureOutput.make(0f, 0f))
    assertThat(softExceptions).hasSize(1)
  }

  private fun createViewWithCachedText(runtime: ReactApplicationContext): ReactEditText {
    val themedContext =
        ThemedReactContext(runtime, RuntimeEnvironment.getApplication(), null, ID_NULL)
    val view = ReactTextInputManager().createViewInstance(themedContext)
    view.id = TAG
    view.stateWrapper = mock<StateWrapper>()
    view.maybeSetTextFromState(
        ReactTextUpdate(
            SpannableString("text"),
            0,
            view.gravity and Gravity.HORIZONTAL_GRAVITY_MASK,
            0,
            0,
        ),
    )
    return view
  }

  private fun runFinalizer(view: ReactEditText) {
    ReactEditText::class.java.getDeclaredMethod("finalize").apply { isAccessible = true }(view)
  }

  @OptIn(UnstableReactNativeAPI::class)
  private fun measureCachedText(runtime: ReactApplicationContext): Long =
      TextLayoutManager.measureText(
          RuntimeEnvironment.getApplication().assets,
          0,
          WritableMapBuffer().put(TextLayoutManager.AS_KEY_CACHE_ID, TAG),
          WritableMapBuffer()
              .put(TextLayoutManager.PA_KEY_TEXT_BREAK_STRATEGY, "simple")
              .put(TextLayoutManager.PA_KEY_HYPHENATION_FREQUENCY, "none"),
          100f,
          YogaMeasureMode.EXACTLY,
          100f,
          YogaMeasureMode.EXACTLY,
          null,
          null,
          null,
          runtime,
      )

  private companion object {
    const val TAG = 42
  }
}
