/*
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
package com.facebook.react.fabric;

import android.view.MotionEvent;

/** No null hit-frame fallback while pixels are unknown. UI-thread confined. */
final class SkiaFrameInputGate {
  static final int PASS = 0;
  static final int CONSUME = 1;
  static final int CANCEL_AND_CONSUME = 2;
  private boolean unknown = true;
  private boolean stream;
  private boolean suppressed;
  private boolean cancel;
  private boolean retryUsed;

  boolean failed() {
    unknown = true;
    cancel |= stream && !suppressed;
    suppressed |= stream;
    if (retryUsed) return false;
    retryUsed = true;
    return true;
  }

  boolean takeCancellation() {
    boolean result = cancel;
    cancel = false;
    // Keep the stream suppressed until its terminal event, even after recovery.
    return result;
  }

  void succeeded() {
    unknown = false;
    retryUsed = false;
    // Do not resurrect an interrupted or pending stream after a successful draw.
  }

  boolean pendingAllowed() {
    return !unknown && !suppressed && !cancel;
  }

  int event(int action) {
    boolean mustCancel = cancel;
    cancel = false;
    if (action == MotionEvent.ACTION_DOWN) {
      stream = true;
      suppressed = unknown || mustCancel;
    }
    boolean consume = unknown || suppressed || mustCancel || !stream;
    if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
      stream = false;
      suppressed = false;
    }
    return mustCancel ? CANCEL_AND_CONSUME : consume ? CONSUME : PASS;
  }
}
