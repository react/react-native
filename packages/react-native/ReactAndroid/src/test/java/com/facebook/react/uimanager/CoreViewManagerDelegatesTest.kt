/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import android.graphics.Color
import android.view.View
import com.facebook.drawee.backends.pipeline.PipelineDraweeControllerBuilder
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.touch.JSResponderHandler
import com.facebook.react.uimanager.annotations.ReactProp
import com.facebook.react.uimanager.style.BorderRadiusProp
import com.facebook.react.uimanager.style.LogicalEdge
import com.facebook.react.views.image.ReactImageManager
import com.facebook.react.views.text.PreparedLayoutTextView
import com.facebook.react.views.text.PreparedLayoutTextViewManager
import com.facebook.react.views.view.ReactViewGroup
import com.facebook.react.views.view.ReactViewManager
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.Mockito.RETURNS_SELF
import org.mockito.kotlin.mock
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import org.robolectric.util.ReflectionHelpers

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class, ShadowNativeLoader::class])
class CoreViewManagerDelegatesTest {

  private lateinit var themedContext: ThemedReactContext

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val reactContext = ReactTestHelper.createTestReactApplicationContext()
    themedContext = ThemedReactContext(reactContext, reactContext, null, -1)
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(RuntimeEnvironment.getApplication())
  }

  @After
  fun tearDown() {
    ViewManagerPropertyUpdater.clear()
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  private fun delegateOf(manager: ViewManager<*, *>): Any? =
      ReflectionHelpers.callInstanceMethod(manager, "getDelegate")

  @Test
  fun reactViewManager_usesDirectDelegateNotGeneric() {
    val manager = ReactViewManager()
    assertThat(delegateOf(manager))
        .isNotInstanceOf(ViewManagerPropertyUpdater.GenericViewManagerDelegate::class.java)
  }

  @Test
  fun reactViewManagerSubclass_fallsBackToGenericDelegateForCustomProps() {
    val manager = CustomReactViewManager()
    assertThat(delegateOf(manager))
        .isInstanceOf(ViewManagerPropertyUpdater.GenericViewManagerDelegate::class.java)

    val view = manager.createViewInstance(themedContext)
    manager.updateProperties(view, ReactStylesDiffMap(JavaOnlyMap.of("customFlag", true)))
    assertThat(manager.customFlagValue).isTrue()
  }

  @Test
  fun reactViewManager_directDelegateAppliesCoreAndBaseProps() {
    val manager = ReactViewManager()
    val view = manager.createViewInstance(themedContext)

    manager.updateProperties(
        view,
        ReactStylesDiffMap(
            JavaOnlyMap.of(
                "opacity",
                0.5,
                "accessible",
                true,
                "borderRadius",
                "50%",
                "borderTopWidth",
                2.0,
                "borderColor",
                Color.RED.toDouble(),
                "pointerEvents",
                "none",
                "removeClippedSubviews",
                true,
                "nextFocusDown",
                42.0,
                "overflow",
                "hidden",
            ),
        ),
    )

    assertThat(view.alpha).isEqualTo(0.5f)
    assertThat(view.isFocusable).isTrue()
    assertThat(BackgroundStyleApplicator.getBorderRadius(view, BorderRadiusProp.BORDER_RADIUS))
        .isEqualTo(LengthPercentage(50f, LengthPercentageType.PERCENT))
    assertThat(BackgroundStyleApplicator.getBorderColor(view, LogicalEdge.ALL)).isEqualTo(Color.RED)
    assertThat(view.pointerEvents).isEqualTo(PointerEvents.NONE)
    assertThat(view.removeClippedSubviews).isTrue()
    assertThat(view.nextFocusDownId).isEqualTo(42)
    assertThat(view.overflow).isEqualTo("hidden")
  }

  @Test
  fun reactViewManager_directDelegateHandlesOnStartShouldSetResponder() {
    ReactNativeFeatureFlagsForTests.setUp()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enableInteractableResponderViews(): Boolean = true
        },
    )
    val manager = ReactViewManager()
    val view = manager.createViewInstance(themedContext)

    manager.updateProperties(
        view,
        ReactStylesDiffMap(JavaOnlyMap.of("onStartShouldSetResponder", true)),
    )
    assertThat(view.getTag(com.facebook.react.R.id.noop_touch_listener)).isEqualTo(true)

    manager.updateProperties(
        view,
        ReactStylesDiffMap(JavaOnlyMap.of("onStartShouldSetResponder", false)),
    )
    assertThat(view.getTag(com.facebook.react.R.id.noop_touch_listener)).isNull()
  }

  @Test
  fun reactImageManager_usesDirectDelegateAndAppliesProps() {
    val controllerBuilder = mock<PipelineDraweeControllerBuilder>(defaultAnswer = RETURNS_SELF)
    val manager = ReactImageManager(controllerBuilder)
    assertThat(delegateOf(manager))
        .isNotInstanceOf(ViewManagerPropertyUpdater.GenericViewManagerDelegate::class.java)

    val view = manager.createViewInstance(themedContext)
    manager.updateProperties(
        view,
        ReactStylesDiffMap(
            JavaOnlyMap.of(
                "accessible",
                true,
                "borderRadius",
                12.0,
                "borderColor",
                Color.BLUE.toDouble(),
                "opacity",
                0.75,
            ),
        ),
    )

    assertThat(view.isFocusable).isTrue()
    assertThat(BackgroundStyleApplicator.getBorderRadius(view, BorderRadiusProp.BORDER_RADIUS))
        .isEqualTo(LengthPercentage(12f, LengthPercentageType.POINT))
    assertThat(BackgroundStyleApplicator.getBorderColor(view, LogicalEdge.ALL))
        .isEqualTo(Color.BLUE)
    assertThat(view.alpha).isEqualTo(0.75f)
  }

  @Test
  fun preparedLayoutTextViewManager_usesDirectDelegateAndAppliesProps() {
    val manager = PreparedLayoutTextViewManager()
    assertThat(delegateOf(manager))
        .isNotInstanceOf(ViewManagerPropertyUpdater.GenericViewManagerDelegate::class.java)

    val view: PreparedLayoutTextView =
        manager.createView(1, themedContext, null, null, JSResponderHandler())
    manager.updateProperties(
        view,
        ReactStylesDiffMap(
            JavaOnlyMap.of(
                "accessible",
                true,
                "disabled",
                true,
                "selectionColor",
                Color.GREEN.toDouble(),
                "borderRadius",
                8.0,
                "opacity",
                0.6,
            ),
        ),
    )

    assertThat(view.isFocusable).isTrue()
    assertThat(view.isEnabled).isFalse()
    assertThat(view.selectionColor).isEqualTo(Color.GREEN)
    assertThat(BackgroundStyleApplicator.getBorderRadius(view, BorderRadiusProp.BORDER_RADIUS))
        .isEqualTo(LengthPercentage(8f, LengthPercentageType.POINT))
    assertThat(view.alpha).isEqualTo(0.6f)
  }

  private class CustomReactViewManager : ReactViewManager() {
    var customFlagValue: Boolean = false

    @ReactProp(name = "customFlag")
    @Suppress("UNUSED_PARAMETER")
    fun setCustomFlag(view: ReactViewGroup, value: Boolean) {
      customFlagValue = value
    }
  }
}
