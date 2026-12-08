/**
 * This source code is licensed under the MIT license found in the LICENSE file in the root
 * directory of this source tree.
 */
package com.facebook.react.fabric;

import android.view.MotionEvent;
import android.view.View;
import java.util.function.IntFunction;

/** Routes a captured stream using the embedded view and transform from its initial hit frame. */
final class SkiaEmbeddedTouchCapture
    implements SkiaFrame.NativeTouchDispatcher, View.OnAttachStateChangeListener {
  private final IntFunction<View> findView;
  private View view;
  private SkiaGestureTarget target;
  private MotionEvent lastEvent;
  // Consume the rest of a captured stream even if its original view is gone.
  private boolean ended;

  SkiaEmbeddedTouchCapture(IntFunction<View> findView) {
    this.findView = findView;
  }

  void reset() {
    cancel();
    ended = false;
  }

  void start(SkiaGestureTarget target) {
    view = findView.apply(target.tag);
    if (view == null) {
      ended = true;
      return;
    }
    this.target = target;
    view.addOnAttachStateChangeListener(this);
  }

  boolean ownsStream() {
    return view != null || ended;
  }

  void consumeRemainder() {
    ended = true;
  }

  private void clear() {
    if (view != null) view.removeOnAttachStateChangeListener(this);
    view = null;
    target = null;
    if (lastEvent != null) lastEvent.recycle();
    lastEvent = null;
  }

  boolean cancel() {
    View recipient = view;
    if (recipient != null && lastEvent != null) {
      MotionEvent cancel = MotionEvent.obtain(lastEvent);
      clear();
      try {
        cancel.setAction(MotionEvent.ACTION_CANCEL);
        recipient.dispatchTouchEvent(cancel);
      } finally {
        cancel.recycle();
      }
    }
    clear();
    return recipient != null;
  }

  @Override
  public boolean dispatch(MotionEvent event) {
    if (ended) return true;
    if (view == null || findView.apply(target.tag) != view) {
      cancel();
      ended = true;
      return true;
    }
    MotionEvent local = MotionEvent.obtain(event);
    try {
      local.transform(target.hostToLocal);
      if (lastEvent != null) lastEvent.recycle();
      lastEvent = MotionEvent.obtain(local);
      view.dispatchTouchEvent(local);
    } finally {
      local.recycle();
      int action = event.getActionMasked();
      if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
        clear();
        ended = true;
      }
    }
    return true;
  }

  @Override
  public void onViewAttachedToWindow(View view) {}

  @Override
  public void onViewDetachedFromWindow(View detached) {
    if (view == detached) {
      ended = true;
      cancel();
    }
  }
}
