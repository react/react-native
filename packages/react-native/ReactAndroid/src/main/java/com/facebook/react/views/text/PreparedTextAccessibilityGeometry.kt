/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.graphics.Matrix
import android.graphics.Rect
import android.graphics.RectF
import android.os.Build
import android.os.Bundle
import android.view.View
import android.view.accessibility.AccessibilityNodeInfo
import androidx.annotation.DoNotInline
import androidx.annotation.RequiresApi

/**
 * Uses Layout.fillCharacterBounds (API 34+). APIs 26–33 support character-location requests but
 * require a geometry fallback. Below API 26, neither the request nor the View callback exists.
 */
@RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
internal object PreparedTextAccessibilityGeometry {
  @DoNotInline
  fun addCharacterLocations(
      host: View,
      prepared: PreparedLayout?,
      info: AccessibilityNodeInfo,
      arguments: Bundle?,
  ) {
    val key = AccessibilityNodeInfo.EXTRA_DATA_TEXT_CHARACTER_LOCATION_KEY
    info.extras.remove(key)
    val layout = prepared?.layout ?: return
    val args = arguments ?: return
    val start =
        args.getInt(AccessibilityNodeInfo.EXTRA_DATA_TEXT_CHARACTER_LOCATION_ARG_START_INDEX, -1)
    val length =
        args.getInt(AccessibilityNodeInfo.EXTRA_DATA_TEXT_CHARACTER_LOCATION_ARG_LENGTH, -1)
    // Validate the request against the whole text, which the node exposes, even when the layout
    // draws it trimmed after an ellipsis.
    val textLength = EllipsisTrimmedLayout.untrimmedText(layout).length
    if (
        start < 0 ||
            start >= textLength ||
            length <= 0 ||
            length > AccessibilityNodeInfo.EXTRA_DATA_TEXT_CHARACTER_LOCATION_ARG_MAX_LENGTH
    ) {
      return
    }
    val visibleBounds = Rect()
    if (!host.getGlobalVisibleRect(visibleBounds)) return
    // Only the characters the layout draws have bounds; the others keep null slots.
    val availableLength = minOf(length, layout.text.length - start).coerceAtLeast(0)
    val positions = FloatArray(availableLength * 4)
    if (availableLength > 0) {
      layout.fillCharacterBounds(start, start + availableLength, positions, 0)
    }
    val transform = Matrix()
    val visibleBoundsF = RectF(visibleBounds)
    // getGlobalVisibleRect returns root-view coordinates.
    host.rootView.transformMatrixToGlobal(transform)
    transform.mapRect(visibleBoundsF)
    transform.reset()
    host.transformMatrixToGlobal(transform)
    // Keep one slot per requested character, including those beyond the end of the text.
    val locations = arrayOfNulls<RectF>(length)
    for (index in 0 until availableLength) {
      val characterOffset = start + index
      val line = layout.getLineForOffset(characterOffset)
      val ellipsisStart = layout.getLineStart(line) + layout.getEllipsisStart(line)
      val ellipsisEnd = ellipsisStart + layout.getEllipsisCount(line)
      if (characterOffset in ellipsisStart until ellipsisEnd) continue
      val offset = index * 4
      val rect =
          RectF(
              positions[offset],
              positions[offset + 1],
              positions[offset + 2],
              positions[offset + 3],
          )
      rect.offset(
          (host.paddingLeft - host.scrollX).toFloat(),
          host.paddingTop - host.scrollY + prepared.verticalOffset,
      )
      transform.mapRect(rect)
      if (!rect.isEmpty && RectF.intersects(rect, visibleBoundsF)) locations[index] = rect
    }
    info.extras.putParcelableArray(key, locations)
  }
}
