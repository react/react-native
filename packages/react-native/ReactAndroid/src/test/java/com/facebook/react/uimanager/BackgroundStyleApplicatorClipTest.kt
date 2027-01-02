/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import android.content.Context
import android.graphics.Canvas
import android.graphics.Outline
import android.graphics.Path
import android.graphics.Rect
import android.graphics.drawable.ColorDrawable
import android.graphics.drawable.Drawable
import android.os.Build
import android.view.View
import android.view.ViewOutlineProvider
import com.facebook.react.R
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.style.BorderRadiusProp
import com.facebook.react.uimanager.style.BoxShadow
import com.facebook.react.uimanager.style.LogicalEdge
import com.facebook.react.views.view.ReactViewGroup
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.any
import org.mockito.kotlin.anyOrNull
import org.mockito.kotlin.atLeastOnce
import org.mockito.kotlin.clearInvocations
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.spy
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import org.robolectric.util.ReflectionHelpers

/**
 * Tests for the anti-aliased clips [BackgroundStyleApplicator.updatePaddingBoxClip] uses on API
 * 28-29.
 *
 * The clip choice depends only on `Build.VERSION.SDK_INT`, so the tests set it rather than running
 * in older Robolectric SDKs: each extra SDK loads its own android-all runtime into the test JVM.
 */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "xhdpi")
class BackgroundStyleApplicatorClipTest {

  private lateinit var context: Context
  private val sdkInt = Build.VERSION.SDK_INT

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    context = RuntimeEnvironment.getApplication()
    DisplayMetricsHolder.setScreenDisplayMetrics(context.resources.displayMetrics)
    setSdkInt(Build.VERSION_CODES.P)
  }

  @After
  fun tearDown() {
    setSdkInt(sdkInt)
  }

  @Test
  fun `uniform radius without border clips with a round rect outline`() {
    val view = roundedView()
    val canvas = hardwareCanvas()

    BackgroundStyleApplicator.updatePaddingBoxClip(view, canvas, true)

    assertThat(view.clipToOutline).isTrue()
    verify(canvas, never()).clipPath(any<Path>())
    val outline = Outline()
    view.background.getOutline(outline)
    val rect = Rect()
    assertThat(outline.getRect(rect)).isTrue()
    assertThat(rect).isEqualTo(Rect(0, 0, 200, 200))
    // 8dp at xhdpi
    assertThat(outline.radius).isEqualTo(16f)
  }

  @Test
  fun `border falls back to the canvas clip`() {
    val view = roundedView()
    BackgroundStyleApplicator.setBorderWidth(view, LogicalEdge.ALL, 2f)
    val canvas = hardwareCanvas()

    BackgroundStyleApplicator.updatePaddingBoxClip(view, canvas, true)

    assertThat(view.clipToOutline).isFalse()
    verify(canvas).clipPath(any<Path>())
  }

  @Test
  fun `different corner radii fall back to the canvas clip`() {
    val view = roundedView()
    BackgroundStyleApplicator.setBorderRadius(
        view,
        BorderRadiusProp.BORDER_TOP_LEFT_RADIUS,
        LengthPercentage(4f, LengthPercentageType.POINT),
    )
    val canvas = hardwareCanvas()

    BackgroundStyleApplicator.updatePaddingBoxClip(view, canvas, true)

    assertThat(view.clipToOutline).isFalse()
    verify(canvas).clipPath(any<Path>())
  }

  @Test
  fun `software draw clips the canvas and keeps the outline clip`() {
    val view = roundedView()
    BackgroundStyleApplicator.updatePaddingBoxClip(view, hardwareCanvas(), true)
    val softwareCanvas = mock<Canvas>()

    BackgroundStyleApplicator.updatePaddingBoxClip(view, softwareCanvas, true)

    verify(softwareCanvas).clipPath(any<Path>())
    assertThat(view.clipToOutline).isTrue()
  }

  @Test
  fun `clip false removes the outline clip`() {
    val view = roundedView()
    BackgroundStyleApplicator.updatePaddingBoxClip(view, hardwareCanvas(), true)
    val canvas = hardwareCanvas()

    BackgroundStyleApplicator.updatePaddingBoxClip(view, canvas, false)

    assertThat(view.clipToOutline).isFalse()
    verify(canvas, never()).clipPath(any<Path>())
  }

  @Test
  fun `clipToOutline set by someone else is left alone`() {
    val view = roundedView()
    view.clipToOutline = true
    val canvas = hardwareCanvas()

    BackgroundStyleApplicator.updatePaddingBoxClip(view, canvas, true)
    BackgroundStyleApplicator.updatePaddingBoxClip(view, hardwareCanvas(), false)

    assertThat(view.clipToOutline).isTrue()
    verify(canvas).clipPath(any<Path>())
  }

  @Test
  fun `a bordered ReactViewGroup keeps the canvas clip, with no layer`() {
    val view = ReactViewGroup(context)
    BackgroundStyleApplicator.setBorderRadius(
        view,
        BorderRadiusProp.BORDER_RADIUS,
        LengthPercentage(16f, LengthPercentageType.POINT),
    )
    view.setBorderWidth(8, 2f)
    view.layout(0, 0, 200, 200)
    view.background.setBounds(0, 0, 200, 200)
    view.overflow = "hidden"
    val canvas = hardwareCanvas()

    view.draw(canvas)

    assertThat(view.clipToOutline).isFalse()
    // The rounded border draws through clipPath too, so only require at least one.
    verify(canvas, atLeastOnce()).clipPath(any<Path>())
    verify(canvas, never()).saveLayer(any<Float>(), any(), any(), any(), anyOrNull())
  }

  @Test
  fun `updatePaddingBoxOutlineClip reports whether the outline clips, without clipping the canvas`() {
    val rounded = roundedView()
    val bordered = roundedView()
    BackgroundStyleApplicator.setBorderWidth(bordered, LogicalEdge.ALL, 2f)
    val canvas = hardwareCanvas()

    assertThat(BackgroundStyleApplicator.updatePaddingBoxOutlineClip(rounded, canvas, true))
        .isTrue()
    assertThat(BackgroundStyleApplicator.updatePaddingBoxOutlineClip(bordered, canvas, true))
        .isFalse()
    verify(canvas, never()).clipPath(any<Path>())
  }

  @Test
  fun `ReactViewGroup switches the outline clip with overflow`() {
    val view = ReactViewGroup(context)
    BackgroundStyleApplicator.setBorderRadius(
        view,
        BorderRadiusProp.BORDER_RADIUS,
        LengthPercentage(16f, LengthPercentageType.POINT),
    )
    view.layout(0, 0, 200, 200)
    view.background.setBounds(0, 0, 200, 200)

    view.overflow = "hidden"
    view.draw(hardwareCanvas())
    assertThat(view.clipToOutline).isTrue()

    view.overflow = "visible"
    view.draw(hardwareCanvas())
    assertThat(view.clipToOutline).isFalse()
  }

  @Test
  fun `API 29 clips with the outline too`() {
    setSdkInt(Build.VERSION_CODES.Q)
    val view = roundedView()
    val canvas = hardwareCanvas()

    BackgroundStyleApplicator.updatePaddingBoxClip(view, canvas, true)

    assertThat(view.clipToOutline).isTrue()
    verify(canvas, never()).clipPath(any<Path>())
  }

  @Test
  fun `a percentage radius resolves against the bounds in dp`() {
    setSdkInt(sdkInt)
    val view = View(context)
    BackgroundStyleApplicator.setBorderRadius(
        view,
        BorderRadiusProp.BORDER_RADIUS,
        LengthPercentage(10f, LengthPercentageType.PERCENT),
    )
    view.layout(0, 0, 200, 200)
    view.background.setBounds(0, 0, 200, 200)
    val outline = Outline()

    view.background.getOutline(outline)

    // 10% of 100dp is 10dp, 20px at xhdpi
    assertThat(outline.radius).isEqualTo(20f)
  }

  @Test
  fun `a feedback ripple, a filter or a custom outline provider keeps the canvas clip`() {
    val rippled = roundedView()
    BackgroundStyleApplicator.setFeedbackUnderlay(rippled, ColorDrawable())
    rippled.background.setBounds(0, 0, 200, 200)
    val filtered = roundedView()
    filtered.setTag(R.id.filter, Any())
    val outlined = roundedView()
    outlined.outlineProvider = ViewOutlineProvider.BOUNDS

    for (view in listOf(rippled, filtered, outlined)) {
      val canvas = hardwareCanvas()
      BackgroundStyleApplicator.updatePaddingBoxClip(view, canvas, true)
      assertThat(view.clipToOutline).isFalse()
      verify(canvas).clipPath(any<Path>())
    }
  }

  @Test
  fun `API 27 keeps the canvas clip`() {
    setSdkInt(Build.VERSION_CODES.O_MR1)
    assertCanvasClip()
  }

  @Test
  fun `anti-aliased clipPath on API 30 keeps the canvas clip`() {
    setSdkInt(Build.VERSION_CODES.R)
    assertCanvasClip()
  }

  private fun assertCanvasClip() {
    val view = roundedView()
    val canvas = hardwareCanvas()

    BackgroundStyleApplicator.updatePaddingBoxClip(view, canvas, true)

    assertThat(view.clipToOutline).isFalse()
    verify(canvas).clipPath(any<Path>())
  }

  @Test
  fun `bordered rounded views isolate drawing only on API 29`() {
    for (sdk in listOf(Build.VERSION_CODES.P, Build.VERSION_CODES.Q, Build.VERSION_CODES.R)) {
      setSdkInt(sdk)
      val view = roundedReactView()
      view.setBorderWidth(8, 2f)
      val canvas = hardwareCanvas()

      view.draw(canvas)

      if (sdk == Build.VERSION_CODES.Q) {
        verify(canvas).saveLayer(any<Float>(), any(), any(), any(), anyOrNull())
        verify(canvas).restoreToCount(any())
      } else {
        verify(canvas, never()).saveLayer(any<Float>(), any(), any(), any(), anyOrNull())
      }
    }
  }

  @Test
  fun `mixed radii isolate drawing on API 29`() {
    setSdkInt(Build.VERSION_CODES.Q)
    val view = roundedReactView()
    BackgroundStyleApplicator.setBorderRadius(
        view,
        BorderRadiusProp.BORDER_TOP_LEFT_RADIUS,
        LengthPercentage(24f, LengthPercentageType.POINT),
    )
    val canvas = hardwareCanvas()

    view.draw(canvas)

    assertThat(view.clipToOutline).isFalse()
    verify(canvas).saveLayer(any<Float>(), any(), any(), any(), anyOrNull())
  }

  @Test
  fun `API 29 outline clipping does not allocate a layer`() {
    setSdkInt(Build.VERSION_CODES.Q)
    val view = roundedReactView()
    val canvas = hardwareCanvas()

    view.draw(canvas)

    assertThat(view.clipToOutline).isTrue()
    verify(canvas, never()).saveLayer(any<Float>(), any(), any(), any(), anyOrNull())
  }

  @Test
  fun `API 29 visible overflow and software drawing do not allocate rounded clip layers`() {
    setSdkInt(Build.VERSION_CODES.Q)
    val view = roundedReactView()
    view.setBorderWidth(8, 2f)
    view.overflow = "visible"
    val canvas = hardwareCanvas()
    view.draw(canvas)
    verify(canvas, never()).saveLayer(any<Float>(), any(), any(), any(), anyOrNull())

    view.overflow = "hidden"
    val softwareCanvas = mock<Canvas>()
    view.draw(softwareCanvas)
    verify(softwareCanvas, never()).saveLayer(any<Float>(), any(), any(), any(), anyOrNull())
  }

  @Test
  fun `layer eligibility does not change outline state`() {
    setSdkInt(Build.VERSION_CODES.Q)
    val view = roundedReactView()
    assertThat(BackgroundStyleApplicator.needsLayerForRoundedClip(view, true)).isFalse()
    assertThat(view.clipToOutline).isFalse()
    assertThat(view.getTag(R.id.padding_box_outline_clip)).isNull()
    view.draw(hardwareCanvas())
    assertThat(view.clipToOutline).isTrue()
    view.setBorderWidth(8, 2f)
    assertThat(BackgroundStyleApplicator.needsLayerForRoundedClip(view, true)).isTrue()
    // Checking eligibility leaves cleanup to the normal clipping update in dispatchDraw.
    assertThat(view.clipToOutline).isTrue()
  }

  @Test
  fun `rounded isolation follows runtime border radius and overflow changes`() {
    setSdkInt(Build.VERSION_CODES.Q)
    val view = roundedReactView()
    view.draw(hardwareCanvas())
    assertThat(view.clipToOutline).isTrue()
    view.setBorderWidth(8, 2f)
    val bordered = hardwareCanvas()
    view.draw(bordered)
    assertThat(view.clipToOutline).isFalse()
    verify(bordered).saveLayer(any<Float>(), any(), any(), any(), anyOrNull())
    view.overflow = "visible"
    val visible = hardwareCanvas()
    view.draw(visible)
    verify(visible, never()).saveLayer(any<Float>(), any(), any(), any(), anyOrNull())
    view.overflow = "hidden"
    BackgroundStyleApplicator.setBorderRadius(view, BorderRadiusProp.BORDER_RADIUS, null)
    val square = hardwareCanvas()
    view.draw(square)
    verify(square, never()).saveLayer(any<Float>(), any(), any(), any(), anyOrNull())
    BackgroundStyleApplicator.setBorderRadius(
        view,
        BorderRadiusProp.BORDER_RADIUS,
        LengthPercentage(16f, LengthPercentageType.POINT),
    )
    view.setBorderWidth(8, 0f)
    val outline = hardwareCanvas()
    view.draw(outline)
    assertThat(view.clipToOutline).isTrue()
    verify(outline, never()).saveLayer(any<Float>(), any(), any(), any(), anyOrNull())
  }

  @Test
  fun `rounded layer invalidates and expands when overflow insets change`() {
    setSdkInt(Build.VERSION_CODES.Q)
    val view = spy(roundedReactView())
    view.setBorderWidth(8, 2f)
    clearInvocations(view)
    view.setOverflowInset(-10, -20, -30, -40)
    verify(view).invalidate()
    val canvas = hardwareCanvas()
    view.draw(canvas)
    verify(canvas).saveLayer(-10f, -20f, 230f, 240f, null)
    clearInvocations(view)
    view.setOverflowInset(-10, -20, -30, -40)
    verify(view, never()).invalidate()
    view.setOverflowInset(-50, -60, -70, -80)
    verify(view).invalidate()
    val expanded = hardwareCanvas()
    view.draw(expanded)
    verify(expanded).saveLayer(-50f, -60f, 270f, 280f, null)
  }

  @Test
  fun `rounded layer includes and updates its own shadow and outline extents`() {
    setSdkInt(Build.VERSION_CODES.Q)
    val view = roundedReactView()
    view.setBorderWidth(8, 2f)
    BackgroundStyleApplicator.setBoxShadow(
        view,
        listOf(BoxShadow(offsetX = 10f, offsetY = 20f, blurRadius = 10f, spreadDistance = 2f)),
    )
    val shadow = hardwareCanvas()
    view.draw(shadow)
    verify(shadow).saveLayer(-15f, 0f, 255f, 275f, null)

    BackgroundStyleApplicator.setBoxShadow(
        view,
        listOf(BoxShadow(offsetX = 35f, offsetY = 40f, blurRadius = 12f)),
    )
    val moved = hardwareCanvas()
    view.draw(moved)
    verify(moved).saveLayer(0f, 0f, 307f, 317f, null)

    BackgroundStyleApplicator.setBoxShadow(view, emptyList<BoxShadow>())
    BackgroundStyleApplicator.setOutlineWidth(view, 3f)
    BackgroundStyleApplicator.setOutlineOffset(view, 6f)
    val outline = hardwareCanvas()
    view.draw(outline)
    verify(outline).saveLayer(-19f, -19f, 219f, 219f, null)

    BackgroundStyleApplicator.setOutlineWidth(view, 0f)
    val cleared = hardwareCanvas()
    view.draw(cleared)
    verify(cleared).saveLayer(0f, 0f, 200f, 200f, null)
  }

  @Test
  fun `rounded layer initializes background bounds before reading first draw extents`() {
    setSdkInt(Build.VERSION_CODES.Q)
    val view = ReactViewGroup(context)
    val background =
        object : ColorDrawable() {
          override fun getDirtyBounds(): Rect = Rect(bounds).apply { inset(-12, -12) }
        }
    view.background = background
    BackgroundStyleApplicator.setBorderRadius(
        view,
        BorderRadiusProp.BORDER_RADIUS,
        LengthPercentage(16f, LengthPercentageType.POINT),
    )
    view.setBorderWidth(8, 2f)
    view.overflow = "hidden"
    view.layout(0, 0, 200, 200)
    view.background.setBounds(0, 0, 0, 0)
    assertThat(background.bounds.isEmpty).isTrue()
    val canvas = hardwareCanvas()
    view.draw(canvas)
    verify(canvas).saveLayer(-12f, -12f, 212f, 212f, null)
  }

  @Test
  fun `rounded layer preserves native drawable bounds as they expand and shrink`() {
    setSdkInt(Build.VERSION_CODES.Q)
    val view = ReactViewGroup(context)
    val background = mock<Drawable>()
    whenever(background.dirtyBounds).thenReturn(Rect(-12, -16, 220, 224))
    view.background = background
    BackgroundStyleApplicator.setBorderRadius(
        view,
        BorderRadiusProp.BORDER_RADIUS,
        LengthPercentage(16f, LengthPercentageType.POINT),
    )
    view.layout(0, 0, 200, 200)
    view.background.setBounds(0, 0, 200, 200)
    view.setBorderWidth(8, 2f)
    view.overflow = "hidden"
    val initial = hardwareCanvas()
    view.draw(initial)
    verify(initial).saveLayer(-12f, -16f, 220f, 224f, null)

    whenever(background.dirtyBounds).thenReturn(Rect(-28, -32, 240, 244))
    val expanded = hardwareCanvas()
    view.draw(expanded)
    verify(expanded).saveLayer(-28f, -32f, 240f, 244f, null)

    whenever(background.dirtyBounds).thenReturn(Rect(0, 0, 200, 200))
    val foreground = mock<Drawable>()
    whenever(foreground.dirtyBounds).thenReturn(Rect(-8, -9, 210, 211))
    view.foreground = foreground
    val foregroundCanvas = hardwareCanvas()
    view.draw(foregroundCanvas)
    verify(foregroundCanvas).saveLayer(-8f, -9f, 210f, 211f, null)

    view.foreground = null
    val cleared = hardwareCanvas()
    view.draw(cleared)
    verify(cleared).saveLayer(0f, 0f, 200f, 200f, null)
  }

  private fun roundedReactView(): ReactViewGroup {
    val view = ReactViewGroup(context)
    BackgroundStyleApplicator.setBorderRadius(
        view,
        BorderRadiusProp.BORDER_RADIUS,
        LengthPercentage(16f, LengthPercentageType.POINT),
    )
    view.layout(0, 0, 200, 200)
    view.background.setBounds(0, 0, 200, 200)
    view.overflow = "hidden"
    return view
  }

  private fun roundedView(): View {
    val view = View(context)
    BackgroundStyleApplicator.setBorderRadius(
        view,
        BorderRadiusProp.BORDER_RADIUS,
        LengthPercentage(8f, LengthPercentageType.POINT),
    )
    view.layout(0, 0, 200, 200)
    view.background.setBounds(0, 0, 200, 200)
    return view
  }

  private fun setSdkInt(sdk: Int) {
    ReflectionHelpers.setStaticField(Build.VERSION::class.java, "SDK_INT", sdk)
  }

  private fun hardwareCanvas(): Canvas {
    val canvas = mock<Canvas>()
    whenever(canvas.isHardwareAccelerated).thenReturn(true)
    return canvas
  }
}
