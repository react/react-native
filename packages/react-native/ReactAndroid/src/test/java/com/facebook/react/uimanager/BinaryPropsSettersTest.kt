/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import android.text.Layout
import android.view.View
import com.facebook.drawee.backends.pipeline.Fresco
import com.facebook.react.bridge.Dynamic
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableType
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.touch.JSResponderHandler
import com.facebook.react.uimanager.style.BorderRadiusProp
import com.facebook.react.views.image.ReactImageManager
import com.facebook.react.views.scroll.ReactHorizontalScrollViewManager
import com.facebook.react.views.scroll.ReactScrollViewManager
import com.facebook.react.views.text.PreparedLayoutTextViewManager
import com.facebook.react.views.text.ReactTextViewManager
import com.facebook.react.views.view.ReactViewManager
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowNativeMap
import com.facebook.testutils.shadows.ShadowReadableNativeArray
import com.facebook.testutils.shadows.ShadowReadableNativeMap
import com.facebook.testutils.shadows.ShadowSoLoader
import com.facebook.testutils.shadows.ShadowWritableNativeArray
import com.facebook.testutils.shadows.ShadowWritableNativeMap
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.Mockito.mockingDetails
import org.mockito.kotlin.spy
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/**
 * Every view manager that applies binary props calls, for every prop id C++ sends and every kind of
 * value, the setters reflection calls for the same value in a props map, with the same arguments.
 */
@RunWith(RobolectricTestRunner::class)
@Config(
    shadows =
        [
            ShadowSoLoader::class,
            ShadowNativeLoader::class,
            ShadowNativeMap::class,
            ShadowWritableNativeMap::class,
            ShadowReadableNativeMap::class,
            ShadowWritableNativeArray::class,
            ShadowReadableNativeArray::class,
        ],
)
class BinaryPropsSettersTest {
  private lateinit var context: ThemedReactContext

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val reactContext = ReactTestHelper.createTestReactApplicationContext()
    context = ThemedReactContext(reactContext, reactContext, null, -1)
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(reactContext)
    Fresco.initialize(reactContext)
  }

  @After
  fun tearDown() {
    Fresco.shutDown()
  }

  /** [fixture] names the component's tables in binary-props-tables.json. */
  private class Component(
      val manager: () -> ViewManager<View, *>,
      val names: Array<String>,
      val fixture: String = "View",
      val enumValues: (Int) -> Array<String>? = { null },
  )

  @Suppress("UNCHECKED_CAST")
  private val components =
      listOf(
          Component({ ReactViewManager() as ViewManager<View, *> }, emptyArray()),
          Component(
              { ReactTextViewManager() as ViewManager<View, *> },
              BinaryPropIds.Paragraph.NAMES,
              "Paragraph",
              BinaryPropIds.Paragraph::enumValues,
          ),
          Component(
              { PreparedLayoutTextViewManager() as ViewManager<View, *> },
              BinaryPropIds.Paragraph.NAMES,
              "Paragraph",
              BinaryPropIds.Paragraph::enumValues,
          ),
          Component(
              { ReactImageManager() as ViewManager<View, *> },
              BinaryPropIds.Image.NAMES,
              "Image",
              BinaryPropIds.Image::enumValues,
          ),
          Component(
              { ReactScrollViewManager() as ViewManager<View, *> },
              BinaryPropIds.ScrollView.NAMES,
              "ScrollView",
              BinaryPropIds.ScrollView::enumValues,
          ),
          Component(
              { ReactHorizontalScrollViewManager() as ViewManager<View, *> },
              BinaryPropIds.ScrollView.NAMES,
              "ScrollView",
              BinaryPropIds.ScrollView::enumValues,
          ),
      )

  @Test
  fun retainedContentOffsetComparesAcrossMapAndBinaryUpdates() {
    val manager = ReactScrollViewManager()
    val view = manager.createView(1, context, null, null, JSResponderHandler())
    val field =
        view.javaClass.getDeclaredField("currentContentOffset").apply { isAccessible = true }
    fun apply(x: Float) {
      val source =
          intArrayOf(
              BinaryPropIds.ScrollView.CONTENT_OFFSET shl 8 or 11,
              3,
              3,
              x.toBits(),
              11f.toBits(),
          )
      manager.experimental_updatePropertiesFromBinary(view, source, 0, source.size)
      source.fill(0)
    }
    apply(7f)
    val retained = field.get(view) as ReadableMap
    assertThat(retained.getDouble("x")).isEqualTo(7.0)
    manager.setContentOffset(view, JavaOnlyMap.of("x", 7.0, "y", 11.0))
    assertThat(field.get(view)).isSameAs(retained)
    val changed = JavaOnlyMap.of("x", 9.0, "y", 11.0)
    manager.setContentOffset(view, changed)
    assertThat(field.get(view)).isSameAs(changed)
    apply(9f)
    assertThat(field.get(view)).isSameAs(changed)
    apply(10f)
    assertThat((field.get(view) as ReadableMap).getDouble("x")).isEqualTo(10.0)
  }

  @Test
  fun everyIdCallsTheSettersReflectionCalls() {
    for (component in components) {
      for ((id, name) in ids(component)) {
        for ((record, value) in samples(component, id, name)) {
          val binary = applyBinary(component, intArrayOf(id shl 8 or record[0]) + record.drop(1))
          val map = applyMap(component, JavaOnlyMap.of(name, value))
          val description = "${component.manager().name} $name ${record.toList()}"
          if (map.error != null || binary.error != null) {
            assertThat(binary.error != null).describedAs(description).isEqualTo(map.error != null)
          } else {
            assertThat(binary).describedAs(description).isEqualTo(map)
          }
        }
      }
    }
  }

  /** Every prop a view manager has a setter for and that C++ sends reaches the setter. */
  @Test
  fun everySetterOfASentPropHasAnId() {
    for (component in components) {
      val manager = component.manager()
      val setterNames =
          ViewManagersPropertyCache.getNativePropSettersForViewManagerClass(manager.javaClass).keys
      val noRecords = applyBinary(component, intArrayOf())
      val covered =
          ids(component)
              .filter { (id, name) ->
                samples(component, id, name).any { (record, _) ->
                  applyBinary(component, intArrayOf(id shl 8 or record[0]) + record.drop(1)) !=
                      noRecords
                }
              }
              .map { it.second }

      assertThat(covered)
          .describedAs(manager.name)
          .containsExactlyInAnyOrderElementsOf(
              setterNames.intersect(ids(component).map { it.second }.toSet())
          )
    }
  }

  /**
   * textAlign has no setter: updateState reads it from the map of the latest props update, which a
   * binary update replaces with justificationModeFollowsTextAlign's setter-maintained field.
   */
  private fun ids(component: Component): List<Pair<Int, String>> =
      (BinaryPropIds.View.NAMES.mapIndexed { index, name -> index + 1 to name } +
              component.names.mapIndexed { index, name -> index + 512 to name })
          .filter { (id, _) ->
            id <= BinaryPropIds.View.ON_SAFE_AREA_INSETS_CHANGE ||
                id >= BinaryPropIds.View.BORDER_BLOCK_WIDTH
          }
          .filterNot {
            component.names === BinaryPropIds.Paragraph.NAMES && it.second == "textAlign"
          }

  /**
   * An enum prop's Int is the index of its string, which the map path carries. A struct prop also
   * gets a struct of all its fields and one of its required fields, from the layouts
   * binary-props-tables.json lists.
   */
  private fun samples(component: Component, id: Int, name: String): List<Pair<IntArray, Any?>> {
    val values = if (id < 512) BinaryPropIds.View.enumValues(id) else component.enumValues(id)
    val enums =
        if (values == null) SAMPLES
        else
            SAMPLES.filter { (record, _) -> record[0] != BinaryProps.INT } +
                values.mapIndexed { index, value -> intArrayOf(BinaryProps.INT, index) to value }
    val layout =
        BinaryPropsStructSamples.structs(if (id < 512) "View" else component.fixture)[name]
            ?: return enums
    return enums +
        BinaryPropsStructSamples.samples(layout).map { (token, value) -> token to javaOnly(value) }
  }

  /** The map path's ReadableMap and ReadableArray of a plain value. */
  private fun javaOnly(value: Any?): Any? =
      when (value) {
        is Map<*, *> ->
            JavaOnlyMap.of(
                *value.entries.flatMap { (key, item) -> listOf(key, javaOnly(item)) }.toTypedArray()
            )
        is List<*> -> JavaOnlyArray.from(value.map(::javaOnly))
        else -> value
      }

  @Test
  fun justificationModeFollowsTextAlign() {
    val manager = ReactTextViewManager()
    val view = manager.createView(1, context, null, null, JSResponderHandler())
    val justify =
        intArrayOf(
            BinaryPropIds.Paragraph.TEXT_ALIGN shl 8 or BinaryProps.INT,
            BinaryPropIds.Paragraph.TEXT_ALIGN_VALUES.indexOf("justified"),
        )
    val left = intArrayOf(BinaryPropIds.Paragraph.TEXT_ALIGN shl 8 or BinaryProps.NULL)

    manager.experimental_updatePropertiesFromBinary(view, justify, 0, justify.size)
    val justified = view.justificationMode
    manager.experimental_updatePropertiesFromBinary(view, left, 0, left.size)

    assertThat(justified).isEqualTo(Layout.JUSTIFICATION_MODE_INTER_WORD)
    assertThat(view.justificationMode).isEqualTo(Layout.JUSTIFICATION_MODE_NONE)
  }

  private data class Outcome(val calls: List<String>, val radii: List<Any?>, val error: String?)

  private fun applyBinary(component: Component, records: IntArray): Outcome {
    val manager = spy(component.manager())
    val view = manager.createView(1, context, null, null, JSResponderHandler())
    return outcome(manager, view) {
      manager.experimental_updatePropertiesFromBinary(view, records, 0, records.size)
    }
  }

  private fun applyMap(component: Component, props: ReadableMap): Outcome {
    val manager = spy(component.manager())
    val view = manager.createView(1, context, null, null, JSResponderHandler())
    return outcome(manager, view) { manager.updateProperties(view, ReactStylesDiffMap(props)) }
  }

  /** Border radii are applied without their `@ReactProp` setter, so they are compared by value. */
  private fun outcome(manager: ViewManager<View, *>, view: View, apply: () -> Unit): Outcome {
    val skipped = mockingDetails(manager).invocations.size
    val error =
        try {
          apply()
          null
        } catch (e: Exception) {
          e.javaClass.simpleName
        }
    val calls =
        mockingDetails(manager)
            .invocations
            .drop(skipped)
            .filterNot {
              it.method.name in NOT_SETTERS ||
                  it.method.name.startsWith("updateProperties") ||
                  it.method.name.startsWith("experimental_") ||
                  it.method.name.startsWith("setBorderRadius")
            }
            .map { invocation ->
              invocation.method.name + invocation.arguments.map(::normalize).toString()
            }
    val radii = BorderRadiusProp.entries.map { BackgroundStyleApplicator.getBorderRadius(view, it) }
    return Outcome(calls, radii, error)
  }

  private fun normalize(argument: Any?): Any? =
      when (argument) {
        is View -> "view"
        is ReadableArray -> normalize(argument.toArrayList())
        is ReadableMap -> normalize(argument.toHashMap())
        is List<*> -> argument.map(::normalize)
        is Map<*, *> ->
            argument.entries.associate { "${it.key}" to normalize(it.value) }.toSortedMap()
        is Dynamic ->
            when (argument.type) {
              ReadableType.Null -> "Dynamic:null"
              ReadableType.Boolean -> argument.asBoolean()
              ReadableType.Number -> argument.asDouble()
              ReadableType.String -> argument.asString()
              ReadableType.Map -> normalize(argument.asMap())
              ReadableType.Array -> normalize(argument.asArray())
            }
        else -> argument
      }

  private companion object {
    val NOT_SETTERS = setOf("getName", "getDelegate", "onAfterUpdateTransaction", "getNativeProps")

    /** A binary value token and the value the map path carries for it. */
    val SAMPLES: List<Pair<IntArray, Any?>> =
        listOf(
            intArrayOf(BinaryProps.NULL) to null,
            intArrayOf(BinaryProps.BOOL, 1) to true,
            intArrayOf(BinaryProps.BOOL, 0) to false,
            intArrayOf(BinaryProps.INT, 7) to 7.0,
            intArrayOf(BinaryProps.INT, -1) to -1.0,
            intArrayOf(BinaryProps.FLOAT, 0.5f.toRawBits()) to 0.5,
            intArrayOf(BinaryProps.DOUBLE, 0x40040000, 0) to 2.5,
            intArrayOf(BinaryProps.PERCENT, 25f.toRawBits()) to "25.0%",
            intArrayOf(BinaryProps.STRING, 1, 'a'.code) to "a",
            intArrayOf(BinaryProps.ARRAY, 1, 3, BinaryProps.STRING, 1, 'a'.code) to
                JavaOnlyArray.of("a"),
            intArrayOf(
                BinaryProps.MAP,
                1,
                7,
                BinaryProps.STRING,
                3,
                't'.code,
                'o'.code,
                'p'.code,
                BinaryProps.FLOAT,
                1f.toRawBits(),
            ) to JavaOnlyMap.of("top", 1.0),
        )
  }
}
