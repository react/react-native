/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")

package com.facebook.react.views.scroll

import android.animation.ValueAnimator
import android.annotation.SuppressLint
import android.app.Activity
import android.os.Looper
import android.util.DisplayMetrics
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.events.EventDispatcher
import com.facebook.react.views.scroll.ReactScrollViewCommandHelper.ScrollToCommandData
import com.facebook.react.views.scroll.ReactScrollViewCommandHelper.ScrollToEndCommandData
import com.facebook.react.views.scroll.ReactScrollViewHelper.HasFlingAnimator
import com.facebook.react.views.scroll.ReactScrollViewHelper.HasScrollState
import com.facebook.soloader.SoLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import java.util.concurrent.TimeUnit
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.MockedStatic
import org.mockito.Mockito.mockStatic
import org.mockito.kotlin.any
import org.mockito.kotlin.mock
import org.robolectric.ParameterizedRobolectricTestRunner
import org.robolectric.Robolectric
import org.robolectric.Shadows.shadowOf
import org.robolectric.android.controller.ActivityController
import org.robolectric.annotation.Config
import org.robolectric.annotation.LooperMode

/**
 * A scroll command must stop an animated scroll started by an earlier command, so the abandoned
 * target cannot move the list after the newer command lands.
 */
@SuppressLint("DeprecatedClass", "DeprecatedMethod")
@Config(shadows = [ShadowSoLoader::class])
@RunWith(ParameterizedRobolectricTestRunner::class)
@LooperMode(LooperMode.Mode.PAUSED)
class ReactScrollViewAbortAnimationTest(private val kind: String) {
  private lateinit var themedContext: ThemedReactContext
  private lateinit var uiManagerHelperMock: MockedStatic<UIManagerHelper>
  private lateinit var activityController: ActivityController<Activity>
  private lateinit var view: ViewGroup
  private val eventDispatcher: EventDispatcher = mock()
  private var heldAnimator: ValueAnimator? = null
  private var heldAnimatorPlayTime = 0L

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()
    SoLoader.setInTestMode()
    val context = createTestReactApplicationContext()
    themedContext = ThemedReactContext(context, context, null, -1)
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics())
    uiManagerHelperMock = mockStatic(UIManagerHelper::class.java)
    uiManagerHelperMock
        .`when`<EventDispatcher?> { UIManagerHelper.getEventDispatcher(any()) }
        .thenReturn(eventDispatcher)

    view =
        when (kind) {
          VERTICAL -> ReactScrollViewManager().createViewInstance(themedContext)
          HORIZONTAL -> ReactHorizontalScrollViewManager().createViewInstance(themedContext)
          else -> ReactNestedScrollViewManager().createViewInstance(themedContext)
        }
    view.addView(View(themedContext).apply { layout(0, 0, CONTENT_SIZE, CONTENT_SIZE) })
    val root =
        FrameLayout(themedContext).also {
          it.addView(view, FrameLayout.LayoutParams(VIEWPORT_SIZE, VIEWPORT_SIZE))
        }
    activityController = Robolectric.buildActivity(Activity::class.java).setup()
    activityController.get().setContentView(root)
    shadowOf(Looper.getMainLooper()).idle()
    assertThat(offset()).isEqualTo(0)
  }

  @After
  fun teardown() {
    activityController.pause().stop().destroy()
    uiManagerHelperMock.close()
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
  }

  @Test
  fun nonAnimatedScrollToStopsAnimatedScrollTo() {
    startAnimatedScrollTo()
    assertThat(flingAnimator().isRunning).isTrue()

    scrollTo(0, 0, false)

    assertAbandonedTarget()
  }

  @Test
  fun nonAnimatedScrollToEndStopsAnimatedScrollTo() {
    startAnimatedScrollTo()
    assertThat(flingAnimator().isRunning).isTrue()

    scrollToEnd(false)
    settle()

    assertThat(offset()).isEqualTo(MAX_OFFSET)
    assertThat(flingAnimator().isRunning).isFalse()
    assertThat(scrollState().isCanceled).isFalse()
  }

  @Test
  fun nonAnimatedScrollToStopsAnimatedScrollToEnd() {
    scrollToEnd(true)
    assertThat(flingAnimator().isRunning).isTrue()

    scrollTo(0, 0, false)

    assertAbandonedTarget()
  }

  @Test
  fun animatedScrollStillReachesItsTarget() {
    startAnimatedScrollTo()
    holdStartedAnimator()

    settle()

    assertThat(offset()).isEqualTo(TARGET)
    assertThat(scrollState().isCanceled).isFalse()
  }

  private fun assertAbandonedTarget() {
    assertThat(offset()).isEqualTo(0)
    settle()
    assertThat(offset()).isEqualTo(0)
    assertThat(flingAnimator().isRunning).isFalse()
    // The abandoned target must not be used as the start of a later fling.
    assertThat(scrollState().isCanceled).isFalse()
  }

  private fun startAnimatedScrollTo() {
    if (kind == HORIZONTAL) {
      scrollTo(TARGET, 0, true)
    } else {
      scrollTo(0, TARGET, true)
    }
  }

  private fun scrollTo(x: Int, y: Int, animated: Boolean) {
    val data = ScrollToCommandData(x, y, animated)
    when (val v = view) {
      is ReactScrollView -> ReactScrollViewManager().scrollTo(v, data)
      is ReactHorizontalScrollView -> ReactHorizontalScrollViewManager().scrollTo(v, data)
      is ReactNestedScrollView -> ReactNestedScrollViewManager().scrollTo(v, data)
      else -> throw AssertionError(kind)
    }
  }

  private fun scrollToEnd(animated: Boolean) {
    val data = ScrollToEndCommandData(animated)
    when (val v = view) {
      is ReactScrollView -> ReactScrollViewManager().scrollToEnd(v, data)
      is ReactHorizontalScrollView -> ReactHorizontalScrollViewManager().scrollToEnd(v, data)
      is ReactNestedScrollView -> ReactNestedScrollViewManager().scrollToEnd(v, data)
      else -> throw AssertionError(kind)
    }
  }

  private fun flingAnimator(): ValueAnimator = (view as HasFlingAnimator).getFlingAnimator()

  private fun scrollState() = (view as HasScrollState).reactScrollViewScrollState

  private fun offset(): Int = if (kind == HORIZONTAL) view.scrollX else view.scrollY

  /**
   * Holds the fling animator once a scroll starts it, so [settle] moves it by hand: Robolectric's
   * frame clock does not match the start time a [ValueAnimator] records, so a started animator
   * would end on its first frame.
   */
  private fun holdStartedAnimator() {
    val animator = flingAnimator()
    if (!animator.isRunning || animator.isPaused) return
    animator.pause()
    heldAnimator = animator
    heldAnimatorPlayTime = 0L
    animator.currentPlayTime = 0L
  }

  private fun advanceFrame() {
    shadowOf(Looper.getMainLooper()).idleFor(FRAME_MS, TimeUnit.MILLISECONDS)
    heldAnimator?.let {
      if (it.isRunning) {
        heldAnimatorPlayTime += FRAME_MS
        if (heldAnimatorPlayTime >= it.duration) it.end()
        else it.currentPlayTime = heldAnimatorPlayTime
      }
    }
    view.computeScroll()
  }

  private fun settle() {
    repeat(SETTLE_FRAMES) { advanceFrame() }
  }

  companion object {
    private const val VERTICAL = "vertical"
    private const val HORIZONTAL = "horizontal"
    private const val NESTED = "nested"
    private const val VIEWPORT_SIZE = 100
    private const val CONTENT_SIZE = 1000
    private const val MAX_OFFSET = CONTENT_SIZE - VIEWPORT_SIZE
    private const val TARGET = 500
    private const val FRAME_MS = 16L
    private const val SETTLE_FRAMES = 200

    @JvmStatic
    @ParameterizedRobolectricTestRunner.Parameters(name = "{0}")
    fun parameters(): List<Array<String>> = listOf(VERTICAL, HORIZONTAL, NESTED).map { arrayOf(it) }
  }
}
