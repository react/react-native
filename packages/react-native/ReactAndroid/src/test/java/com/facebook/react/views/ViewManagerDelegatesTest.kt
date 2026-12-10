/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views

import android.graphics.Color
import android.view.View
import com.facebook.react.bridge.Dynamic
import com.facebook.react.bridge.JSApplicationIllegalArgumentException
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.ReactStylesDiffMap
import com.facebook.react.uimanager.ViewManager
import com.facebook.react.uimanager.ViewManagerDelegate
import com.facebook.react.uimanager.ViewManagerPropertyUpdater
import com.facebook.react.uimanager.annotations.ReactProp
import com.facebook.react.views.image.ReactImageManager
import com.facebook.react.views.image.ReactImageManagerDelegate
import com.facebook.react.views.image.ReactImageView
import com.facebook.react.views.text.PreparedLayoutTextView
import com.facebook.react.views.text.PreparedLayoutTextViewManager
import com.facebook.react.views.text.PreparedLayoutTextViewManagerDelegate
import com.facebook.react.views.text.ReactTextView
import com.facebook.react.views.text.ReactTextViewManager
import com.facebook.react.views.text.ReactTextViewManagerDelegate
import com.facebook.react.views.text.SelectableTextViewManager
import com.facebook.react.views.view.ReactViewGroup
import com.facebook.react.views.view.ReactViewManager
import com.facebook.react.views.view.ReactViewManagerDelegate
import org.assertj.core.api.Assertions.assertThat
import org.assertj.core.api.Assertions.assertThatThrownBy
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.Mockito.mock
import org.mockito.Mockito.mockingDetails
import org.mockito.kotlin.doReturn
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment

@OptIn(UnstableReactNativeAPI::class)
@RunWith(RobolectricTestRunner::class)
class ViewManagerDelegatesTest {

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
  }

  @Test
  fun viewManagerDelegateMakesTheCallsOfTheReflectiveSetters() {
    assertSameCalls(ReactViewManager::class.java, ReactViewGroup::class.java) {
      ReactViewManagerDelegate(it)
    }
  }

  @Test
  fun textViewManagerDelegateMakesTheCallsOfTheReflectiveSetters() {
    assertSameCalls(ReactTextViewManager::class.java, ReactTextView::class.java) {
      ReactTextViewManagerDelegate(it)
    }
  }

  @Test
  fun imageManagerDelegateMakesTheCallsOfTheReflectiveSetters() {
    assertSameCalls(ReactImageManager::class.java, ReactImageView::class.java) {
      ReactImageManagerDelegate(it)
    }
  }

  @Test
  fun selectableTextViewManagerDelegateMakesTheCallsOfTheReflectiveSetters() {
    assertSameCalls(SelectableTextViewManager::class.java, ReactTextView::class.java) {
      ReactTextViewManagerDelegate(it)
    }
  }

  @Test
  fun preparedLayoutTextViewManagerDelegateMakesTheCallsOfTheReflectiveSetters() {
    assertSameCalls(PreparedLayoutTextViewManager::class.java, PreparedLayoutTextView::class.java) {
      PreparedLayoutTextViewManagerDelegate(it)
    }
  }

  @Test
  fun wrongValuesNameThePropAndTheManager() {
    assertSameError(ReactViewManager(), ReactViewGroup::class.java, "backfaceVisibility", null) {
      ReactViewManagerDelegate(it)
    }
    // BaseViewManagerDelegate sets opacity
    assertSameError(ReactViewManager(), ReactViewGroup::class.java, "opacity", "half") {
      ReactViewManagerDelegate(it)
    }
    assertSameError(ReactTextViewManager(), ReactTextView::class.java, "numberOfLines", "two") {
      ReactTextViewManagerDelegate(it)
    }
    assertSameError(
        SelectableTextViewManager(),
        ReactTextView::class.java,
        "numberOfLines",
        "two",
    ) {
      ReactTextViewManagerDelegate(it)
    }
    assertSameError(ReactImageManager(), ReactImageView::class.java, "blurRadius", "wide") {
      ReactImageManagerDelegate(it)
    }
    assertSameError(
        PreparedLayoutTextViewManager(),
        PreparedLayoutTextView::class.java,
        "borderWidth",
        "wide",
    ) {
      PreparedLayoutTextViewManagerDelegate(it)
    }
  }

  @Test
  fun subclassesKeepTheReflectiveDelegate() {
    assertThat(delegateOf(ReactViewManager())).isInstanceOf(ReactViewManagerDelegate::class.java)
    assertThat(delegateOf(ReactTextViewManager()))
        .isInstanceOf(ReactTextViewManagerDelegate::class.java)
    assertThat(delegateOf(SelectableTextViewManager()))
        .isInstanceOf(ReactTextViewManagerDelegate::class.java)
    assertThat(delegateOf(ReactImageManager())).isInstanceOf(ReactImageManagerDelegate::class.java)
    assertThat(delegateOf(PreparedLayoutTextViewManager()))
        .isInstanceOf(PreparedLayoutTextViewManagerDelegate::class.java)
    assertThat(delegateOf(object : ReactTextViewManager() {}))
        .isInstanceOf(ViewManagerPropertyUpdater.GenericViewManagerDelegate::class.java)

    val subclass = LabeledViewManager()
    subclass.updateProperties(
        ReactViewGroup(RuntimeEnvironment.getApplication()),
        ReactStylesDiffMap(JavaOnlyMap.of("label", "row")),
    )
    assertThat(subclass.label).isEqualTo("row")
  }

  class LabeledViewManager : ReactViewManager() {
    var label: String? = null

    @ReactProp(name = "label")
    fun setLabel(view: ReactViewGroup, label: String?) {
      this.label = label
    }
  }

  /**
   * Sets each prop the reflective setters know, first to null and then to a value, through both
   * delegates, and checks that each delegate makes the same calls on its own mock manager.
   */
  private fun <V : View, M : ViewManager<V, *>> assertSameCalls(
      managerClass: Class<M>,
      viewClass: Class<V>,
      createDelegate: (M) -> ViewManagerDelegate<V>,
  ) {
    val view = mock(viewClass)
    whenever(view.context).doReturn(RuntimeEnvironment.getApplication())
    val anyManagerClass: Class<*> = managerClass
    @Suppress("UNCHECKED_CAST")
    val props = ViewManagerPropertyUpdater.getNativeProps(anyManagerClass as Class<Nothing>, null)
    assertThat(props).isNotEmpty()
    for ((name, type) in props) {
      if (name in NO_OP_PROPS) {
        continue
      }
      // The setter's own parameter check rejects null, which a mock skips
      val values =
          if (name == "backfaceVisibility") listOf(sampleValue(name, type))
          else listOf(null, sampleValue(name, type))
      for (value in values) {
        val reflective =
            outcome(managerClass) { manager ->
              ViewManagerPropertyUpdater.GenericViewManagerDelegate<V>(manager)
                  .setProperty(view, name, value)
            }
        val direct =
            outcome(managerClass) { manager ->
              createDelegate(manager).setProperty(view, name, value)
            }
        assertThat(direct).describedAs("$name = $value").isNotEmpty().isEqualTo(reflective)
      }
    }
  }

  private fun sampleValue(name: String, type: String): Any =
      when (type) {
        "boolean" -> true
        "number",
        "mixed" -> 2.0
        "String" -> "auto"
        "Color" -> Color.RED.toDouble()
        "Map" -> JavaOnlyMap()
        "Array",
        "BackgroundImage",
        "BackgroundPosition",
        "BackgroundRepeat",
        "BackgroundSize",
        "BoxShadow",
        "Filter" -> JavaOnlyArray()
        else -> error("No sample value for $name of type $type")
      }

  /**
   * Sets [propName] to [value] through the reflective and the direct delegate of [manager] and
   * checks that both throw the same exception, which names the prop and the manager.
   */
  private fun <V : View, M : ViewManager<V, *>> assertSameError(
      manager: M,
      viewClass: Class<V>,
      propName: String,
      value: Any?,
      createDelegate: (M) -> ViewManagerDelegate<V>,
  ) {
    val view = mock(viewClass)
    val message = "Error while updating property '$propName' of a view managed by: ${manager.name}"
    for (delegate in
        listOf(
            ViewManagerPropertyUpdater.GenericViewManagerDelegate(manager),
            createDelegate(manager),
        )) {
      assertThatThrownBy { delegate.setProperty(view, propName, value) }
          .describedAs(delegate.javaClass.simpleName)
          .isInstanceOf(JSApplicationIllegalArgumentException::class.java)
          .hasMessage(message)
    }
  }

  /** Returns the calls [setProperty] makes on a mock manager. */
  private fun <M> outcome(managerClass: Class<M>, setProperty: (M) -> Unit): List<Any?> {
    val manager = mock(managerClass)
    setProperty(manager)
    return mockingDetails(manager).invocations.map { invocation ->
      listOf(invocation.method.name) + invocation.arguments.map(::describe)
    }
  }

  // Dynamic has no equals, so compare what it holds
  private fun describe(argument: Any?): Any? =
      if (argument is Dynamic) {
        "Dynamic(${argument.type}, ${if (argument.isNull) null else argument.asDouble()})"
      } else {
        argument
      }

  private fun delegateOf(manager: ViewManager<*, *>): Any? =
      ViewManager::class.java.getDeclaredMethod("getDelegate").run {
        isAccessible = true
        invoke(manager)
      }

  private companion object {

    // BaseViewManager's setters for these props do nothing, and BaseViewManagerDelegate leaves
    // them out
    val NO_OP_PROPS =
        setOf(
            "onMoveShouldSetResponder",
            "onMoveShouldSetResponderCapture",
            "onStartShouldSetResponderCapture",
            "onResponderGrant",
            "onResponderReject",
            "onResponderStart",
            "onResponderEnd",
            "onResponderRelease",
            "onResponderMove",
            "onResponderTerminate",
            "onResponderTerminationRequest",
            "onShouldBlockNativeResponder",
            "onTouchStart",
            "onTouchMove",
            "onTouchEnd",
            "onTouchCancel",
        )
  }
}
