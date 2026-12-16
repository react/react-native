/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import android.graphics.Canvas
import android.graphics.drawable.Drawable
import android.graphics.drawable.DrawableWrapper
import android.os.SystemClock

/** Drawable wrapper that continuously rotates its child drawable for loading indicators. */
internal class VitoAutoRotateDrawable(
    drawable: Drawable,
    intervalMs: Int,
) : DrawableWrapper(drawable), Runnable {

  internal var rotationAngle: Float = 0f
    private set

  private var isScheduled: Boolean = false
  private val incrementDegrees: Float =
      if (intervalMs > 0) FRAME_INTERVAL_MS.toFloat() / intervalMs * DEGREES_IN_FULL_ROTATION
      else 0f

  override fun draw(canvas: Canvas) {
    val saveCount = canvas.save()
    val bounds = bounds
    val width = bounds.right - bounds.left
    val height = bounds.bottom - bounds.top
    canvas.rotate(rotationAngle, bounds.left + width / 2f, bounds.top + height / 2f)
    super.draw(canvas)
    canvas.restoreToCount(saveCount)
    scheduleNextFrame()
  }

  override fun run() {
    isScheduled = false
    if (incrementDegrees > 0f) {
      rotationAngle = (rotationAngle + incrementDegrees) % DEGREES_IN_FULL_ROTATION
    }
    invalidateSelf()
  }

  override fun setVisible(visible: Boolean, restart: Boolean): Boolean {
    val changed = super.setVisible(visible, restart)
    if (!visible) {
      unscheduleSelf(this)
    } else if (restart) {
      rotationAngle = 0f
    }
    return changed
  }

  override fun unscheduleSelf(what: Runnable) {
    if (what === this) {
      isScheduled = false
    }
    super.unscheduleSelf(what)
  }

  private fun scheduleNextFrame() {
    if (!isScheduled && incrementDegrees > 0f && isVisible && callback != null) {
      isScheduled = true
      scheduleSelf(this, SystemClock.uptimeMillis() + FRAME_INTERVAL_MS)
    }
  }

  private companion object {
    const val DEGREES_IN_FULL_ROTATION = 360f
    const val FRAME_INTERVAL_MS = 20L
  }
}
