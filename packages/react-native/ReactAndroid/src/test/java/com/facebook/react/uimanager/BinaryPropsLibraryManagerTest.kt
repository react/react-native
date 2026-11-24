/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import com.facebook.react.R
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableNativeMap
import com.facebook.react.bridge.WritableMap
import com.facebook.react.bridge.WritableNativeMap
import com.facebook.react.common.mapbuffer.ReadableMapBuffer
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowNativeMap
import com.facebook.testutils.shadows.ShadowReadableNativeArray
import com.facebook.testutils.shadows.ShadowReadableNativeMap
import com.facebook.testutils.shadows.ShadowSoLoader
import com.facebook.testutils.shadows.ShadowWritableNativeArray
import com.facebook.testutils.shadows.ShadowWritableNativeMap
import org.assertj.core.api.Assertions.assertThat
import org.json.JSONArray
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(
    shadows =
        [
            ShadowSoLoader::class,
            ShadowNativeLoader::class,
            ShadowNativeMap::class,
            ShadowReadableNativeMap::class,
            ShadowWritableNativeMap::class,
            ShadowReadableNativeArray::class,
            ShadowWritableNativeArray::class,
        ]
)
class BinaryPropsLibraryManagerTest {
  private lateinit var context: ThemedReactContext

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val react = ReactTestHelper.createTestReactApplicationContext()
    context = ThemedReactContext(react, react, null, -1)
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(react)
  }

  @Test
  fun generatedRichSetterRetainsCppStructArraysUnionsAndMixed() {
    val fixtures =
        JSONArray(
            checkNotNull(javaClass.getResource("binary-props-generated-compact.json")).readText()
        )
    val fixture =
        (0 until fixtures.length())
            .map { fixtures.getJSONObject(it) }
            .first { it.getString("component") == "BinaryPropsRichFixture" }
    var current: ReadableMap? = null
    var calls = 0
    val manager =
        object : BinaryPropsRichFixtureManager() {
          override fun setConfig(view: android.view.View, value: ReadableMap?) {
            current = value
            calls++
          }
        }
    val view =
        manager.createView(1, context, null, null, com.facebook.react.touch.JSResponderHandler())
    val words = fixture.getJSONArray("ints")
    val source = IntArray(words.length()) { words.getInt(it) }
    manager.experimental_updatePropertiesFromBinary(view, source, 0, source.size)
    source.fill(0)
    val retained = checkNotNull(current)
    assertThat(calls).isEqualTo(1)
    assertThat(retained.getArray("choices")?.toArrayList()).containsExactly("first", "second")
    assertThat(retained.getArray("colors")?.getInt(0)).isEqualTo(-16776961)
    assertThat(retained.getArray("offsets")?.getMap(0)?.getDouble("x")).isEqualTo(2.0)
    assertThat(retained.getArray("dimensions")?.getString(1)).isEqualTo("0.03125%")
    assertThat(retained.getArray("dimensions")?.getString(2)).isEqualTo("auto")
    val nested = checkNotNull(retained.getArray("nested")?.getArray(0)?.getMap(0))
    assertThat(nested.getString("label")).isEqualTo("nested")
    assertThat(nested.getDouble("weight")).isEqualTo(0.0)
    assertThat(nested.getMap("payload")?.getArray("a")?.getBoolean(0)).isTrue()
    assertThat(nested.getMap("payload")?.getArray("a")?.isNull(1)).isTrue()
    assertThat(retained.getMap("image")?.getMap("headers")?.getString("Accept"))
        .isEqualTo("image/png")
    assertThat(retained.getDouble("level")).isEqualTo(2.0)
    val empty = intArrayOf(512 shl 8 or 11, 2, 64, 0)
    manager.experimental_updatePropertiesFromBinary(view, empty, 0, empty.size)
    assertThat(current?.hasKey("choices")).isFalse()
    assertThat(current?.getDouble("level")).isEqualTo(0.0)
    manager.experimental_updatePropertiesFromBinary(view, intArrayOf(512 shl 8), 0, 1)
    assertThat(current).isNull()
    assertThat(calls).isEqualTo(3)
    assertThat(retained.getMap("image")?.getString("uri"))
        .isEqualTo("https://example.com/image.png")
  }

  @Test
  fun independentCppWriterMatchesTheOuterWrapperAndSchemaFallback() {
    val fixtures =
        JSONArray(
            checkNotNull(javaClass.getResource("binary-props-generated-compact.json")).readText()
        )
    val fixture =
        (0 until fixtures.length())
            .map { fixtures.getJSONObject(it) }
            .first { it.getString("component") == "NativeLibrary" }
    val words = fixture.getJSONArray("ints")
    val source = IntArray(words.length()) { words.getInt(it) }
    for (group in listOf(false, true)) {
      val manager = BinaryPropsLibraryManager(group)
      val view = manager.createViewInstance(context)
      val input = source.clone()
      manager.experimental_updatePropertiesFromBinary(view, input, 0, input.size)
      input.fill(0)
      val values = manager.values(view)
      assertThat(values.label).isEqualTo("cpp")
      assertThat(values.data?.getInt("x")).isEqualTo(7)
      assertThat(values.data?.getString("unit")).isEqualTo("0.03125%")
      assertThat(values.items?.getMap(0)?.getString("unit")).isEqualTo("0.03125%")
      assertThat(values.afterCount).isEqualTo(1)
      assertThat(values.calls).contains("custom.data", "custom.items", "custom.label")
      assertThat(values.composed).isEqualTo("cpp:null:7:null")
    }
    val manager = BinaryPropsLibraryManager(binary = false)
    val view = manager.createViewInstance(context)
    val fallback =
        BinaryProps.decode(
            source,
            0,
            source.size,
            "NativeLibrary",
            manager,
            loadSchema = { fixture.getJSONObject("schema").toString() },
        )
    manager.updateProperties(view, ReactStylesDiffMap(fallback))
    assertThat(manager.values(view).label).isNull()
    assertThat(manager.values(view).data?.getString("unit")).isEqualTo("0.03125%")
    assertThat(manager.values(view).mapCount).isEqualTo(1)
    assertThat(manager.values(view).afterCount).isEqualTo(1)
  }

  @Test
  fun delegateLessWrappersRefreshPropsAndStateOnceForSimpleAndGroupViews() {
    for (group in listOf(false, true)) {
      val manager = BinaryPropsLibraryManager(group)
      val view = manager.createViewInstance(context)
      val values = manager.values(view)
      manager.updateProperties(
          view,
          ReactStylesDiffMap(
              JavaOnlyMap.of("label", "map", "data", JavaOnlyMap.of("x", 2), "opacity", .2)
          ),
      )
      val state = BinaryPropsLibraryState("one")
      manager.updateExtraData(view, manager.updateState(view, null, state))
      assertThat(values.composed).isEqualTo("map:one:2:null")
      values.calls.clear()
      val source =
          BinaryPropsLibraryWire.raw(
              linkedMapOf("label" to "binary", "mixed" to mapOf("list" to listOf(1, null, "😀")))
          ) +
              BinaryPropsLibraryWire.point(7) +
              BinaryPropsLibraryWire.items(9) +
              BinaryPropsLibraryWire.opacity(.5f)
      manager.experimental_updatePropertiesFromBinary(view, source, 0, source.size)
      assertThat(values.afterCount).isEqualTo(2)
      assertThat(values.calls.indexOf("state-props"))
          .isLessThan(values.calls.indexOf("base.opacity"))
      assertThat(values.calls.last()).isEqualTo("after")
      assertThat(values.composed).isEqualTo("binary:one:7:null")
      assertThat(view.alpha).isEqualTo(.5f)
      source.fill(0)
      assertThat(values.data?.getInt("x")).isEqualTo(7)
      assertThat(values.items?.getMap(0)?.getInt("x")).isEqualTo(9)
      assertThat((values.mixed as ReadableMap).getArray("list")?.getString(2)).isEqualTo("😀")
      val propsOnly =
          BinaryPropsLibraryWire.raw(mapOf("label" to "new")) + BinaryPropsLibraryWire.point(11)
      manager.experimental_updatePropertiesFromBinary(view, propsOnly, 0, propsOnly.size)
      assertThat(values.composed).isEqualTo("new:one:11:null")
      assertThat(values.afterCount).isEqualTo(3)
      val nextState = BinaryPropsLibraryState("two")
      manager.updateExtraData(view, manager.updateState(view, null, nextState))
      assertThat(values.extra).isEqualTo("new:two:11:null")
      val resets =
          BinaryPropsLibraryWire.raw(mapOf("label" to null, "items" to null, "mixed" to null)) +
              intArrayOf(512 shl 8)
      manager.experimental_updatePropertiesFromBinary(view, resets, 0, resets.size)
      assertThat(values.label).isNull()
      assertThat(values.data).isNull()
      assertThat(values.items).isNull()
      assertThat(values.mixed).isNull()
      assertThat(values.afterCount).isEqualTo(4)
      manager.experimental_updatePropertiesFromBinary(view, intArrayOf(), 0, 0)
      assertThat(values.afterCount).isEqualTo(5)
      manager.updateProperties(
          view,
          ReactStylesDiffMap(JavaOnlyMap.of("label", "last", "data", JavaOnlyMap.of("x", 3))),
      )
      assertThat(values.composed).isEqualTo("last:two:3:null")
      assertThat(values.afterCount).isEqualTo(6)
    }
  }

  @Test
  fun ownedMapOverridesAndGenuineBaseOverridesFinishInOneTransaction() {
    val manager = BinaryPropsLibraryManager(ownsOpacity = true)
    val view = manager.createViewInstance(context)
    val source =
        BinaryPropsLibraryWire.raw(mapOf("label" to "wire", "opacity" to .25)) +
            BinaryPropsLibraryWire.point(7) +
            BinaryPropsLibraryWire.opacity(.3f)
    val overrides =
        JavaOnlyMap.of(
            "label",
            "override",
            "opacity",
            .9,
            "data",
            JavaOnlyMap.of("x", 11),
            "testID",
            "base",
        )
    manager.experimental_updatePropertiesFromBinary(view, source, 0, source.size, overrides)
    val values = manager.values(view)
    assertThat(values.composed).isEqualTo("override:null:11:0.9")
    assertThat(values.afterCount).isEqualTo(1)
    assertThat(view.alpha).isEqualTo(1f)
    assertThat(view.getTag(R.id.react_test_id)).isEqualTo("base")
    assertThat(values.calls).doesNotContain("base.opacity")
  }
}

internal class BinaryPropsLibraryState(suffix: String) : StateWrapper {
  private val data = WritableNativeMap().apply { putString("suffix", suffix) }
  var destroyed = 0
  override val stateData: ReadableNativeMap = data
  override val stateDataMapBuffer: ReadableMapBuffer? = null

  override fun updateState(map: WritableMap) = error("Unexpected state write")

  override fun updateState(map: WritableMap, updateMode: StateWrapper.UpdateMode) =
      error("Unexpected state write")

  override fun destroyState() {
    destroyed++
  }
}
