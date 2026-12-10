/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")

package com.facebook.react.uimanager

import android.view.View
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableNativeMap
import com.facebook.react.uimanager.annotations.ReactProp
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.mock
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class, ShadowNativeLoader::class])
class ViewManagerPropertyUpdaterTest {

  @After
  fun tearDown() {
    ViewManagerPropertyUpdater.clear()
  }

  @Test
  fun updateProps_withReadableNativeMap_usesArrayFastPathWithoutEntryIterator() {
    val map =
        FakeReadableNativeMap(
            keys = arrayOf("opacity", "testID", "nullableProp"),
            values = arrayOf(0.5, "row-1", null),
        )
    val delegate = RecordingDelegate()

    ViewManagerPropertyUpdater.updateProps(delegate, mock<View>(), ReactStylesDiffMap(map))

    assertThat(delegate.received)
        .containsExactly(
            "opacity" to 0.5,
            "testID" to "row-1",
            "nullableProp" to null,
        )
    assertThat(map.getKeysArrayCalls).isEqualTo(1)
    assertThat(map.getValuesArrayCalls).isEqualTo(1)
    assertThat(map.entryIteratorCalls).isZero()
  }

  @Test
  fun updateProps_withEmptyReadableNativeMap_skipsValuesImport() {
    val map = FakeReadableNativeMap(keys = emptyArray(), values = emptyArray())
    val delegate = RecordingDelegate()

    ViewManagerPropertyUpdater.updateProps(delegate, mock<View>(), ReactStylesDiffMap(map))

    assertThat(delegate.received).isEmpty()
    assertThat(map.getKeysArrayCalls).isEqualTo(1)
    assertThat(map.getValuesArrayCalls).isZero()
    assertThat(map.entryIteratorCalls).isZero()
  }

  @Test
  fun updateProps_withReadableNativeMapReturningNullArrays_fallsBackToEntryIterator() {
    val fallback = JavaOnlyMap.of("opacity", 0.25, "testID", "fallback-view")
    val map =
        FakeReadableNativeMap(
            keys = null,
            values = null,
            fallbackMap = fallback,
        )
    val delegate = RecordingDelegate()

    ViewManagerPropertyUpdater.updateProps(delegate, mock<View>(), ReactStylesDiffMap(map))

    assertThat(delegate.received)
        .containsExactlyInAnyOrder(
            "opacity" to 0.25,
            "testID" to "fallback-view",
        )
    assertThat(map.entryIteratorCalls).isEqualTo(1)
  }

  @Test
  fun updateProps_withViewManagerAndReadableNativeMap_setsReactPropsViaFastPath() {
    val manager = RecordingViewManager()
    val view = View(RuntimeEnvironment.getApplication())
    val map =
        FakeReadableNativeMap(
            keys = arrayOf("label", "count"),
            values = arrayOf("hello", 3.0),
        )

    ViewManagerPropertyUpdater.updateProps(manager, view, ReactStylesDiffMap(map))

    assertThat(manager.lastLabel).isEqualTo("hello")
    assertThat(manager.lastCount).isEqualTo(3)
    assertThat(map.entryIteratorCalls).isZero()
  }

  @Test
  fun updateProperties_onViewManagerWithReadableNativeMap_usesFastPathWithoutEntryIterator() {
    val manager = RecordingViewManager()
    val view = View(RuntimeEnvironment.getApplication())
    val map =
        FakeReadableNativeMap(
            keys = arrayOf("label", "count"),
            values = arrayOf("world", 7.0),
        )

    manager.updateProperties(view, ReactStylesDiffMap(map))

    assertThat(manager.lastLabel).isEqualTo("world")
    assertThat(manager.lastCount).isEqualTo(7)
    assertThat(map.getKeysArrayCalls).isEqualTo(1)
    assertThat(map.getValuesArrayCalls).isEqualTo(1)
    assertThat(map.entryIteratorCalls).isZero()
  }

  @Test
  fun updateProps_withJavaOnlyMap_updatesPropsNormally() {
    val delegate = RecordingDelegate()

    ViewManagerPropertyUpdater.updateProps(
        delegate,
        mock<View>(),
        ReactStylesDiffMap(JavaOnlyMap.of("title", "abc")),
    )

    assertThat(delegate.received).containsExactly("title" to "abc")
  }

  private class RecordingDelegate : ViewManagerDelegate<View> {
    val received = mutableListOf<Pair<String, Any?>>()

    @Suppress("ACCIDENTAL_OVERRIDE")
    override fun setProperty(view: View, propName: String, value: Any?) {
      received.add(propName to value)
    }

    @Suppress("ACCIDENTAL_OVERRIDE")
    override fun receiveCommand(view: View, commandName: String, args: ReadableArray) = Unit
  }

  private class FakeReadableNativeMap(
      private val keys: Array<String>?,
      private val values: Array<Any?>?,
      private val fallbackMap: JavaOnlyMap = JavaOnlyMap(),
  ) : ReadableNativeMap() {
    var getKeysArrayCalls: Int = 0
    var getValuesArrayCalls: Int = 0
    var entryIteratorCalls: Int = 0

    override fun getKeysArray(): Array<String>? {
      getKeysArrayCalls++
      return keys
    }

    override fun getValuesArray(): Array<out Any?>? {
      getValuesArrayCalls++
      return values
    }

    override val entryIterator: Iterator<Map.Entry<String, Any>>
      get() {
        entryIteratorCalls++
        @Suppress("UNCHECKED_CAST")
        return fallbackMap.entryIterator as Iterator<Map.Entry<String, Any>>
      }
  }

  private class RecordingViewManager : SimpleViewManager<View>() {
    var lastLabel: String? = null
    var lastCount: Int = 0

    override fun getName(): String = "RecordingView"

    override fun createViewInstance(reactContext: ThemedReactContext): View = mock()

    @ReactProp(name = "label")
    fun setLabel(view: View, label: String?) {
      lastLabel = label
    }

    @ReactProp(name = "count")
    fun setCount(view: View, count: Int) {
      lastCount = count
    }
  }
}
