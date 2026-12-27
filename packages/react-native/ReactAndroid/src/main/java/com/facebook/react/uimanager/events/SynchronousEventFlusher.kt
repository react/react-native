/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager.events

import android.view.View
import android.view.ViewTreeObserver
import java.util.Collections
import java.util.WeakHashMap

/**
 * Flushes synchronous events before the frame that requested them draws.
 *
 * A Choreographer frame runs frame callbacks, then layout, then pre-draw listeners, then the draw.
 * [FabricEventDispatcher] processes events in a frame callback, which is too early for an event
 * dispatched during layout or by a pre-draw listener. This class calls [flush] from a pre-draw
 * listener that runs after the other pre-draw listeners of the window. All requests of a frame
 * share one flush, and React never mounts views inside the call that dispatched the event.
 *
 * A request made during the draw, or during the flush itself, waits for the next frame callback.
 */
internal class SynchronousEventFlusher(private val flush: () -> Unit) :
    View.OnAttachStateChangeListener,
    ViewTreeObserver.OnGlobalLayoutListener,
    ViewTreeObserver.OnPreDrawListener {

  private val rootViews: MutableSet<View> = Collections.newSetFromMap(WeakHashMap())

  var isFlushRequested: Boolean = false

  /** Flushes before the draws of the window that contains [rootView]. */
  fun addRootView(rootView: View) {
    if (rootViews.add(rootView)) {
      rootView.addOnAttachStateChangeListener(this)
      if (rootView.isAttachedToWindow) {
        onViewAttachedToWindow(rootView)
      }
    }
  }

  fun removeAllRootViews() {
    for (rootView in rootViews) {
      rootView.removeOnAttachStateChangeListener(this)
      if (rootView.isAttachedToWindow) {
        onViewDetachedFromWindow(rootView)
      }
    }
    rootViews.clear()
  }

  /**
   * Pre-draw listeners run in the order they were added. Call this after views attach, because they
   * can add listeners that dispatch synchronous events.
   */
  fun moveAfterOtherPreDrawListeners() {
    for (rootView in rootViews) {
      if (rootView.isAttachedToWindow) {
        rootView.viewTreeObserver.removeOnPreDrawListener(this)
        rootView.viewTreeObserver.addOnPreDrawListener(this)
      }
    }
  }

  override fun onViewAttachedToWindow(view: View) {
    view.viewTreeObserver.addOnGlobalLayoutListener(this)
    view.viewTreeObserver.addOnPreDrawListener(this)
  }

  override fun onViewDetachedFromWindow(view: View) {
    view.viewTreeObserver.removeOnGlobalLayoutListener(this)
    view.viewTreeObserver.removeOnPreDrawListener(this)
  }

  /** Runs after layout and before pre-draw. Views can attach during layout. */
  override fun onGlobalLayout() {
    moveAfterOtherPreDrawListeners()
  }

  override fun onPreDraw(): Boolean {
    if (isFlushRequested) {
      flush()
    }
    return true
  }
}
