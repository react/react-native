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
import com.facebook.react.ReactRootView
import com.facebook.react.bridge.Dynamic
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactSoftExceptionLogger
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableType
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.fabric.mounting.mountitems.BinaryAnimatedPropsMountItem
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.touch.JSResponderHandler
import com.facebook.react.uimanager.annotations.ReactProp
import com.facebook.react.uimanager.style.BorderRadiusProp
import com.facebook.react.viewmanagers.BinaryPropsFixtureManagerDelegate
import com.facebook.react.viewmanagers.BinaryPropsOptionalFixtureManagerDelegate
import com.facebook.react.viewmanagers.BinaryPropsOptionalFixtureManagerInterface
import com.facebook.react.viewmanagers.BinaryPropsOptionalObjectFixtureManagerDelegate
import com.facebook.react.views.drawer.ReactDrawerLayoutManager
import com.facebook.react.views.image.ReactImageManager
import com.facebook.react.views.safeareaview.ReactSafeAreaViewManager
import com.facebook.react.views.scroll.ReactHorizontalScrollViewManager
import com.facebook.react.views.scroll.ReactScrollViewManager
import com.facebook.react.views.swiperefresh.SwipeRefreshLayoutManager
import com.facebook.react.views.switchview.ReactSwitchManager
import com.facebook.react.views.text.PreparedLayoutTextViewManager
import com.facebook.react.views.text.ReactTextViewManager
import com.facebook.react.views.view.ReactViewManager
import com.facebook.react.views.virtual.view.ReactVirtualViewManager
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowNativeMap
import com.facebook.testutils.shadows.ShadowReadableNativeArray
import com.facebook.testutils.shadows.ShadowReadableNativeMap
import com.facebook.testutils.shadows.ShadowSoLoader
import com.facebook.testutils.shadows.ShadowWritableNativeArray
import com.facebook.testutils.shadows.ShadowWritableNativeMap
import java.lang.management.ManagementFactory
import org.assertj.core.api.Assertions.assertThat
import org.json.JSONArray
import org.json.JSONObject
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.Mockito.mockingDetails
import org.mockito.kotlin.mock
import org.mockito.kotlin.spy
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.Implementation
import org.robolectric.annotation.Implements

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

  open class FallbackManager(private val component: String) : SimpleViewManager<View>() {
    val calls = HashMap<String, Any?>()

    override fun getName(): String = component

    override fun createViewInstance(context: ThemedReactContext): View = View(context)

    @ReactProp(name = "payload")
    fun setPayload(view: View, value: Dynamic) {
      calls["payload"] =
          when (value.type) {
            ReadableType.Null -> null
            ReadableType.Boolean -> value.asBoolean()
            ReadableType.Number -> value.asDouble()
            ReadableType.String -> value.asString()
            ReadableType.Map -> BinaryPropsStructSamples.plain(value.asMap())
            ReadableType.Array -> BinaryPropsStructSamples.plain(value.asArray())
          }
    }

    @ReactProp(name = "count")
    fun setCount(view: View, value: Double) {
      calls["count"] = value
    }

    @ReactProp(name = "mode")
    fun setMode(view: View, value: String?) {
      calls["mode"] = value
    }

    @ReactProp(name = "point")
    fun setPoint(view: View, value: ReadableMap?) {
      calls["point"] = value?.toHashMap()
    }

    @ReactProp(name = "details")
    fun setDetails(view: View, value: ReadableMap?) {
      calls["details"] = value?.toHashMap()
    }
  }

  private val fallbackSchema =
      """
      {
        "515":{"name":"count","values":[]},
        "517":{"name":"mode","values":["first","second"]},
        "521":{"name":"point","values":[]},
        "525":{"name":"details","values":[],"layout":{"version":1,"kind":8,"fields":[
          {"id":0,"name":"label","optional":true,"value":{"version":1,"kind":6}},
          {"id":1,"name":"amount","optional":true,"value":{"version":1,"kind":2}},
          {"id":2,"name":"size","optional":true,
            "value":{"version":1,"kind":7,"values":["small","large"]}}
        ]}}
      }
      """
          .trimIndent()

  @Test
  fun missingHookSignatureDependencyFallsBackToMaps() {
    assertThat(BinaryPropsMissingHookManager().experimental_supportsBinaryProps()).isTrue()
    val name = BinaryPropsMissingHookManager::class.java.name
    val parent = checkNotNull(javaClass.classLoader)
    val loader =
        object : ClassLoader(parent) {
          override fun loadClass(className: String, resolve: Boolean): Class<*> {
            if (className == "$name\$Dependency") throw ClassNotFoundException(className)
            if (className != name && !className.startsWith("$name\$"))
                return super.loadClass(className, resolve)
            findLoadedClass(className)?.let {
              return it
            }
            val bytes =
                checkNotNull(parent.getResourceAsStream(className.replace('.', '/') + ".class"))
                    .use { it.readBytes() }
            return defineClass(className, bytes, 0, bytes.size)
          }
        }
    val manager = loader.loadClass(name).getDeclaredConstructor().newInstance() as ViewManager<*, *>
    assertThat(manager.experimental_supportsBinaryProps()).isFalse()
    assertThat(manager.experimental_supportsBinaryProps()).isFalse()
  }

  @Test
  fun missingDelegateNamesUseCachedCppSchema() {
    checkFallback(FallbackManager("AnnotatedFallbackFixture"))
  }

  @Test
  fun olderDelegateUsesCppSchema() {
    checkFallback(
        object : FallbackManager("OlderDelegateFallbackFixture") {
          override fun getDelegate(): ViewManagerDelegate<View> = BinaryPropsLegacyDelegate(this)
        }
    )
  }

  private val mixedFixture: JSONObject by lazy {
    JSONObject(checkNotNull(javaClass.getResource("binary-props-mixed.json")).readText())
  }

  private fun mixedSamples(): List<Pair<IntArray, Any?>> {
    val samples = mixedFixture.getJSONArray("samples")
    return List(samples.length()) { index ->
      val sample = samples.getJSONObject(index)
      val token = sample.getJSONArray("token")
      IntArray(token.length()) { token.getInt(it) } to javaOnly(sample.get("value"))
    }
  }

  @Test
  fun mixedValuesRetainedByGeneratedSettersMatchMapsAcrossUpdates() {
    val binaryValues = mutableListOf<Dynamic>()
    val mapValues = mutableListOf<Dynamic>()
    fun manager(values: MutableList<Dynamic>) =
        object : BinaryPropsFixtureManager() {
          override fun setPayload(view: View, value: Dynamic) {
            values.add(value)
          }
        }
    val binaryManager = manager(binaryValues)
    val mapManager = manager(mapValues)
    val view = View(context)
    val binaryDelegate = BinaryPropsFixtureManagerDelegate(binaryManager)
    val mapDelegate = BinaryPropsFixtureManagerDelegate(mapManager)
    assertThat(binaryDelegate.supportsBinaryProps()).isTrue()
    for ((token, value) in mixedSamples()) {
      val record = token.copyOf()
      record[0] = record[0] or (BinaryPropsFixtureManagerDelegate.PropId.PAYLOAD shl 8)
      BinaryPropReader.forEach(record, 0, record.size) { id, reader ->
        binaryDelegate.setPropertyBinary(view, id, reader)
      }
      mapDelegate.setProperty(view, "payload", value)
      record.fill(0)
    }
    assertThat(binaryValues.map { BinaryPropsStructSamples.plain(normalize(it)) })
        .isEqualTo(mapValues.map { BinaryPropsStructSamples.plain(normalize(it)) })
  }

  @Test
  fun mixedFallbackWithoutGeneratedDelegateUsesCppNamesSchema() {
    val manager = FallbackManager("MixedFallbackFixture")
    val view = View(context)
    val cache = BinaryPropSchemaCache()
    for ((token, value) in mixedSamples()) {
      manager.updateProperties(view, ReactStylesDiffMap(JavaOnlyMap.of("payload", value)))
      val expected = HashMap(manager.calls)
      manager.calls.clear()
      val records = token.copyOf()
      records[0] = records[0] or (BinaryPropsFixtureManagerDelegate.PropId.PAYLOAD shl 8)
      val decoded =
          BinaryProps.decode(records, 0, records.size, manager.name, manager, cache) {
            mixedFixture.getJSONObject("schema").toString()
          }
      records.fill(0)
      manager.updateProperties(view, ReactStylesDiffMap(decoded))
      assertThat(manager.calls).isEqualTo(expected)
    }
  }

  @Test
  fun generatedNamesDoNotFetchCppSchema() {
    val manager = BinaryPropsFixtureManager()
    val record = intArrayOf((517 shl 8) or BinaryProps.INT, 1)
    val props =
        BinaryProps.decode(record, 0, record.size, manager.name, manager) {
          error("Generated delegate must supply its names")
        }
    assertThat(props.toHashMap()).isEqualTo(hashMapOf("mode" to "second"))
  }

  @Test
  fun schemaCachesBelongToTheirRegistryAndRetryUnavailableLoads() {
    val records = intArrayOf((515 shl 8) or BinaryProps.INT, 7)
    val first = BinaryPropSchemaCache()
    val second = BinaryPropSchemaCache()
    fun decode(cache: BinaryPropSchemaCache, load: (String) -> String?) =
        BinaryProps.decode(records, 0, records.size, "SameName", null, cache, load).toHashMap()
    assertThat(decode(first) { null }).isEmpty()
    assertThat(decode(first) { fallbackSchema }).containsEntry("count", 7.0)
    assertThat(decode(second) { fallbackSchema.replace("count", "other") })
        .containsEntry("other", 7.0)
    first.clear()
    assertThat(decode(first) { error("unavailable") }).isEmpty()
    assertThat(decode(first) { fallbackSchema }).containsEntry("count", 7.0)
  }

  private fun checkFallback(manager: FallbackManager) {
    val view = View(context)
    val expected =
        JavaOnlyMap.of(
            "count",
            7.0,
            "mode",
            "second",
            "details",
            JavaOnlyMap.of("amount", 3.0, "size", "large"),
            "point",
            JavaOnlyMap.of("x", 2.0, "y", 3.0),
        )
    manager.updateProperties(view, ReactStylesDiffMap(expected))
    val calls = HashMap(manager.calls)
    manager.calls.clear()
    val records =
        intArrayOf(
            (515 shl 8) or BinaryProps.INT,
            7,
            (517 shl 8) or BinaryProps.INT,
            1,
            (525 shl 8) or BinaryProps.COMPACT_STRUCT,
            3,
            0b110,
            3,
            1,
            (521 shl 8) or BinaryProps.MAP,
            2,
            10,
            BinaryProps.STRING,
            1,
            'x'.code,
            BinaryProps.FLOAT,
            2f.toBits(),
            BinaryProps.STRING,
            1,
            'y'.code,
            BinaryProps.FLOAT,
            3f.toBits(),
            (999 shl 8) or BinaryProps.INT,
            10,
        )
    var loads = 0
    val errors = ArrayList<String?>()
    val listener =
        ReactSoftExceptionLogger.ReactSoftExceptionListener { category, error ->
          if (category == "BinaryProps") errors.add(error.message)
        }
    ReactSoftExceptionLogger.addListener(listener)
    val cache = BinaryPropSchemaCache()
    try {
      repeat(2) {
        val decoded =
            BinaryProps.decode(records, 0, records.size, manager.name, manager, cache) {
              loads++
              fallbackSchema
            }
        manager.updateProperties(view, ReactStylesDiffMap(decoded))
        assertThat(manager.calls).isEqualTo(calls)
      }
    } finally {
      ReactSoftExceptionLogger.removeListener(listener)
    }
    assertThat(errors).containsExactly("Skipping ${manager.name} prop 999")
    assertThat(loads).isEqualTo(1)
    val invalidEnum =
        intArrayOf((517 shl 8) or BinaryProps.INT, 99, (515 shl 8) or BinaryProps.INT, 8)
    val decoded = BinaryProps.decode(invalidEnum, 0, invalidEnum.size, manager.name, manager, cache)
    assertThat(decoded.toHashMap()).isEqualTo(hashMapOf("count" to 8.0))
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
  fun stateHooksRequireExplicitOptInForTheDirectPath() {
    assertThat(ReactSafeAreaViewManager().experimental_supportsBinaryProps()).isFalse()
    assertThat(
            object : FixtureManager("OptInStateHook") {
                  override fun updateState(
                      view: View,
                      props: ReactStylesDiffMap,
                      stateWrapper: com.facebook.react.uimanager.StateWrapper,
                  ): Any? = null

                  override fun experimental_supportsBinaryProps() = true
                }
                .experimental_supportsBinaryProps()
        )
        .isTrue()
  }

  @Test
  fun updatePropertiesOverrideKeepsTheMapPath() {
    val manager =
        object : FixtureManager("MapHook") {
          override fun getDelegate(): ViewManagerDelegate<View> =
              mock<ViewManagerDelegate<View>>().also {
                whenever(it.supportsBinaryProps()).thenReturn(true)
              }

          override fun updateProperties(view: View, props: ReactStylesDiffMap) =
              super.updateProperties(view, props)
        }
    assertThat(manager.experimental_supportsBinaryProps()).isFalse()
  }

  @Test
  @Suppress("UNCHECKED_CAST")
  fun generatedDelegatesCallTheSameSettersForEveryIdAndValueKind() {
    val factories =
        listOf<() -> ViewManager<*, *>>(
            { ReactSwitchManager() },
            { SwipeRefreshLayoutManager() },
            { ReactDrawerLayoutManager() },
            { ReactSafeAreaViewManager() },
            { ReactVirtualViewManager() },
            { BinaryPropsFixtureManager() },
            { BinaryPropsOptionalFixtureManager() },
            { BinaryPropsOptionalObjectFixtureManager() },
        )
    for (factory in factories) {
      val manager = factory()
      val getDelegate = manager.javaClass.getDeclaredMethod("getDelegate")
      getDelegate.isAccessible = true
      val delegateClass = getDelegate.invoke(manager).javaClass
      // The manager's own delegate calls the manager, which the spy does not record.
      fun applySetter(apply: (ViewManagerDelegate<View>, View) -> Unit): Outcome {
        val spied = spy(factory()) as ViewManager<View, *>
        val view = spied.createView(1, context, null, null, JSResponderHandler())
        val delegate =
            delegateClass.constructors.single().newInstance(spied) as ViewManagerDelegate<View>
        return outcome(spied, view) { apply(delegate, view) }
      }
      val componentIds =
          generateSequence(512) { it + 1 }
              .takeWhile { manager.getBinaryPropName(it) != null }
              .toList()
      val componentNames = componentIds.map { manager.getBinaryPropName(it) }.toSet()
      val ids =
          (1..BinaryPropIds.View.NAMES.size).filterNot {
            manager.getBinaryPropName(it) in componentNames
          } + componentIds
      for (id in ids) {
        val name = checkNotNull(manager.getBinaryPropName(id))
        val samples =
            if (id < 512) samples(components.first(), id, name)
            else codegenSamples(manager, id, name)
        for ((token, value) in samples) {
          val record = intArrayOf(id shl 8 or token[0]) + token.drop(1)
          val binary = applySetter { delegate, view ->
            BinaryPropReader.forEach(record, 0, record.size) { propId, reader ->
              delegate.setPropertyBinary(view, propId, reader)
            }
          }
          val map = applySetter { delegate, view -> delegate.setProperty(view, name, value) }
          val description = "${manager.name} $name ${token.toList()}"
          assertThat(binary.calls).describedAs(description).isEqualTo(map.calls)
          assertThat(binary.error != null).describedAs(description).isEqualTo(map.error != null)
          if (id >= 512 && map.error == null) {
            assertThat(BinaryPropsStructSamples.plain(readBinaryProp(manager, record)))
                .describedAs("map fallback of $description")
                .isEqualTo(BinaryPropsStructSamples.plain(value))
          }
        }
      }
    }
  }

  /** A manager that reads its own section and passes the other records to the delegate. */
  private class SectionManager :
      FixtureManager("BinaryPropsOptionalFixture"),
      BinaryPropsOptionalFixtureManagerInterface<View> {
    val calls = mutableListOf<String>()

    override fun getDelegate(): ViewManagerDelegate<View> =
        BinaryPropsOptionalFixtureManagerDelegate(this)

    override fun setPropertyBinary(view: View, propId: Int, reader: BinaryPropReader) {
      if (propId == BinaryPropIds.COMPONENT_SECTION) {
        calls.add("section ${reader.rawSize}")
      } else {
        super.setPropertyBinary(view, propId, reader)
      }
    }

    override fun setLabel(view: View, value: String?) {
      calls.add("label $value")
    }

    override fun setPayload(view: View, value: Dynamic) = Unit

    override fun setRatio(view: View, value: Float?) = Unit

    override fun setShape(view: View, value: ReadableMap?) = Unit
  }

  @Test
  fun setPropertyBinaryReadsAComponentSectionAndPassesTheOtherRecordsOn() {
    val manager = SectionManager()
    val view = manager.createView(1, context, null, null, JSResponderHandler())
    val records =
        intArrayOf(
            BinaryPropIds.View.OPACITY shl 8 or BinaryProps.FLOAT,
            0.5f.toRawBits(),
            BinaryPropsOptionalFixtureManagerDelegate.PropId.LABEL shl 8 or BinaryProps.STRING,
            1,
            'a'.code,
            BinaryPropIds.COMPONENT_SECTION shl 8 or BinaryProps.RAW,
            2,
            7,
            8,
        )

    manager.experimental_updatePropertiesFromBinary(view, records, 0, records.size)

    assertThat(manager.calls).containsExactly("label a", "section 2")
    assertThat(view.alpha).isEqualTo(0.5f)
  }

  @Test
  fun generatedDelegatesSkipAComponentSection() {
    val manager = spy(BinaryPropsFixtureManager())
    val view = manager.createView(1, context, null, null, JSResponderHandler())
    val delegate = BinaryPropsFixtureManagerDelegate(manager)
    val section = intArrayOf(BinaryPropIds.COMPONENT_SECTION shl 8 or BinaryProps.RAW, 2, 7, 8)

    val outcome =
        outcome(manager, view) {
          BinaryPropReader.forEach(section, 0, section.size) { propId, reader ->
            delegate.setPropertyBinary(view, propId, reader)
          }
        }

    assertThat(outcome.calls).isEmpty()
    assertThat(outcome.error).isNull()
    assertThat(manager.getBinaryPropName(BinaryPropIds.COMPONENT_SECTION)).isNull()
  }

  /** The generated prop id constants name the props the delegate reads with them. */
  @Test
  fun generatedPropIdConstantsMatchTheDelegate() {
    val delegates =
        listOf(
            BinaryPropsFixtureManager() to BinaryPropsFixtureManagerDelegate.PropId::class.java,
            BinaryPropsOptionalFixtureManager() to
                BinaryPropsOptionalFixtureManagerDelegate.PropId::class.java,
            BinaryPropsOptionalObjectFixtureManager() to
                BinaryPropsOptionalObjectFixtureManagerDelegate.PropId::class.java,
        )
    for ((manager, ids) in delegates) {
      val names =
          BinaryPropsStructSamples.tables.getJSONObject("propNames").getJSONArray(manager.name)
      for (index in 0 until names.length()) {
        assertThat(manager.getBinaryPropName(512 + index)).isEqualTo(names.getString(index))
      }
      assertThat(manager.getBinaryPropName(512 + names.length())).isNull()
      for (field in ids.fields) {
        val name = checkNotNull(manager.getBinaryPropName(field.getInt(null)))
        assertThat(name.replace(Regex("([a-z0-9])([A-Z])"), "$1_$2").uppercase())
            .isEqualTo(field.name)
      }
    }
    assertThat(BinaryPropsFixtureManagerDelegate.DetailsOriginStructField.X).isEqualTo(0)
  }

  private fun readBinaryProp(manager: ViewManager<*, *>, record: IntArray): Any? {
    var value: Any? = null
    BinaryPropReader.forEach(record, 0, record.size) { _, reader ->
      value = manager.readBinaryProp(reader)
    }
    return value
  }

  /**
   * The generic samples, an enum prop's values, and for the fixture specs struct samples from the
   * layouts binary-props-tables.json lists. Enum values of other specs come from the map fallback.
   */
  private fun codegenSamples(
      manager: ViewManager<*, *>,
      id: Int,
      name: String,
  ): List<Pair<IntArray, Any?>> {
    if (name == "payload") return mixedSamples()
    val fixture =
        BinaryPropsStructSamples.tables.getJSONObject("codegen").optJSONObject(manager.name)
    fixture?.optJSONObject("numericEnums")?.optJSONArray(name)?.let { options ->
      return listOf(intArrayOf(BinaryProps.NULL) to null) +
          (0 until options.length()).map {
            intArrayOf(BinaryProps.INT, it) to options.getDouble(it)
          }
    }
    val values =
        fixture?.getJSONObject("enums")?.optJSONArray(name)?.let { values ->
          List(values.length()) { values.getString(it) }
        }
            ?: generateSequence(0) { it + 1 }
                .map {
                  runCatching {
                    readBinaryProp(manager, intArrayOf(id shl 8 or BinaryProps.INT, it))
                  }
                }
                .takeWhile { it.getOrNull() is String }
                .map { it.getOrThrow() as String }
                .toList()
    // C++ writes a generated enum prop as its Int or null,
    val enums =
        if (values.isEmpty()) SAMPLES
        else
            listOf(intArrayOf(BinaryProps.NULL) to null) +
                values.mapIndexed { index, value -> intArrayOf(BinaryProps.INT, index) to value }
    // and a struct prop as its compact record, an array of them or null.
    val layout = fixture?.getJSONObject("structs")?.optJSONObject(name) ?: return enums
    return listOf(intArrayOf(BinaryProps.NULL) to null) +
        BinaryPropsStructSamples.samples(layout).map { (token, value) -> token to javaOnly(value) }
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
        JSONObject.NULL -> null
        is Number -> value.toDouble()
        is JSONObject -> javaOnly(value.keys().asSequence().associateWith { value.get(it) })
        is JSONArray -> JavaOnlyArray.from(List(value.length()) { javaOnly(value.get(it)) })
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

  @Test
  fun cppOnlyIdsAreIgnoredByJavaSwitches() {
    for (component in components) {
      val baseline = applyBinary(component, intArrayOf())
      for (id in BinaryPropIds.View.SHADOW_OFFSET until BinaryPropIds.View.BORDER_BLOCK_WIDTH) {
        assertThat(applyBinary(component, intArrayOf(id shl 8 or BinaryProps.NULL)))
            .describedAs("${component.manager().name} C++ id $id")
            .isEqualTo(baseline)
      }
    }
  }

  @Test
  fun animatedBatchCallsTheSameSettersAsTheMapPath() {
    val records =
        intArrayOf(
            BinaryPropIds.View.OPACITY shl 8 or BinaryProps.FLOAT,
            0.4f.toRawBits(),
            BinaryPropIds.View.BACKGROUND_COLOR shl 8 or BinaryProps.INT,
            0xff123456.toInt(),
            BinaryPropIds.View.BORDER_RADIUS shl 8 or BinaryProps.PERCENT,
            25f.toRawBits(),
        )
    val expected =
        JavaOnlyMap.of(
            "opacity",
            0.4f.toDouble(),
            "backgroundColor",
            0xff123456.toInt().toDouble(),
            "borderRadius",
            "25.0%",
        )
    for (component in components) {
      val manager = spy(component.manager())
      val mounting = MountingManager(ViewManagerRegistry(listOf(manager)), {})
      mounting.startSurface(1, context, ReactRootView(context))
      val surface = mounting.getSurfaceManagerEnforced(1, "test")
      surface.createView(manager.name, 42, JavaOnlyMap(), null, null, true)
      val view = surface.getView(42)
      val actual =
          outcome(manager, view) {
            BinaryAnimatedPropsMountItem(
                    intArrayOf(42, records.size) + records,
                    emptyArray(),
                    mock(),
                )
                .execute(mounting)
          }
      val map = applyMap(component, expected)
      assertThat(actual.copy(calls = actual.calls.sorted()))
          .describedAs(manager.name)
          .isEqualTo(map.copy(calls = map.calls.sorted()))
    }
  }

  @Test
  fun transformsKeepSetterArgumentsMatricesAndLayoutResolution() {
    val matrix =
        JavaOnlyArray.from(List(16) { if (it % 5 == 0) 1.0 else if (it == 12) 12.0 else 0.0 })
    val transforms =
        listOf(
            JavaOnlyArray.of(
                JavaOnlyMap.of("perspective", 400.0),
                JavaOnlyMap.of("rotateX", 0.2),
                JavaOnlyMap.of("rotateY", 0.2),
                JavaOnlyMap.of("rotateZ", 0.3),
                JavaOnlyMap.of("scale", 1.2),
                JavaOnlyMap.of("scaleX", 0.8),
                JavaOnlyMap.of("scaleY", 1.1),
                JavaOnlyMap.of("skewX", 0.05),
                JavaOnlyMap.of("skewY", 0.1),
                JavaOnlyMap.of("translateX", "25.0%"),
                JavaOnlyMap.of("translateY", "10.0%"),
                JavaOnlyMap.of("translateZ", 2.0),
                JavaOnlyMap.of("translateX", "15.0%"),
                JavaOnlyMap.of("translateY", 7.0),
            ),
            JavaOnlyArray.of(
                JavaOnlyMap.of("translateX", 12.0),
                JavaOnlyMap.of("translateY", 14.0),
            ),
            JavaOnlyArray.of(JavaOnlyMap.of("matrix", matrix)),
            JavaOnlyArray(),
            null,
        )
    for (component in components) {
      val mapManager = spy(component.manager())
      val binaryManager = spy(component.manager())
      val mapView = mapManager.createView(1, context, null, null, JSResponderHandler())
      val binaryView = binaryManager.createView(2, context, null, null, JSResponderHandler())
      val origin = JavaOnlyArray.of("25%", "75%", 3.0)
      for (transform in transforms) {
        val records = transformToken(transform)
        records[0] = records[0] or (BinaryPropIds.View.TRANSFORM shl 8)
        mapManager.updateProperties(
            mapView,
            ReactStylesDiffMap(JavaOnlyMap.of("transformOrigin", origin)),
        )
        binaryManager.updateProperties(
            binaryView,
            ReactStylesDiffMap(JavaOnlyMap.of("transformOrigin", origin)),
        )
        val map =
            outcome(mapManager, mapView) {
              mapManager.updateProperties(
                  mapView,
                  ReactStylesDiffMap(JavaOnlyMap.of("transform", transform)),
              )
            }
        val binary =
            outcome(binaryManager, binaryView) {
              binaryManager.experimental_updatePropertiesFromBinary(
                  binaryView,
                  records,
                  0,
                  records.size,
              )
            }
        assertThat(binary).describedAs(mapManager.name).isEqualTo(map)
        assertThat(transformResult(binaryView)).isEqualTo(transformResult(mapView))
        assertThat(resolvedTransform(binaryView.getTag(com.facebook.react.R.id.transform)))
            .isEqualTo(resolvedTransform(transform))
        records.fill(0)
        for (size in listOf(100, 200, 100)) {
          mapView.layout(0, 0, size, size * 2)
          binaryView.layout(0, 0, size, size * 2)
          assertThat(transformResult(binaryView))
              .describedAs("${mapManager.name} layout $size")
              .isEqualTo(transformResult(mapView))
        }
      }
    }
  }

  @Test
  fun binaryAndMapTransformsPreserveZOperationsInTheMatrix() {
    val transforms =
        JavaOnlyArray.of(
            JavaOnlyMap.of("translateZ", 50.0),
            JavaOnlyMap.of("scaleZ", 2.0),
            JavaOnlyMap.of("rotateY", 0.5),
            JavaOnlyMap.of("perspective", 400.0),
        )
    val records = transformToken(transforms)
    val binary = BinaryProps.readArray(records, 0)!!
    val actual = DoubleArray(16)
    val map = DoubleArray(16)
    TransformHelper.processTransformRecord(binary, actual, 100f, 200f, null)
    TransformHelper.processTransform(transforms, map, 100f, 200f, null)
    val expected = DoubleArray(16)
    val operation = DoubleArray(16)
    MatrixMathHelper.resetIdentityMatrix(expected)
    MatrixMathHelper.applyTranslate3D(expected, 0.0, 0.0, 50.0)
    MatrixMathHelper.resetIdentityMatrix(operation)
    MatrixMathHelper.applyScaleZ(operation, 2.0)
    MatrixMathHelper.multiplyInto(expected, expected, operation)
    MatrixMathHelper.resetIdentityMatrix(operation)
    MatrixMathHelper.applyRotateY(operation, 0.5)
    MatrixMathHelper.multiplyInto(expected, expected, operation)
    MatrixMathHelper.resetIdentityMatrix(operation)
    MatrixMathHelper.applyPerspective(operation, 400.0)
    MatrixMathHelper.multiplyInto(expected, expected, operation)
    assertThat(actual).isEqualTo(expected)
    assertThat(map).isEqualTo(expected)
  }

  @Test
  @Config(shadows = [NoBinaryArrayMaterialization::class])
  fun setTransformComparesRetainedBinaryArraysWithoutMaterializingCollections() {
    val manager = ReactViewManager()
    val view = manager.createView(1, context, null, null, JSResponderHandler())
    fun transform(scale: Double): ReadableArray =
        BinaryProps.readArray(
            transformToken(JavaOnlyArray.of(JavaOnlyMap.of("scaleX", scale))),
            0,
        )!!
    val initial = transform(2.0)
    manager.setTransform(view, initial)
    view.setTag(com.facebook.react.R.id.invalidate_transform, false)
    manager.setTransform(view, transform(2.0))
    assertThat(view.getTag(com.facebook.react.R.id.transform)).isSameAs(initial)
    assertThat(view.getTag(com.facebook.react.R.id.invalidate_transform)).isEqualTo(false)
    val changed = transform(3.0)
    manager.setTransform(view, changed)
    assertThat(view.getTag(com.facebook.react.R.id.transform)).isSameAs(changed)
    assertThat(view.getTag(com.facebook.react.R.id.invalidate_transform)).isEqualTo(true)
  }

  @Implements(BinaryReadableArray::class)
  class NoBinaryArrayMaterialization {
    @Implementation
    fun toArrayList(): ArrayList<Any?> = error("Binary transform comparison materialized an array")
  }

  private fun transformResult(view: View): List<Any?> =
      listOf(
          view.matrix.toShortString(),
          view.rotation,
          view.rotationX,
          view.rotationY,
          view.scaleX,
          view.scaleY,
          view.translationX,
          view.translationY,
          view.cameraDistance,
          view.getTag(com.facebook.react.R.id.invalidate_transform),
      )

  /** The transform record C++ writes for [transforms]: an Int operation, then its value. */
  private fun transformToken(transforms: ReadableArray?): IntArray {
    if (transforms == null) {
      return intArrayOf(BinaryProps.NULL)
    }
    val tokens =
        (0 until transforms.size())
            .flatMap { index ->
              val (name, value) =
                  checkNotNull(transforms.getMap(index)).toHashMap().entries.single()
              (intArrayOf(BinaryProps.INT, BinaryPropIds.TransformOperation.NAMES.indexOf(name)) +
                      transformValueToken(value))
                  .toList()
            }
            .toIntArray()
    return intArrayOf(BinaryProps.ARRAY, transforms.size() * 2, tokens.size) + tokens
  }

  private fun transformValueToken(value: Any?): IntArray =
      when (value) {
        is Number -> {
          val bits = value.toDouble().toRawBits()
          intArrayOf(BinaryProps.DOUBLE, (bits ushr 32).toInt(), bits.toInt())
        }
        is String -> intArrayOf(BinaryProps.PERCENT, value.removeSuffix("%").toFloat().toRawBits())
        is ReadableArray -> transformValueToken(value.toArrayList())
        is List<*> -> {
          val tokens = value.flatMap { transformValueToken(it).toList() }.toIntArray()
          intArrayOf(BinaryProps.ARRAY, value.size, tokens.size) + tokens
        }
        else -> error("Unsupported transform value $value")
      }

  /** Transforms compare by the matrix they resolve to: binary ones hold Int operations. */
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

  @Test
  fun retainedTransformsCompareAndResolveWithoutDecoding() {
    val tokens =
        intArrayOf(
            BinaryProps.ARRAY,
            4,
            8,
            BinaryProps.INT,
            BinaryPropIds.TransformOperation.TRANSLATE_X,
            BinaryProps.FLOAT,
            10f.toRawBits(),
            BinaryProps.INT,
            BinaryPropIds.TransformOperation.SCALE,
            BinaryProps.FLOAT,
            0.5f.toRawBits(),
        )
    val retained = BinaryProps.readArray(tokens, 0)!!
    val next = BinaryProps.readArray(tokens.copyOf(), 0)!!
    val decoded = JavaOnlyArray.of(JavaOnlyMap.of("translateX", 10.0), JavaOnlyMap.of("scale", 0.5))
    val matrix = DoubleArray(16)

    assertThat(allocatedBytes { retained == next }).isLessThan(ALLOCATION_ITERATIONS.toLong())
    assertThat(
            allocatedBytes {
              TransformHelper.processTransformRecord(retained, matrix, 0f, 0f, null)
            }
        )
        .isLessThanOrEqualTo(
            allocatedBytes { TransformHelper.processTransform(decoded, matrix, 0f, 0f, null) }
        )
  }

  private fun allocatedBytes(block: () -> Unit): Long {
    val threads = ManagementFactory.getThreadMXBean() as com.sun.management.ThreadMXBean
    val thread = Thread.currentThread().id
    repeat(ALLOCATION_ITERATIONS) { block() }
    val before = threads.getThreadAllocatedBytes(thread)
    repeat(ALLOCATION_ITERATIONS) { block() }
    return threads.getThreadAllocatedBytes(thread) - before
  }

  private companion object {
    const val ALLOCATION_ITERATIONS = 10_000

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
