/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.scroll

import android.util.DisplayMetrics
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ReactClippingViewGroup
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.events.EventDispatcher
import com.facebook.react.views.view.ReactViewGroup
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.MockedStatic
import org.mockito.Mockito.mockStatic
import org.mockito.kotlin.any
import org.mockito.kotlin.mock
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/**
 * With hardware rendering, a scroll view's own display list holds its `-scrollX/-scrollY`
 * translation. [View.scrollTo] only requests that re-record with `postInvalidateOnAnimation` when
 * scroll bars are hidden, which runs on the next frame when the scroll is dispatched from a frame
 * callback. Clipping re-attaches children synchronously, so the scroll view must also invalidate
 * synchronously, or one frame draws the new children at the old offset.
 */
@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ReactScrollViewClippedSubviewsRedrawTest {

  private lateinit var context: ThemedReactContext
  private lateinit var uiManagerHelperMock: MockedStatic<UIManagerHelper>

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val reactContext = createTestReactApplicationContext()
    context = ThemedReactContext(reactContext, reactContext, null, -1)
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics().apply { density = 1f })
    uiManagerHelperMock = mockStatic(UIManagerHelper::class.java)
    uiManagerHelperMock
        .`when`<EventDispatcher?> { UIManagerHelper.getEventDispatcher(any()) }
        .thenReturn(mock())
  }

  @After
  fun tearDown() {
    uiManagerHelperMock.close()
    ReactNativeFeatureFlags.dangerouslyReset()
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
  }

  @Test
  fun verticalFarJumpWithClippedSubviewsInvalidatesScrollViewSynchronously() {
    assertFarJumpInvalidatesSynchronously(verticalScrollView())
  }

  @Test
  fun nestedFarJumpWithClippedSubviewsInvalidatesScrollViewSynchronously() {
    assertFarJumpInvalidatesSynchronously(nestedScrollView())
  }

  @Test
  fun horizontalFarJumpWithClippedSubviewsInvalidatesScrollViewSynchronously() {
    assertFarJumpInvalidatesSynchronously(horizontalScrollView())
  }

  @Test
  fun farJumpWithoutClippedSubviewsDoesNotInvalidateSynchronously() {
    listOf(verticalScrollView(), nestedScrollView(), horizontalScrollView()).forEach { scrollView ->
      val cards = attachCards(scrollView, removeClippedSubviews = false)
      scrollView.invalidations = 0

      scrollView.jumpTo(cards.last())

      assertThat(attachedCards(scrollView)).hasSize(CARD_COUNT)
      assertThat(scrollView.invalidations).describedAs(scrollView.name).isZero()
    }
  }

  private fun assertFarJumpInvalidatesSynchronously(scrollView: CountingScrollView) {
    val cards = attachCards(scrollView, removeClippedSubviews = true)
    assertThat(attachedCards(scrollView)).containsExactly(cards.first())
    scrollView.invalidations = 0

    scrollView.jumpTo(cards.last())

    assertThat(attachedCards(scrollView)).containsExactly(cards.last())
    assertThat(scrollView.invalidations).describedAs(scrollView.name).isGreaterThan(0)
  }

  private fun verticalScrollView() =
      CountingScrollView("ReactScrollView", horizontal = false) {
        object : ReactScrollView(context) {
          override fun invalidate() {
            it.invalidations++
            super.invalidate()
          }
        }
      }

  private fun nestedScrollView() =
      CountingScrollView("ReactNestedScrollView", horizontal = false) {
        object : ReactNestedScrollView(context) {
          override fun invalidate() {
            it.invalidations++
            super.invalidate()
          }
        }
      }

  private fun horizontalScrollView() =
      CountingScrollView("ReactHorizontalScrollView", horizontal = true) {
        object : ReactHorizontalScrollView(context) {
          override fun invalidate() {
            it.invalidations++
            super.invalidate()
          }
        }
      }

  private fun attachCards(
      scrollView: CountingScrollView,
      removeClippedSubviews: Boolean,
  ): List<View> {
    val view = scrollView.view
    // Hidden scroll bars, as with showsHorizontalScrollIndicator={false}, keep View.scrollTo from
    // invalidating synchronously through awakenScrollBars().
    view.isHorizontalScrollBarEnabled = false
    view.isVerticalScrollBarEnabled = false
    FrameLayout(context).addView(view)
    val content = ReactViewGroup(context)
    view.addView(content)
    val length = CARD_COUNT * CARD_SIZE
    view.layout(0, 0, CARD_SIZE, CARD_SIZE)
    if (scrollView.horizontal) {
      content.layout(0, 0, length, CARD_SIZE)
    } else {
      content.layout(0, 0, CARD_SIZE, length)
    }
    val cards =
        List(CARD_COUNT) { i ->
          View(context).apply {
            content.addView(this)
            if (scrollView.horizontal) {
              layout(i * CARD_SIZE, 0, (i + 1) * CARD_SIZE, CARD_SIZE)
            } else {
              layout(0, i * CARD_SIZE, CARD_SIZE, (i + 1) * CARD_SIZE)
            }
          }
        }
    content.removeClippedSubviews = removeClippedSubviews
    (view as ReactClippingViewGroup).removeClippedSubviews = removeClippedSubviews
    return cards
  }

  private fun attachedCards(scrollView: CountingScrollView): List<View> {
    val content = scrollView.view.getChildAt(0) as ViewGroup
    return List(content.childCount) { content.getChildAt(it) }
  }

  private class CountingScrollView(
      val name: String,
      val horizontal: Boolean,
      create: (CountingScrollView) -> ViewGroup,
  ) {
    var invalidations = 0
    val view: ViewGroup = create(this)

    fun jumpTo(card: View) {
      view.scrollTo(card.left, card.top)
    }
  }

  private companion object {
    const val CARD_COUNT = 4
    const val CARD_SIZE = 100
  }
}
