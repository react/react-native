/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")
@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import android.view.View
import android.widget.FrameLayout
import com.facebook.react.bridge.Dynamic
import com.facebook.react.bridge.DynamicFromObject
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableType

internal class BinaryPropsLibraryManager(
    private val group: Boolean = false,
    private val ownsOpacity: Boolean = false,
    private val binary: Boolean = true,
) : BaseViewManager<View, LayoutShadowNode>() {
  internal class Values {
    var label: String? = null
    var data: ReadableMap? = null
    var items: ReadableArray? = null
    var mixed: Any? = null
    var ownedOpacity: Double? = null
    var suffix: String? = null
    var composed: String = ""
    var extra: String? = null
    var state: StateWrapper? = null
    var lastStateProps: ReactStylesDiffMap? = null
    var afterCount: Int = 0
    var mapCount: Int = 0
    val calls: MutableList<String> = ArrayList()
  }

  private interface WithValues {
    val values: Values
  }

  private class Simple(context: ThemedReactContext) : View(context), WithValues {
    override val values = Values()
  }

  private class Group(context: ThemedReactContext) : FrameLayout(context), WithValues {
    override val values = Values()
  }

  internal fun values(view: View): Values = (view as WithValues).values

  override fun getName(): String = "BinaryLibrary"

  public override fun createViewInstance(context: ThemedReactContext): View =
      if (group) Group(context) else Simple(context)

  override fun createShadowNodeInstance(): LayoutShadowNode = LayoutShadowNode()

  override fun getShadowNodeClass(): Class<LayoutShadowNode> = LayoutShadowNode::class.java

  override fun experimental_supportsBinaryProps(): Boolean = binary

  private fun owns(name: String): Boolean =
      name == "label" ||
          name == "data" ||
          name == "items" ||
          name == "mixed" ||
          (ownsOpacity && name == "opacity")

  private fun custom(view: View, name: String, value: Dynamic) {
    val state = values(view)
    state.calls.add("custom.$name")
    when (name) {
      "label" -> state.label = if (value.isNull) null else value.asString()
      "data" -> state.data = if (value.isNull) null else value.asMap()
      "items" -> state.items = if (value.isNull) null else value.asArray()
      "mixed" ->
          state.mixed =
              when (value.type) {
                ReadableType.Null -> null
                ReadableType.Boolean -> value.asBoolean()
                ReadableType.Number -> value.asDouble()
                ReadableType.String -> value.asString()
                ReadableType.Map -> value.asMap()
                ReadableType.Array -> value.asArray()
              }
      "opacity" -> state.ownedOpacity = if (value.isNull) null else value.asDouble()
    }
  }

  private fun customMap(view: View, props: ReadableMap) {
    val keys = props.keySetIterator()
    while (keys.hasNextKey()) {
      val key = keys.nextKey()
      if (owns(key)) {
        val dynamic = props.getDynamic(key)
        try {
          custom(view, key, dynamic)
        } finally {
          dynamic.recycle()
        }
      }
    }
  }

  private fun baseMap(view: View, props: ReadableMap) {
    val delegate = getDelegate()
    val entries = props.entryIterator
    while (entries.hasNext()) {
      val entry = entries.next()
      if (!owns(entry.key)) delegate.setProperty(view, entry.key, entry.value)
    }
  }

  private fun refreshStateProps(view: View) {
    val state = values(view)
    state.calls.add("state-props")
    state.composed =
        "${state.label}:${state.suffix}:${state.data?.getInt("x")}:${state.ownedOpacity}"
  }

  override fun updateProperties(view: View, props: ReactStylesDiffMap) {
    values(view).mapCount++
    customMap(view, props.backingMap)
    refreshStateProps(view)
    baseMap(view, props.backingMap)
    onAfterUpdateTransaction(view)
  }

  override fun experimental_updatePropertiesFromBinary(
      view: View,
      buffer: IntArray,
      start: Int,
      end: Int,
  ) {
    applyBinary(view, buffer, start, end, null)
  }

  override fun experimental_updatePropertiesFromBinary(
      view: View,
      buffer: IntArray,
      start: Int,
      end: Int,
      overrides: ReadableMap,
  ) {
    applyBinary(view, buffer, start, end, overrides)
  }

  private fun applyBinary(
      view: View,
      buffer: IntArray,
      start: Int,
      end: Int,
      overrides: ReadableMap?,
  ) {
    BinaryPropReader.forEach(buffer, start, end) { id, reader ->
      when (id) {
        BinaryPropIds.COMPONENT_SECTION -> {
          val records = reader.records()
          while (records.next()) if (records.id == 1)
              customMap(view, checkNotNull(records.readMap()))
        }
        512 -> custom(view, "data", DynamicFromObject(reader.readMap(point)))
        513 -> custom(view, "items", DynamicFromObject(reader.readArray(point.value)))
      }
    }
    if (overrides != null) customMap(view, overrides)
    refreshStateProps(view)
    BinaryPropReader.forEach(buffer, start, end) { id, reader ->
      if (id > 0 && id < 512 && !(ownsOpacity && id == BinaryPropIds.View.OPACITY))
          reader.applyBaseProp(this, view)
    }
    if (overrides != null) baseMap(view, overrides)
    onAfterUpdateTransaction(view)
  }

  override fun setOpacity(view: View, value: Float) {
    values(view).calls.add("base.opacity")
    super.setOpacity(view, value)
  }

  override fun onAfterUpdateTransaction(view: View) {
    super.onAfterUpdateTransaction(view)
    values(view).calls.add("after")
    values(view).afterCount++
  }

  override fun updateState(
      view: View,
      props: ReactStylesDiffMap?,
      stateWrapper: StateWrapper?,
  ): Any? {
    val state = values(view)
    state.state = stateWrapper
    state.lastStateProps = props
    state.suffix = stateWrapper?.stateData?.getString("suffix")
    refreshStateProps(view)
    return state.composed
  }

  override fun updateExtraData(view: View, extraData: Any?) {
    values(view).extra = extraData as String?
  }

  internal companion object {
    val point =
        BinaryStructDescriptor(
            BinaryStructDescriptor.Field(0, "x", BinaryValueDescriptor.INT32),
            BinaryStructDescriptor.Field(
                1,
                "unit",
                BinaryValueDescriptor.union(
                    BinaryValueDescriptor.FLOAT32,
                    BinaryValueDescriptor.PERCENT_EXACT,
                    BinaryValueDescriptor.enumeration(
                        "undefined",
                        "auto",
                        "max-content",
                        "fit-content",
                        "stretch",
                    ),
                ),
                true,
            ),
        )
  }
}
