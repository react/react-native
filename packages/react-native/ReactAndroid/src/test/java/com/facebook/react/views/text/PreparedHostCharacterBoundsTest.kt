/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.app.Activity
import android.app.Dialog
import android.graphics.Rect
import android.graphics.RectF
import android.os.Bundle
import android.text.Layout
import android.text.SpannableString
import android.text.Spanned
import android.text.StaticLayout
import android.text.TextPaint
import android.view.Gravity
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeProvider
import androidx.annotation.RequiresApi
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.mapbuffer.WritableMapBuffer
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.views.text.internal.span.ReactLinkSpan
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.android.controller.ActivityController
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import org.robolectric.shadows.ShadowLooper

@OptIn(UnstableReactNativeAPI::class)
@RequiresApi(34)
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34])
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class PreparedHostCharacterBoundsTest {
  private lateinit var activityController: ActivityController<Activity>
  private lateinit var view: PreparedLayoutTextView
  private val key = AccessibilityNodeInfo.EXTRA_DATA_TEXT_CHARACTER_LOCATION_KEY

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    activityController = Robolectric.buildActivity(Activity::class.java).setup()
    val activity = activityController.get()
    view = PreparedLayoutTextView(activity).apply { id = 10 }
    activity.setContentView(view)
    view.layout(0, 0, 400, 100)
  }

  @After
  fun tearDown() {
    activityController.pause().stop().destroy()
  }

  @Test
  fun `whole link advertises character geometry on its existing host`() {
    enableCharacterLocations()
    setText(spanEnd = 6)
    val info = view.createAccessibilityNodeInfo()
    assertThat(view.accessibilityNodeProvider).isNull()
    assertThat(info.childCount).isZero()
    assertThat(info.availableExtraData).contains(key)

    val rects = checkNotNull(requestBounds(info))
    assertThat(rects).hasSize(6)
    assertThat(rects.all { it != null && !it.isEmpty }).isTrue()
    val origin = IntArray(2)
    view.getLocationOnScreen(origin)
    assertThat(checkNotNull(rects.last()).right).isLessThan(origin[0] + view.width.toFloat())
  }

  @Test
  fun `character geometry remains visible in an offset window`() {
    enableCharacterLocations()
    val dialog = Dialog(activityController.get())
    try {
      view = PreparedLayoutTextView(dialog.context).apply { id = 10 }
      dialog.setContentView(view)
      val window = checkNotNull(dialog.window)
      window.attributes =
          window.attributes.apply {
            gravity = Gravity.TOP or Gravity.START
            width = 240
            height = 160
            x = 40
            y = 200
          }
      dialog.show()
      ShadowLooper.idleMainLooper()
      view.layout(0, 0, 240, 100)
      setText(spanEnd = 6)

      val origin = IntArray(2)
      view.getLocationOnScreen(origin)
      assertThat(origin[1]).isGreaterThan(view.height)
      val info = view.createAccessibilityNodeInfo()
      val bounds = RectF(Rect().also { info.getBoundsInScreen(it) })
      val rects = checkNotNull(requestBounds(info))
      assertThat(rects).hasSize(6)
      assertThat(rects.all { it != null && !it.isEmpty && bounds.contains(it) })
          .describedAs("character rectangles %s in node bounds %s", rects.contentToString(), bounds)
          .isTrue()
    } finally {
      dialog.dismiss()
    }
  }

  @Test
  fun `plain prepared text supports geometry and clears stale data when the layout is removed`() {
    enableCharacterLocations()
    setText()
    val staleInfo = view.createAccessibilityNodeInfo()
    assertThat(staleInfo.availableExtraData).contains(key)
    assertThat(requestBounds(staleInfo)).isNotNull()

    view.preparedLayout = null
    assertThat(view.createAccessibilityNodeInfo().availableExtraData).doesNotContain(key)
    assertThat(requestBounds(staleInfo)).isNull()
  }

  @Test
  fun `character range past the end of text retains null slots`() {
    enableCharacterLocations()
    setText()
    val info = view.createAccessibilityNodeInfo()
    val exact = checkNotNull(requestBounds(info, start = 2, length = 4))
    val pastEnd = checkNotNull(requestBounds(info, start = 2, length = 7))

    assertThat(exact.all { it != null && !it.isEmpty }).isTrue()
    assertThat(pastEnd).hasSize(7)
    assertThat(pastEnd.take(4)).isEqualTo(exact.asList())
    assertThat(pastEnd.drop(4).all { it == null }).isTrue()
  }

  @Test
  fun `virtual provider serves character geometry for the host only`() {
    enableCharacterLocations()
    setText(spanEnd = 3)
    val provider = checkNotNull(view.accessibilityNodeProvider)
    assertThat(view.accessibilityNodeProvider).isSameAs(provider)
    val host =
        checkNotNull(provider.createAccessibilityNodeInfo(AccessibilityNodeProvider.HOST_VIEW_ID))
    val child = checkNotNull(provider.createAccessibilityNodeInfo(0))
    assertThat(host.childCount).isEqualTo(1)
    assertThat(child.contentDescription.toString()).isEqualTo("Fol")
    assertThat(host.availableExtraData).contains(key)
    assertThat(child.availableExtraData).doesNotContain(key)

    val args = characterLocationArgs(start = 1, length = 3)
    provider.addExtraDataToAccessibilityNodeInfo(
        AccessibilityNodeProvider.HOST_VIEW_ID,
        host,
        key,
        args,
    )
    provider.addExtraDataToAccessibilityNodeInfo(0, child, key, args)
    val rects = checkNotNull(host.extras.getParcelableArray(key, RectF::class.java))
    assertThat(rects).hasSize(3)
    assertThat(rects.all { it != null && !it.isEmpty }).isTrue()
    assertThat(child.extras.containsKey(key)).isFalse()
  }

  @Test
  fun `by default the host neither advertises nor serves character geometry`() {
    setText(spanEnd = 6)
    val info = view.createAccessibilityNodeInfo()
    assertThat(info.availableExtraData).doesNotContain(key)
    assertThat(requestBounds(info)).isNull()
  }

  @Test
  fun `by default the virtual provider host neither advertises nor serves character geometry`() {
    setText(spanEnd = 3)
    val provider = checkNotNull(view.accessibilityNodeProvider)
    val host =
        checkNotNull(provider.createAccessibilityNodeInfo(AccessibilityNodeProvider.HOST_VIEW_ID))
    assertThat(host.childCount).isEqualTo(1)
    assertThat(host.availableExtraData).doesNotContain(key)
    provider.addExtraDataToAccessibilityNodeInfo(
        AccessibilityNodeProvider.HOST_VIEW_ID,
        host,
        key,
        characterLocationArgs(start = 0, length = 6),
    )
    assertThat(host.extras.containsKey(key)).isFalse()
  }

  private fun enableCharacterLocations() {
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enablePreparedTextAccessibilityCharacterLocations(): Boolean = true
        }
    )
  }

  private fun setText(spanEnd: Int? = null) {
    val text =
        SpannableString("Follow").apply {
          if (spanEnd != null) {
            setSpan(ReactLinkSpan(0), 0, spanEnd, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
          }
        }
    val layout =
        StaticLayout.Builder.obtain(text, 0, text.length, TextPaint().apply { textSize = 20f }, 400)
            .build()
    view.preparedLayout =
        PreparedLayout(
            layout,
            maximumNumberOfLines = 1,
            verticalOffset = 0f,
            reactTags = intArrayOf(42),
            textBreakStrategy = Layout.BREAK_STRATEGY_SIMPLE,
            justificationMode = Layout.JUSTIFICATION_MODE_NONE,
            baseTextAttributes = TextAttributeProps.fromMapBuffer(WritableMapBuffer()),
            sourceText = text,
        )
    ReactTextViewAccessibilityDelegate.updateAccessibilityLinks(view, text)
  }

  private fun requestBounds(
      info: AccessibilityNodeInfo,
      start: Int = 0,
      length: Int = 6,
  ): Array<RectF?>? {
    view.addExtraDataToAccessibilityNodeInfo(info, key, characterLocationArgs(start, length))
    return info.extras.getParcelableArray(key, RectF::class.java)
  }

  private fun characterLocationArgs(start: Int, length: Int): Bundle =
      Bundle().apply {
        putInt(AccessibilityNodeInfo.EXTRA_DATA_TEXT_CHARACTER_LOCATION_ARG_START_INDEX, start)
        putInt(AccessibilityNodeInfo.EXTRA_DATA_TEXT_CHARACTER_LOCATION_ARG_LENGTH, length)
      }
}
