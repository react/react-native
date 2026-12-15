/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager.style

import android.graphics.Path
import android.graphics.RectF
import android.util.LayoutDirection
import com.facebook.proguard.annotations.DoNotStripAny
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableType
import com.facebook.soloader.SoLoader

@DoNotStripAny
internal object CornerShapeBinding {
  init {
    SoLoader.loadLibrary("uimanagerjni")
  }

  @JvmStatic
  external fun resolve(values: Array<Any?>, rtl: Boolean, swapPhysical: Boolean): FloatArray?

  @JvmStatic
  external fun scale(width: Float, height: Float, radii: FloatArray, parameters: FloatArray): Float

  @JvmStatic
  external fun contour(
      width: Float,
      height: Float,
      radii: FloatArray,
      parameters: FloatArray,
      insets: FloatArray?,
      outerWidth: Float,
      outerHeight: Float,
      outerInset: Float,
      output: FloatArray,
  ): FloatArray
}

internal class CornerShape(private val swapLeftAndRightInRTL: Boolean) {
  // Scratch space shared by the drawables of this view. Paths copy the coordinates immediately.
  private var points = FloatArray(0)
  private val edges = FloatArray(4)
  private val outerRadii = FloatArray(8)
  private val declarations = arrayOfNulls<Any>(17)
  private var direction: Int = -1
  private var resolved: FloatArray? = null

  private fun parameter(map: ReadableMap?): Float? {
    if (
        map == null ||
            !map.hasKey("superellipse") ||
            map.getType("superellipse") != ReadableType.Number
    )
        return null
    return map.getDouble("superellipse").toFloat().takeUnless { it.isNaN() }
  }

  private fun numericValues(array: ReadableArray): FloatArray? {
    if (array.size() !in 1..4) return null
    return FloatArray(array.size()) { i ->
      if (array.getType(i) != ReadableType.Map) return null
      parameter(array.getMap(i)) ?: return null
    }
  }

  fun set(index: Int, value: Any?): Boolean {
    declarations[index] =
        when (value) {
          is String -> value
          is ReadableMap -> parameter(value)?.let { floatArrayOf(it) }
          is ReadableArray -> numericValues(value)
          else -> null
        }
    direction = -1
    return declarations.any { it != null }
  }

  fun resolve(layoutDirection: Int): FloatArray? {
    if (direction != layoutDirection) {
      val rtl = layoutDirection == LayoutDirection.RTL
      resolved = CornerShapeBinding.resolve(declarations, rtl, rtl && swapLeftAndRightInRTL)
      direction = layoutDirection
    }
    return resolved
  }

  fun addContours(
      path: Path,
      rect: RectF,
      parameters: FloatArray,
      outer: ComputedBorderRadius?,
      insets: RectF?,
      insetScale: Float = 1f,
      outerPath: Path? = null,
      outerRect: RectF? = null,
      radii: FloatArray = outerRadii,
      outerInset: Float = 0f,
  ) {
    if (outer != null) {
      fun put(index: Int, radius: CornerRadii) {
        val px = radius.toPixelFromDIP()
        outerRadii[index] = px.horizontal
        outerRadii[index + 1] = px.vertical
      }
      put(0, outer.topLeft)
      put(2, outer.topRight)
      put(4, outer.bottomRight)
      put(6, outer.bottomLeft)
    }
    if (insets != null) {
      edges[0] = insets.left * insetScale
      edges[1] = insets.top * insetScale
      edges[2] = insets.right * insetScale
      edges[3] = insets.bottom * insetScale
    }
    points =
        CornerShapeBinding.contour(
            rect.width(),
            rect.height(),
            if (outer == null) radii else outerRadii,
            parameters,
            if (insets == null) null else edges,
            outerRect?.width() ?: 0f,
            outerRect?.height() ?: 0f,
            outerInset,
            points,
        )
    // The first two entries are exclusive end offsets for the two contours.
    val end = points[0].toInt()
    path.appendContour(rect, 2, end)
    if (outerPath != null && outerRect != null) {
      outerPath.appendContour(outerRect, end, points[1].toInt())
    }
  }

  private fun Path.appendContour(rect: RectF, start: Int, end: Int) {
    if (start == end) return
    var move = true
    for (i in start until end step 2) {
      if (points[i] < 0f) {
        close()
        move = true
      } else if (move) {
        moveTo(rect.left + points[i], rect.top + points[i + 1])
        move = false
      } else {
        lineTo(rect.left + points[i], rect.top + points[i + 1])
      }
    }
    close()
  }
}

internal fun Path.addBorderContour(
    style: BorderRadiusStyle?,
    layoutDirection: Int,
    rect: RectF,
    radii: FloatArray,
    direction: Path.Direction,
    outerRadii: ComputedBorderRadius? = null,
    insets: RectF? = null,
) {
  val shape = style?.cornerShape
  val parameters = shape?.resolve(layoutDirection)
  if (shape == null || parameters == null) {
    addRoundRect(rect, radii, direction)
    return
  }
  shape.addContours(this, rect, parameters, outerRadii, insets, radii = radii)
}
