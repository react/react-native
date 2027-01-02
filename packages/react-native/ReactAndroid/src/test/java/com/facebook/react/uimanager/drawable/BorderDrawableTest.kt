/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager.drawable

import android.graphics.Canvas
import android.graphics.Color
import android.graphics.DashPathEffect
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import android.util.DisplayMetrics
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.LengthPercentage
import com.facebook.react.uimanager.LengthPercentageType
import com.facebook.react.uimanager.Spacing
import com.facebook.react.uimanager.style.BorderInsets
import com.facebook.react.uimanager.style.BorderRadiusProp
import com.facebook.react.uimanager.style.BorderRadiusStyle
import com.facebook.react.uimanager.style.BorderStyle
import com.facebook.react.uimanager.style.LogicalEdge
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.any
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.atLeastOnce
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment

@RunWith(RobolectricTestRunner::class)
class BorderDrawableTest {

  @Before
  fun setUp() {
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics().apply { density = 1f })
  }

  @After
  fun tearDown() {
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
  }

  @Test
  fun dashedBorderChangesItsPathEffectOnlyWithItsStyleOrWidth() {
    val borderInsets = BorderInsets().apply { setBorderWidth(LogicalEdge.ALL, 8f) }
    val drawable =
        BorderDrawable(
            context = RuntimeEnvironment.getApplication(),
            borderWidth = Spacing(0f),
            borderRadius = null,
            borderInsets = borderInsets,
            borderStyle = BorderStyle.DASHED,
        )
    drawable.setBounds(0, 0, 240, 120)
    drawable.setBorderWidth(Spacing.ALL, 8f)
    drawable.setBorderColor(LogicalEdge.ALL, Color.RED)

    val (firstPath, firstPaint) = drawBorder(drawable)
    val dashedPathEffect = firstPaint.pathEffect
    assertThat(dashedPathEffect).isInstanceOf(DashPathEffect::class.java)
    val (secondPath, secondPaint) = drawBorder(drawable)
    assertThat(secondPath).isSameAs(firstPath)
    assertThat(secondPaint.pathEffect).isSameAs(dashedPathEffect)

    borderInsets.setBorderWidth(LogicalEdge.ALL, 12f)

    assertThat(drawBorderPaint(drawable).pathEffect)
        .isInstanceOf(DashPathEffect::class.java)
        .isNotSameAs(dashedPathEffect)

    drawable.borderStyle = null

    assertThat(drawBorderPaint(drawable).pathEffect).isNull()
  }

  @Test
  fun unevenBorderColorsAreFilledAfterAUniformBorderColorWasDrawn() {
    val drawable = createDrawable()
    // A uniform color is drawn as a stroke.
    assertThat(drawBorderPaint(drawable).style).isEqualTo(Paint.Style.STROKE)

    drawable.setBorderColor(LogicalEdge.LEFT, Color.BLUE)

    // Uneven colors are drawn as filled quadrilaterals.
    assertThat(drawBorderPaint(drawable).style).isEqualTo(Paint.Style.FILL)
  }

  @Test
  fun evenRoundedBorderIsNotClippedWhenItsStrokeStaysInsideTheOuterEdge() {
    val solid = createDrawable(borderRadius = 16f)
    // Dashes and dots stay inside the stroke too.
    val dashed = createDrawable(borderRadius = 16f).apply { borderStyle = BorderStyle.DASHED }
    val dotted = createDrawable(borderRadius = 16f).apply { borderStyle = BorderStyle.DOTTED }
    for (drawable in listOf(solid, dashed, dotted)) {
      val canvas = mock<Canvas>()
      drawable.draw(canvas)
      verify(canvas).drawRoundRect(any(), any(), any(), any())
      verify(canvas, never()).clipPath(any<Path>())
    }
  }

  @Test
  fun roundedBorderIsClippedWhenItsStrokeCouldCrossTheOuterEdge() {
    // A radius of half the 8px width gives the stroke a radius of 0, so it needs the clip to round
    // its outer corners.
    val halfWidthRadius = createDrawable(borderRadius = 4f)
    // Uneven colors are filled, not stroked.
    val unevenColors =
        createDrawable(borderRadius = 16f).apply { setBorderColor(LogicalEdge.LEFT, Color.BLUE) }
    // A percentage radius on a non-square View gives elliptical corners, whose stroke can cross the
    // outer ellipse.
    val ellipticalCorners =
        createDrawable(borderRadius = 50f, borderRadiusType = LengthPercentageType.PERCENT)
    // One tighter corner: the stroke radius is no longer the same everywhere.
    val unevenRadii =
        createDrawable(borderRadius = 16f).apply {
          setBorderRadius(
              BorderRadiusProp.BORDER_TOP_RIGHT_RADIUS,
              LengthPercentage(2f, LengthPercentageType.POINT),
          )
        }
    for (drawable in listOf(halfWidthRadius, unevenColors, ellipticalCorners, unevenRadii)) {
      val canvas = mock<Canvas>()
      drawable.draw(canvas)
      verify(canvas).clipPath(any<Path>())
    }
  }

  @Test
  fun rectangularBorderStrokesStayInsideTheBounds() {
    for (width in listOf(1f, 2f, 3f)) {
      val drawable = createDrawable(borderWidth = width)

      // The stroke of each side is centered half its width inside the bounds, so it covers
      // [0, width] from the edge instead of reaching outside the bounds.
      val half = width / 2f
      assertThat(drawSideStrokes(drawable))
          .containsExactly(
              RectF(half, 0f, half, 120f),
              RectF(0f, half, 240f, half),
              RectF(240f - half, 0f, 240f - half, 120f),
              RectF(0f, 120f - half, 240f, 120f - half),
          )
    }
  }

  private fun createDrawable(
      borderRadius: Float? = null,
      borderRadiusType: LengthPercentageType = LengthPercentageType.POINT,
      borderWidth: Float = 8f,
  ): BorderDrawable {
    val borderInsets = BorderInsets().apply { setBorderWidth(LogicalEdge.ALL, borderWidth) }
    val borderRadiusStyle =
        borderRadius?.let {
          BorderRadiusStyle().apply {
            set(BorderRadiusProp.BORDER_RADIUS, LengthPercentage(it, borderRadiusType))
          }
        }
    return BorderDrawable(
            context = RuntimeEnvironment.getApplication(),
            borderWidth = Spacing(0f),
            borderRadius = borderRadiusStyle,
            borderInsets = borderInsets,
            borderStyle = null,
        )
        .apply {
          setBounds(0, 0, 240, 120)
          setBorderWidth(Spacing.ALL, borderWidth)
          setBorderColor(LogicalEdge.ALL, Color.RED)
        }
  }

  /** The bounds of each stroked path, read when it is drawn, as the drawable reuses the path. */
  private fun drawSideStrokes(drawable: BorderDrawable): List<RectF> {
    val strokes = mutableListOf<RectF>()
    val canvas = mock<Canvas>()
    whenever(canvas.drawPath(any(), any())).thenAnswer { invocation ->
      val path = invocation.getArgument<Path>(0)
      strokes.add(RectF().also { path.computeBounds(it, true) })
      null
    }
    drawable.draw(canvas)
    return strokes
  }

  private fun drawBorderPaint(drawable: BorderDrawable): Paint = drawBorder(drawable).second

  private fun drawBorder(drawable: BorderDrawable): Pair<Path, Paint> {
    val canvas = mock<Canvas>()
    drawable.draw(canvas)
    val path = argumentCaptor<Path>()
    val paint = argumentCaptor<Paint>()
    verify(canvas, atLeastOnce()).drawPath(path.capture(), paint.capture())
    return path.lastValue to paint.lastValue
  }
}
