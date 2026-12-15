/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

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
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.touch.JSResponderHandler
import com.facebook.react.uimanager.style.BorderRadiusProp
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
class BinaryPropsViewSettersTest {
  private lateinit var context: ThemedReactContext

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun overrideBySynchronousMountPropsAtMountingAndroid(): Boolean = false
        }
    )
    val reactContext = ReactTestHelper.createTestReactApplicationContext()
    context = ThemedReactContext(reactContext, reactContext, null, -1)
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(reactContext)
    Fresco.initialize(reactContext)
  }

  @After
  fun tearDown() {
    Fresco.shutDown()
  }

  private class Component(
      val manager: () -> ViewManager<View, *>,
      val names: Array<String>,
      val fixture: String = "View",
      val enumValues: (Int) -> Array<String>? = { null },
  )

  @Suppress("UNCHECKED_CAST")
  private val components =
      listOf(Component({ ReactViewManager() as ViewManager<View, *> }, emptyArray()))

  @Test
  fun binaryTransformTransitionsMatchMapPropertiesAndRetainSource() {
    val manager = ReactViewManager()
    val actual = manager.createView(1, context, null, null, JSResponderHandler())
    val expected = manager.createView(2, context, null, null, JSResponderHandler())
    actual.layout(0, 0, 320, 240)
    expected.layout(0, 0, 320, 240)
    fun compare() {
      assertThat(
              listOf(
                  actual.translationX,
                  actual.translationY,
                  actual.rotation,
                  actual.rotationX,
                  actual.rotationY,
                  actual.scaleX,
                  actual.scaleY,
                  actual.cameraDistance,
                  actual.alpha,
              )
          )
          .isEqualTo(
              listOf(
                  expected.translationX,
                  expected.translationY,
                  expected.rotation,
                  expected.rotationX,
                  expected.rotationY,
                  expected.scaleX,
                  expected.scaleY,
                  expected.cameraDistance,
                  expected.alpha,
              )
          )
      val actualMatrix = FloatArray(9)
      val expectedMatrix = FloatArray(9)
      actual.matrix.getValues(actualMatrix)
      expected.matrix.getValues(expectedMatrix)
      assertThat(actualMatrix).containsExactly(*expectedMatrix)
      val actualSkew =
          actual.getTag(com.facebook.react.R.id.skew_animation_matrix) as? android.graphics.Matrix
      val expectedSkew =
          expected.getTag(com.facebook.react.R.id.skew_animation_matrix) as? android.graphics.Matrix
      assertThat(actualSkew == null).isEqualTo(expectedSkew == null)
      if (actualSkew != null && expectedSkew != null) {
        actualSkew.getValues(actualMatrix)
        expectedSkew.getValues(expectedMatrix)
        assertThat(actualMatrix).containsExactly(*expectedMatrix)
      }
    }
    fun mapUpdate(map: JavaOnlyMap) = manager.updateProperties(expected, ReactStylesDiffMap(map))
    fun binaryUpdate(words: IntArray) =
        manager.experimental_updatePropertiesFromBinary(actual, words, 0, words.size)
    fun transform(vararg ops: Pair<Int, Double>) {
      val record = binaryTransform(*ops) as BinaryReadableArray
      val maps = JavaOnlyArray()
      for ((op, amount) in ops) maps.pushMap(
          JavaOnlyMap.of(BinaryPropIds.TransformOperation.NAMES[op], amount)
      )
      binaryUpdate(record.buffer)
      mapUpdate(JavaOnlyMap.of("transform", maps))
      assertThat(actual.getTag(com.facebook.react.R.id.transform))
          .isInstanceOf(BinaryReadableArray::class.java)
      compare()
    }
    val op = BinaryPropIds.TransformOperation
    transform(op.ROTATE_Z to .4, op.SCALE_X to -2.0, op.TRANSLATE_X to 7.0)
    transform(op.PERSPECTIVE to 500.0, op.ROTATE_Y to .7)
    transform(op.SKEW_X to .2, op.SCALE_Y to 2.0)
    transform(op.ROTATE_X to .3, op.ROTATE_Y to -.2)
    manager.updateProperties(
        actual,
        ReactStylesDiffMap(JavaOnlyMap.of("opacity", .4, "backfaceVisibility", "hidden")),
    )
    mapUpdate(JavaOnlyMap.of("opacity", .4, "backfaceVisibility", "hidden"))
    transform(op.ROTATE_Y to Math.PI)
    transform(op.ROTATE_Y to .3)
    val sourceMap = JavaOnlyMap.of("transform", JavaOnlyArray.of(JavaOnlyMap.of("translateX", 9.0)))
    manager.updateProperties(actual, ReactStylesDiffMap(sourceMap))
    mapUpdate(sourceMap)
    compare()
    transform(op.ROTATE_Z to .2)
    val origin =
        intArrayOf(
            BinaryPropIds.View.TRANSFORM_ORIGIN shl 8 or 7,
            3,
            5,
            3,
            10f.toBits(),
            3,
            20f.toBits(),
            0,
        )
    binaryUpdate(origin)
    mapUpdate(JavaOnlyMap.of("transformOrigin", JavaOnlyArray.of(10.0, 20.0, null)))
    compare()
    val simple = (binaryTransform(op.ROTATE_Z to .5) as BinaryReadableArray).buffer
    binaryUpdate(origin + simple)
    mapUpdate(
        JavaOnlyMap.of(
            "transformOrigin",
            JavaOnlyArray.of(10.0, 20.0, null),
            "transform",
            JavaOnlyArray.of(JavaOnlyMap.of("rotateZ", .5)),
        )
    )
    compare()
    val clearedOrigin = intArrayOf(BinaryPropIds.View.TRANSFORM_ORIGIN shl 8 or 7, 3, 4, 0, 0, 2, 0)
    binaryUpdate(simple + clearedOrigin)
    mapUpdate(
        JavaOnlyMap.of(
            "transformOrigin",
            JavaOnlyArray.of(null, null, 0),
            "transform",
            JavaOnlyArray.of(JavaOnlyMap.of("rotateZ", .5)),
        )
    )
    compare()
    actual.layout(0, 0, 640, 480)
    expected.layout(0, 0, 640, 480)
    compare()
    binaryUpdate(intArrayOf(BinaryPropIds.View.TRANSFORM shl 8))
    mapUpdate(JavaOnlyMap.of("transform", null))
    compare()
    assertThat(actual.cameraDistance).isEqualTo(0f)
    assertThat(actual.getTag(com.facebook.react.R.id.transform)).isNull()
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

  private fun ids(component: Component): List<Pair<Int, String>> =
      BinaryPropIds.View.NAMES.mapIndexed { index, name -> index + 1 to name }
          .filter { (id, _) ->
            id <= BinaryPropIds.View.ON_SAFE_AREA_INSETS_CHANGE ||
                id >= BinaryPropIds.View.BORDER_BLOCK_WIDTH
          }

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

  private fun javaOnly(value: Any?): Any? =
      when (value) {
        is Map<*, *> ->
            JavaOnlyMap.of(
                *value.entries.flatMap { (key, item) -> listOf(key, javaOnly(item)) }.toTypedArray()
            )
        is List<*> -> JavaOnlyArray.from(value.map(::javaOnly))
        else -> value
      }

  private fun resolvedTransform(argument: Any?): Any? =
      if (argument !is ReadableArray) normalize(argument)
      else
          runCatching {
                DoubleArray(16)
                    .also {
                      if (BinaryProps.isTransformRecord(argument))
                          TransformHelper.processTransformRecord(argument, it, 100f, 200f, null)
                      else TransformHelper.processTransform(argument, it, 100f, 200f, null)
                    }
                    .toList()
              }
              .getOrDefault("invalid")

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
              invocation.method.name +
                  invocation.arguments
                      .mapIndexed { index, argument ->
                        if (index == 1 && invocation.method.name in TRANSFORM_SETTERS)
                            resolvedTransform(argument)
                        else normalize(argument)
                      }
                      .toString()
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
    val TRANSFORM_SETTERS = setOf("setTransform", "setTransformProperty")
    val NOT_SETTERS =
        setOf(
            "getName",
            "getDelegate",
            "onAfterUpdateTransaction",
            "getNativeProps",
            "experimental_supportsBinaryProps",
            "setPropertyBinary",
        )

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
