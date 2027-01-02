/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.text.Layout
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.common.mapbuffer.MapBuffer
import com.facebook.react.common.mapbuffer.ReadableMapBuffer
import com.facebook.react.common.mapbuffer.WritableMapBuffer
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ReactStylesDiffMap
import com.facebook.react.uimanager.StateWrapper
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.AdditionalAnswers.delegatesTo
import org.mockito.Mockito.doReturn
import org.mockito.Mockito.mock
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/**
 * [ReactTextViewManager.updateState] receives only the latest props diff with props diffing, so
 * text alignment must come from the paragraph state.
 */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34], shadows = [ShadowSoLoader::class, ShadowNativeLoader::class])
class ReactTextViewManagerStateTest {

  private lateinit var manager: ReactTextViewManager
  private lateinit var view: ReactTextView

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val context = createTestReactApplicationContext()
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(context)
    manager = ReactTextViewManager()
    view = manager.createViewInstance(ThemedReactContext(context, context, null, -1))
  }

  @After
  fun tearDown() {
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun `justified paragraph state is justified when the props diff has no textAlign`() {
    val update = updateState(stateWithAlignment("justify"))

    assertThat(update.justificationMode).isEqualTo(Layout.JUSTIFICATION_MODE_INTER_WORD)
  }

  @Test
  fun `non-justified paragraph state clears justification`() {
    view.justificationMode = Layout.JUSTIFICATION_MODE_INTER_WORD

    val update = updateState(stateWithAlignment("left"))

    assertThat(update.justificationMode).isEqualTo(Layout.JUSTIFICATION_MODE_NONE)
  }

  private fun updateState(state: MapBuffer): ReactTextUpdate {
    val stateWrapper = mock(StateWrapper::class.java)
    doReturn(readable(state)).`when`(stateWrapper).stateDataMapBuffer
    return manager.updateState(view, ReactStylesDiffMap(JavaOnlyMap()), stateWrapper)
        as ReactTextUpdate
  }

  private fun stateWithAlignment(alignment: String): MapBuffer {
    val textAttributes =
        WritableMapBuffer()
            .put(TextAttributeProps.TA_KEY_FONT_SIZE, 16.0)
            .put(TextAttributeProps.TA_KEY_ALIGNMENT, alignment)
    val fragment =
        WritableMapBuffer()
            .put(TextLayoutManager.FR_KEY_STRING, "Justified text")
            .put(TextLayoutManager.FR_KEY_REACT_TAG, 1)
            .put(TextLayoutManager.FR_KEY_TEXT_ATTRIBUTES, textAttributes)
    val attributedString =
        WritableMapBuffer()
            .put(TextLayoutManager.AS_KEY_FRAGMENTS, WritableMapBuffer().put(0, fragment))
            .put(TextLayoutManager.AS_KEY_BASE_ATTRIBUTES, textAttributes)
    val paragraphAttributes =
        WritableMapBuffer()
            .put(TextLayoutManager.PA_KEY_MINIMUM_FONT_SIZE, 0.0)
            .put(TextLayoutManager.PA_KEY_ELLIPSIZE_MODE, "tail")
            .put(TextLayoutManager.PA_KEY_TEXT_BREAK_STRATEGY, "highQuality")
    return WritableMapBuffer()
        .put(TX_STATE_KEY_ATTRIBUTED_STRING, attributedString)
        .put(TX_STATE_KEY_PARAGRAPH_ATTRIBUTES, paragraphAttributes)
  }

  private fun readable(buffer: MapBuffer): ReadableMapBuffer {
    val result = mock(ReadableMapBuffer::class.java, delegatesTo<Any>(buffer))
    for (entry in buffer) {
      if (entry.type == MapBuffer.DataType.MAP) {
        doReturn(readable(entry.mapBufferValue)).`when`(result).getMapBuffer(entry.key)
      }
    }
    return result
  }

  private companion object {
    const val TX_STATE_KEY_ATTRIBUTED_STRING = 0
    const val TX_STATE_KEY_PARAGRAPH_ATTRIBUTES = 1
  }
}
