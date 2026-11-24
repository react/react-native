/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import android.view.View
import com.facebook.react.bridge.Dynamic
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.viewmanagers.BinaryPropsFixtureManagerDelegate
import com.facebook.react.viewmanagers.BinaryPropsFixtureManagerInterface
import com.facebook.react.viewmanagers.BinaryPropsOptionalFixtureManagerDelegate
import com.facebook.react.viewmanagers.BinaryPropsOptionalFixtureManagerInterface
import com.facebook.react.viewmanagers.BinaryPropsOptionalObjectFixtureManagerDelegate
import com.facebook.react.viewmanagers.BinaryPropsOptionalObjectFixtureManagerInterface
import com.facebook.react.viewmanagers.BinaryPropsRichFixtureManagerDelegate
import com.facebook.react.viewmanagers.BinaryPropsRichFixtureManagerInterface
import com.facebook.yoga.YogaValue

/*
 * View managers of the binary props fixture specs (binary-props-schema.js), whose generated
 * delegates BinaryPropsSettersTest runs. The setters only record their calls.
 */

internal open class FixtureManager(private val name: String) : SimpleViewManager<View>() {
  override fun getName(): String = name

  override fun createViewInstance(context: ThemedReactContext): View = View(context)
}

internal open class BinaryPropsFixtureManager :
    FixtureManager("BinaryPropsFixture"), BinaryPropsFixtureManagerInterface<View> {
  override fun getDelegate(): ViewManagerDelegate<View> = BinaryPropsFixtureManagerDelegate(this)

  override fun setPayload(view: View, value: Dynamic) = Unit

  override fun setTitle(view: View, value: String?) = Unit

  override fun setEnabled(view: View, value: Boolean) = Unit

  override fun setCount(view: View, value: Int) = Unit

  override fun setPrecision(view: View, value: Double) = Unit

  override fun setMode(view: View, value: String?) = Unit

  override fun setLevel(view: View, value: Int?) = Unit

  override fun setTint(view: View, value: Int?) = Unit

  override fun setSource(view: View, value: ReadableMap?) = Unit

  override fun setPoint(view: View, value: ReadableMap?) = Unit

  override fun setInsets(view: View, value: ReadableMap?) = Unit

  override fun setDimension(view: View, value: YogaValue?) = Unit

  override fun setNumbers(view: View, value: ReadableArray?) = Unit

  override fun setDetails(view: View, value: ReadableMap?) = Unit

  override fun setItems(view: View, value: ReadableArray?) = Unit
}

internal class BinaryPropsOptionalFixtureManager :
    FixtureManager("BinaryPropsOptionalFixture"), BinaryPropsOptionalFixtureManagerInterface<View> {
  override fun getDelegate(): ViewManagerDelegate<View> =
      BinaryPropsOptionalFixtureManagerDelegate(this)

  override fun setPayload(view: View, value: Dynamic) = Unit

  override fun setLabel(view: View, value: String?) = Unit

  override fun setRatio(view: View, value: Float?) = Unit

  override fun setShape(view: View, value: ReadableMap?) = Unit
}

internal class BinaryPropsOptionalObjectFixtureManager :
    FixtureManager("BinaryPropsOptionalObjectFixture"),
    BinaryPropsOptionalObjectFixtureManagerInterface<View> {
  override fun getDelegate(): ViewManagerDelegate<View> =
      BinaryPropsOptionalObjectFixtureManagerDelegate(this)

  override fun setConfig(view: View, value: ReadableMap?) = Unit
}

internal open class BinaryPropsRichFixtureManager :
    FixtureManager("BinaryPropsRichFixture"), BinaryPropsRichFixtureManagerInterface<View> {
  override fun getDelegate(): ViewManagerDelegate<View> =
      BinaryPropsRichFixtureManagerDelegate(this)

  override fun setConfig(view: View, value: ReadableMap?) = Unit
}
