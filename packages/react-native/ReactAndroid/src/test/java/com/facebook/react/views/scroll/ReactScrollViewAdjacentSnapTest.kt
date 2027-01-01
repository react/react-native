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
import android.content.pm.ApplicationInfo
import android.os.Looper
import android.util.DisplayMetrics
import android.view.InputDevice
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ReactClippingViewGroup
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.events.Event
import com.facebook.react.uimanager.events.EventDispatcher
import com.facebook.react.views.scroll.ReactScrollViewHelper.SNAP_ALIGNMENT_CENTER
import com.facebook.react.views.scroll.ReactScrollViewHelper.SNAP_ALIGNMENT_DISABLED
import com.facebook.react.views.view.ReactViewGroup
import com.facebook.soloader.SoLoader
import java.util.concurrent.TimeUnit
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.MockedStatic
import org.mockito.Mockito.mockStatic
import org.mockito.kotlin.any
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.atLeast
import org.mockito.kotlin.mock
import org.mockito.kotlin.verify
import org.robolectric.ParameterizedRobolectricTestRunner
import org.robolectric.Robolectric
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.android.controller.ActivityController
import org.robolectric.annotation.LooperMode

/** Tests [ReactScrollView.scrollToAdjacentSnapPosition] and its horizontal counterpart. */
@SuppressLint("DeprecatedClass", "DeprecatedMethod")
@RunWith(ParameterizedRobolectricTestRunner::class)
@LooperMode(LooperMode.Mode.PAUSED)
class ReactScrollViewAdjacentSnapTest(private val kind: String) {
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
    if (kind == HORIZONTAL_RTL) {
      // Views only resolve an RTL layout direction in apps that declare RTL support.
      val appInfo = RuntimeEnvironment.getApplication().applicationInfo
      appInfo.flags = appInfo.flags or ApplicationInfo.FLAG_SUPPORTS_RTL
    }
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics())
    uiManagerHelperMock = mockStatic(UIManagerHelper::class.java)
    uiManagerHelperMock
        .`when`<EventDispatcher?> { UIManagerHelper.getEventDispatcher(any()) }
        .thenReturn(eventDispatcher)

    view =
        if (kind == VERTICAL) ReactScrollView(themedContext)
        else ReactHorizontalScrollView(themedContext)
    if (kind == HORIZONTAL_RTL) view.layoutDirection = View.LAYOUT_DIRECTION_RTL
    view.addView(View(themedContext).apply { layout(0, 0, CONTENT_SIZE, CONTENT_SIZE) })
    val root =
        FrameLayout(themedContext).also {
          it.addView(view, FrameLayout.LayoutParams(VIEWPORT_SIZE, VIEWPORT_SIZE))
        }
    activityController = Robolectric.buildActivity(Activity::class.java).setup()
    activityController.get().setContentView(root)
    shadowOf(Looper.getMainLooper()).idle()
    scrollToOffset(0)
  }

  @After
  fun teardown() {
    activityController.pause().stop().destroy()
    uiManagerHelperMock.close()
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
  }

  @Test
  fun stepsToTheAdjacentSnapOffset() {
    configure(snapOffsets = SNAP_OFFSETS)

    assertWalk(FORWARD to 100, FORWARD to 200, BACKWARD to 100, BACKWARD to 0)
    scrollToOffset(150)
    assertWalk(FORWARD to 200)
    // An animation can come to rest a pixel short of its snap offset, which then counts as the
    // current one.
    scrollToOffset(99)
    assertWalk(FORWARD to 200)
  }

  @Test
  fun noStepPastAnEndOrWithoutSnappingAtBothEnds() {
    configure(snapOffsets = SNAP_OFFSETS)
    assertNoStep(BACKWARD)
    scrollToOffset(MAX_OFFSET)
    assertNoStep(FORWARD)
    // A snap position past the end clamps to it, so it is no step from a pixel short of the end.
    scrollToOffset(MAX_OFFSET - 1)
    configure(snapOffsets = listOf(0, MAX_OFFSET + ITEM_SIZE))
    assertNoStep(FORWARD)
    configure(snapInterval = 4 * ITEM_SIZE)
    assertNoStep(FORWARD)

    scrollToOffset(0)
    configure()
    assertNoStep(FORWARD)
    configure(snapOffsets = SNAP_OFFSETS, snapToStart = false)
    assertNoStep(FORWARD)
    configure(snapOffsets = SNAP_OFFSETS, snapToEnd = false)
    assertNoStep(FORWARD)
  }

  @Test
  fun pagingStepsToTheEndPastTheLastWholePage() {
    // 300-long pages in content that scrolls 700.
    setViewport(300)
    configure(paging = true)

    assertWalk(FORWARD to 300, FORWARD to 600, FORWARD to 700, BACKWARD to 600)
  }

  @Test
  fun centeredIntervalStepsBetweenCenteredItems() {
    // Items 100 apart centered in 250 rest at n * 100 - 75.
    setViewport(250)
    configure(snapInterval = 100, alignment = SNAP_ALIGNMENT_CENTER)

    assertWalk(FORWARD to 25, FORWARD to 125, BACKWARD to 25, BACKWARD to 0)
  }

  @Test
  fun alignedItemsStepIncludingClippedOnes() {
    // Like a paging FlatList of viewport-wide items, which detaches the items outside the viewport.
    useClippedItems()
    configure(alignment = SNAP_ALIGNMENT_CENTER, paging = true)

    assertWalk(FORWARD to 100, FORWARD to 200, BACKWARD to 100)
  }

  @Test
  fun stepDuringAStepContinuesFromItsTarget() {
    configure(snapOffsets = SNAP_OFFSETS)

    assertThat(step(FORWARD)).isTrue()
    advanceFrame()
    assertThat(offset()).isLessThan(100)
    assertThat(step(FORWARD)).isTrue()
    settle()

    assertThat(offset()).isEqualTo(200)
    // The animator ends its momentum when the next step restarts it, as for an animated scrollTo.
    assertThat(momentumEvents()).isEqualTo(MOMENTUM_PAIR + MOMENTUM_PAIR)
  }

  @Test
  fun backwardStepBeforeTheFirstFrameStaysWhereItWas() {
    configure(snapOffsets = SNAP_OFFSETS)
    scrollToOffset(300)

    step(FORWARD)
    assertThat(step(BACKWARD)).isTrue()
    settle()

    assertThat(offset()).isEqualTo(300)
  }

  @Test
  fun onlyAStepThatMovesStopsAnAnimatedScrollTo() {
    configure(snapOffsets = SNAP_OFFSETS)
    startAnimatedScrollTo(500)

    assertThat(step(BACKWARD)).isFalse()
    repeat(2) { advanceFrame() }
    val from = offset()
    assertThat(from).isGreaterThan(0)
    step(FORWARD)
    settle()

    assertThat(offset()).isEqualTo((from / ITEM_SIZE + 1) * ITEM_SIZE)
  }

  @Test
  fun stepRightAfterAScrollEventCancelsItsSnap() {
    configure(snapOffsets = SNAP_OFFSETS)

    dispatchScroll(FORWARD)
    step(FORWARD)
    settle()

    assertThat(offset()).isEqualTo(100)
    assertThat(momentumEvents()).isEqualTo(MOMENTUM_PAIR)
  }

  @Test
  fun stepFromAScrollEventIsNotFollowedByTheScrollSnap() {
    configure(snapOffsets = SNAP_OFFSETS)
    view.setOnGenericMotionListener { _, _ -> step(FORWARD) }

    dispatchScroll(FORWARD)
    settle()

    assertThat(offset()).isEqualTo(100)
    assertThat(momentumEvents()).isEqualTo(MOMENTUM_PAIR)
  }

  private fun configure(
      snapOffsets: List<Int>? = null,
      snapInterval: Int = 0,
      alignment: Int = SNAP_ALIGNMENT_DISABLED,
      paging: Boolean = false,
      snapToStart: Boolean = true,
      snapToEnd: Boolean = true,
  ) {
    when (val v = view) {
      is ReactScrollView -> {
        v.setSnapOffsets(snapOffsets)
        v.setSnapInterval(snapInterval)
        v.setSnapToAlignment(alignment)
        v.setPagingEnabled(paging)
        v.setSnapToStart(snapToStart)
        v.setSnapToEnd(snapToEnd)
        v.setSendMomentumEvents(true)
      }
      is ReactHorizontalScrollView -> {
        v.setSnapOffsets(snapOffsets)
        v.setSnapInterval(snapInterval)
        v.setSnapToAlignment(alignment)
        v.setPagingEnabled(paging)
        v.setSnapToStart(snapToStart)
        v.setSnapToEnd(snapToEnd)
        v.setSendMomentumEvents(true)
      }
    }
  }

  /**
   * Replaces the content with 100-long items along the scroll axis, which the content view detaches
   * outside the viewport, as with removeClippedSubviews.
   */
  private fun useClippedItems() {
    val content = ReactViewGroup(themedContext)
    content.layout(0, 0, CONTENT_SIZE, CONTENT_SIZE)
    for (start in 0 until CONTENT_SIZE step ITEM_SIZE) {
      content.addView(
          View(themedContext).apply {
            if (isHorizontal()) layout(start, 0, start + ITEM_SIZE, CONTENT_SIZE)
            else layout(0, start, CONTENT_SIZE, start + ITEM_SIZE)
          }
      )
    }
    view.removeAllViews()
    view.addView(content)
    content.removeClippedSubviews = true
    (view as ReactClippingViewGroup).removeClippedSubviews = true
    shadowOf(Looper.getMainLooper()).idle()
    scrollToOffset(0)
    assertThat(content.childCount).isEqualTo(1)
  }

  private fun setViewport(size: Int) {
    view.layoutParams = FrameLayout.LayoutParams(size, size)
    shadowOf(Looper.getMainLooper()).idle()
    scrollToOffset(0)
  }

  /** Steps and settles once per entry, asserting where each step lands. */
  private fun assertWalk(vararg steps: Pair<Int, Int>) {
    for ((direction, landing) in steps) {
      assertThat(step(direction)).isTrue()
      settle()
      assertThat(offset()).isEqualTo(landing)
    }
  }

  private fun assertNoStep(direction: Int) {
    val from = offset()
    assertThat(step(direction)).isFalse()
    settle()
    assertThat(offset()).isEqualTo(from)
  }

  /** Steps toward the end of the content for [FORWARD], which is toward the left in RTL. */
  private fun step(direction: Int): Boolean {
    val physical = if (kind == HORIZONTAL_RTL) -direction else direction
    val stepped =
        when (val v = view) {
          is ReactScrollView -> v.scrollToAdjacentSnapPosition(physical)
          is ReactHorizontalScrollView -> v.scrollToAdjacentSnapPosition(physical)
          else -> throw AssertionError(kind)
        }
    holdStartedAnimator()
    return stepped
  }

  /** Dispatches a mouse wheel scroll toward the end of the content for [FORWARD]. */
  private fun dispatchScroll(direction: Int) {
    val coords =
        MotionEvent.PointerCoords().apply {
          x = VIEWPORT_SIZE / 2f
          y = VIEWPORT_SIZE / 2f
          // A positive horizontal axis scrolls right; a positive vertical axis scrolls up.
          when (kind) {
            HORIZONTAL_RTL -> setAxisValue(MotionEvent.AXIS_HSCROLL, -direction.toFloat())
            HORIZONTAL -> setAxisValue(MotionEvent.AXIS_HSCROLL, direction.toFloat())
            else -> setAxisValue(MotionEvent.AXIS_VSCROLL, -direction.toFloat())
          }
        }
    val properties =
        MotionEvent.PointerProperties().apply { toolType = MotionEvent.TOOL_TYPE_MOUSE }
    val event =
        MotionEvent.obtain(
            0L,
            0L,
            MotionEvent.ACTION_SCROLL,
            1,
            arrayOf(properties),
            arrayOf(coords),
            0,
            0,
            1f,
            1f,
            0,
            0,
            InputDevice.SOURCE_MOUSE,
            0,
        )
    view.dispatchGenericMotionEvent(event)
    event.recycle()
  }

  private fun momentumEvents(): List<String> {
    val events = argumentCaptor<Event<*>>()
    verify(eventDispatcher, atLeast(0)).dispatchEvent(events.capture())
    return events.allValues.map { it.eventName }.filter { it.startsWith("topMomentum") }
  }

  private fun isHorizontal(): Boolean = view is ReactHorizontalScrollView

  private fun maxOffset(): Int = CONTENT_SIZE - (if (isHorizontal()) view.width else view.height)

  /** The offset from the start of the content, which is its right edge in RTL. */
  private fun offset(): Int =
      when (kind) {
        HORIZONTAL_RTL -> maxOffset() - view.scrollX
        HORIZONTAL -> view.scrollX
        else -> view.scrollY
      }

  private fun scrollToOffset(offset: Int) {
    when (kind) {
      HORIZONTAL_RTL -> view.scrollTo(maxOffset() - offset, 0)
      HORIZONTAL -> view.scrollTo(offset, 0)
      else -> view.scrollTo(0, offset)
    }
    assertThat(offset()).isEqualTo(offset)
  }

  /** Starts an animated scroll to [offset], as `scrollTo` with `animated: true` does. */
  private fun startAnimatedScrollTo(offset: Int) {
    val physical = if (kind == HORIZONTAL_RTL) maxOffset() - offset else offset
    when (val v = view) {
      is ReactScrollView -> v.reactSmoothScrollTo(0, physical)
      is ReactHorizontalScrollView -> v.reactSmoothScrollTo(physical, 0)
    }
    holdStartedAnimator()
  }

  /**
   * Holds the fling animator once a scroll starts it, so [advanceFrame] moves it by hand:
   * Robolectric's frame clock does not match the start time a [ValueAnimator] records, so a started
   * animator would end on its first frame. A held animator is paused, so one that is not was just
   * started.
   */
  private fun holdStartedAnimator() {
    val animator = (view as ReactScrollViewHelper.HasFlingAnimator).getFlingAnimator()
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
    private const val HORIZONTAL_RTL = "horizontal-rtl"
    private const val VIEWPORT_SIZE = 100
    private const val CONTENT_SIZE = 1000
    private const val ITEM_SIZE = 100
    private const val MAX_OFFSET = CONTENT_SIZE - VIEWPORT_SIZE
    private const val FRAME_MS = 16L
    private const val SETTLE_FRAMES = 200
    private const val FORWARD = 1
    private const val BACKWARD = -1
    private val SNAP_OFFSETS = (0..MAX_OFFSET step ITEM_SIZE).toList()
    private val MOMENTUM_PAIR = listOf("topMomentumScrollBegin", "topMomentumScrollEnd")

    @JvmStatic
    @ParameterizedRobolectricTestRunner.Parameters(name = "{0}")
    fun parameters(): List<Array<String>> =
        listOf(VERTICAL, HORIZONTAL, HORIZONTAL_RTL).map { arrayOf(it) }
  }
}
