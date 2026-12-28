/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION") // BridgeReactContext

package com.facebook.react.uimanager

import com.facebook.react.R
import com.facebook.react.bridge.BridgeReactContext
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.views.view.ReactViewGroup
import com.facebook.react.views.view.ReactViewManager
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.assertj.core.data.Offset
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config

/**
 * Checks that [BaseViewManager.applyAnimatedProps] leaves a view in the same state as applying the
 * same `opacity` and `transform` props through [BaseViewManager.updateProperties], and that later
 * regular props, layout changes and recycling treat the typed transform like the prop.
 */
@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class, ShadowNativeLoader::class])
class BaseViewManagerAnimatedPropsTest {
  private lateinit var viewManager: BaseViewManager<ReactViewGroup, *>
  private lateinit var themedReactContext: ThemedReactContext

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(RuntimeEnvironment.getApplication())
    viewManager = ReactViewManager()
    val context = BridgeReactContext(RuntimeEnvironment.getApplication())
    themedReactContext = ThemedReactContext(context, context, null, -1)
  }

  @After
  fun tearDown() {
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
  }

  private fun newView(width: Int = 200, height: Int = 100): ReactViewGroup {
    val view = ReactViewGroup(themedReactContext)
    view.layout(0, 0, width, height)
    return view
  }

  private fun update(view: ReactViewGroup, vararg keysAndValues: Any?) {
    viewManager.updateProperties(view, ReactStylesDiffMap(JavaOnlyMap.of(*keysAndValues)))
  }

  private fun typed(vararg ops: Pair<Int, Double>): AnimatedTransform {
    val transform = AnimatedTransform()
    for ((op, value) in ops) {
      transform.add(op, value)
    }
    return transform
  }

  private fun asProp(transform: AnimatedTransform): JavaOnlyArray {
    val array = JavaOnlyArray()
    for (i in 0 until transform.size) {
      array.pushMap(JavaOnlyMap.of(AnimatedTransform.opName(transform.ops[i]), transform.values[i]))
    }
    return array
  }

  private fun assertSameTransform(actual: ReactViewGroup, expected: ReactViewGroup) {
    val offset = Offset.offset(1e-3f)
    assertThat(actual.translationX).isCloseTo(expected.translationX, offset)
    assertThat(actual.translationY).isCloseTo(expected.translationY, offset)
    assertThat(actual.rotation).isCloseTo(expected.rotation, offset)
    assertThat(actual.rotationX).isCloseTo(expected.rotationX, offset)
    assertThat(actual.rotationY).isCloseTo(expected.rotationY, offset)
    assertThat(actual.scaleX).isCloseTo(expected.scaleX, offset)
    assertThat(actual.scaleY).isCloseTo(expected.scaleY, offset)
    assertThat(actual.alpha).isCloseTo(expected.alpha, offset)
  }

  private val sample =
      typed(
          AnimatedTransform.TRANSLATE_X to 12.0,
          AnimatedTransform.ROTATE to 0.4,
          AnimatedTransform.SCALE to 1.3,
      )

  @Test
  fun matchesThePropsPath() {
    val actual = newView()
    val expected = newView()
    val origin = JavaOnlyArray.of("0%", "100%", 0.0)
    update(actual, "transformOrigin", origin)
    update(expected, "transformOrigin", origin)

    viewManager.applyAnimatedProps(actual, true, 0.4, sample)
    update(expected, "opacity", 0.4, "transform", asProp(sample))

    assertSameTransform(actual, expected)
    assertThat(actual.translationX).isNotZero()
  }

  @Test
  fun keepsTheTypedTransformWhenOnlyTransformOriginChanges() {
    val actual = newView()
    val expected = newView()
    viewManager.applyAnimatedProps(actual, false, 0.0, sample)
    update(expected, "transform", asProp(sample))

    val origin = JavaOnlyArray.of("0%", "0%", 0.0)
    update(actual, "transformOrigin", origin)
    update(expected, "transformOrigin", origin)

    assertSameTransform(actual, expected)
    assertThat(actual.rotation).isNotZero()
  }

  @Test
  fun regularTransformReplacesTheTypedOne() {
    val view = newView()
    viewManager.applyAnimatedProps(view, false, 0.0, sample)

    update(view, "transform", JavaOnlyArray.of(JavaOnlyMap.of("translateY", 5.0)))

    assertThat(view.getTag(R.id.animated_transform)).isNull()
    assertThat(view.translationX).isZero()
    assertThat(view.translationY).isNotZero()
  }

  @Test
  fun nullTransformResetsTheTypedOne() {
    val view = newView()
    viewManager.applyAnimatedProps(view, false, 0.0, sample)

    update(view, "transform", null)

    assertThat(view.getTag(R.id.animated_transform)).isNull()
    assertThat(view.translationX).isZero()
    assertThat(view.rotation).isZero()
    assertThat(view.scaleX).isEqualTo(1f)
  }

  @Test
  fun layoutChangeRecomputesTheTypedTransform() {
    val actual = newView()
    val expected = newView()
    val origin = JavaOnlyArray.of("100%", "100%", 0.0)
    update(actual, "transformOrigin", origin)
    update(expected, "transformOrigin", origin)
    viewManager.applyAnimatedProps(actual, false, 0.0, sample)
    update(expected, "transform", asProp(sample))

    actual.layout(0, 0, 400, 300)
    expected.layout(0, 0, 400, 300)

    assertSameTransform(actual, expected)
  }

  @Test
  fun hiddenBackfaceHidesTheViewLikeThePropsPath() {
    val actual = newView()
    val expected = newView()
    (viewManager as ReactViewManager).setBackfaceVisibility(actual, "hidden")
    (viewManager as ReactViewManager).setBackfaceVisibility(expected, "hidden")
    val flipped = typed(AnimatedTransform.ROTATE_Y to Math.toRadians(120.0))

    viewManager.applyAnimatedProps(actual, true, 1.0, flipped)
    update(expected, "opacity", 1.0, "transform", asProp(flipped))

    assertSameTransform(actual, expected)
    assertThat(actual.alpha).isEqualTo(expected.alpha)
  }

  @Test
  fun recyclingClearsTheTypedTransform() {
    val view = newView()
    viewManager.applyAnimatedProps(view, false, 0.0, sample)

    viewManager.prepareToRecycleView(themedReactContext, view)

    assertThat(view.getTag(R.id.animated_transform)).isNull()
    assertThat(view.translationX).isZero()
  }
}
