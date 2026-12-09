/**
 * This source code is licensed under the MIT license found in the LICENSE file in the root
 * directory of this source tree.
 */
package com.facebook.react.fabric;

import android.hardware.SyncFence;
import android.os.Handler;
import android.os.Looper;
import android.view.AttachedSurfaceControl;
import android.view.MotionEvent;
import android.view.SurfaceControl;
import android.view.View;
import android.view.ViewTreeObserver;
import androidx.annotation.RequiresApi;
import java.lang.ref.WeakReference;
import java.time.Duration;
import java.util.ArrayDeque;
import java.util.concurrent.Executor;
import java.util.concurrent.Executors;

/** Selects a recorded hit frame using the presentation and input timestamps. */
@RequiresApi(35)
final class SkiaFrameTimeline
    implements ViewTreeObserver.OnPreDrawListener, View.OnAttachStateChangeListener {
  private static final int HISTORY = 8;
  private static final Executor FENCES = Executors.newSingleThreadExecutor();
  private static final Handler MAIN = new Handler(Looper.getMainLooper());
  private final ArrayDeque<Entry> frames = new ArrayDeque<>();
  private final Runnable onChange;
  private final Runnable onDetach;
  private final View root;
  private Entry scheduled;

  private static final class Entry {
    SkiaRaster.HitFrame frame;
    final long recordedAt = System.nanoTime();
    long presentedAt = Long.MAX_VALUE;
  }

  SkiaFrameTimeline(View root, Runnable onChange, Runnable onDetach) {
    this.root = root;
    this.onChange = onChange;
    this.onDetach = onDetach;
    root.addOnAttachStateChangeListener(this);
    if (root.isAttachedToWindow()) onViewAttachedToWindow(root);
  }

  @Override
  public void onViewAttachedToWindow(View view) {
    view.getViewTreeObserver().addOnPreDrawListener(this);
  }

  @Override
  public void onViewDetachedFromWindow(View view) {
    if (view.getViewTreeObserver().isAlive())
      view.getViewTreeObserver().removeOnPreDrawListener(this);
    clear();
    onDetach.run();
  }

  void dispose() {
    root.removeOnAttachStateChangeListener(this);
    onViewDetachedFromWindow(root);
  }

  void clear() {
    frames.clear();
    scheduled = null;
  }

  void record(SkiaRaster.HitFrame frame) {
    if (!frames.isEmpty() && frames.getLast().frame == frame) return;
    if (scheduled == null || frame == null) {
      clear();
      return;
    }
    scheduled.frame = frame;
    if (frames.size() == HISTORY) frames.removeFirst();
    frames.addLast(scheduled);
    scheduled = null;
  }

  @Override
  public boolean onPreDraw() {
    scheduled = null;
    if (!root.isHardwareAccelerated()) return true;
    AttachedSurfaceControl control = root.getRootSurfaceControl();
    if (control == null) return true;
    Entry entry = new Entry();
    WeakReference<SkiaFrameTimeline> owner = new WeakReference<>(this);
    // A discarded Surface can release its host and history before the compositor callback.
    WeakReference<Entry> key = new WeakReference<>(entry);
    try (SurfaceControl.Transaction transaction = new SurfaceControl.Transaction()) {
      transaction.addTransactionCompletedListener(
          FENCES,
          stats -> {
            long time = -1;
            try (SyncFence fence = stats.getPresentFence()) {
              if (fence != null && fence.isValid() && fence.await(Duration.ofMillis(64))) {
                time = fence.getSignalTime();
              }
            } catch (RuntimeException unavailable) {
              // Fall back to the last draw on the UI thread.
            }
            final long signal = time;
            MAIN.post(
                () -> {
                  SkiaFrameTimeline timeline = owner.get();
                  Entry received = key.get();
                  if (timeline == null || received == null || !timeline.frames.contains(received))
                    return;
                  if (signal <= 0 || signal == Long.MAX_VALUE) timeline.clear();
                  else received.presentedAt = signal;
                  timeline.onChange.run();
                });
          });
      if (control.applyTransactionOnDraw(transaction)) {
        scheduled = entry;
        return true;
      }
    } catch (RuntimeException unavailable) {
      // Presentation fences may be unavailable on this device.
    }
    return true;
  }

  // Return null when a pending presentation could change the touch target.
  SkiaRaster.HitFrame select(
      MotionEvent event, int surface, int host, float density, SkiaRaster.HitFrame fallback) {
    if (frames.isEmpty() || fallback == null) return fallback;
    long time = event.getEventTimeNanos();
    Entry visible = null;
    for (Entry entry : frames) {
      if (entry.presentedAt <= time
          && (visible == null || visible.presentedAt <= entry.presentedAt)) {
        visible = entry;
      }
    }
    if (visible == null || (visible == frames.getLast() && visible.frame == fallback))
      return fallback;
    float x = event.getX() / density;
    float y = event.getY() / density;
    // Only compare targets that still belong to this host.
    if (!SkiaRaster.sameTouchTarget(surface, host, x, y, density, visible.frame, visible.frame)
        || !SkiaRaster.sameTouchTarget(surface, host, x, y, density, fallback, fallback)) {
      return fallback;
    }
    boolean ambiguous = false;
    for (Entry entry : frames) {
      if (entry.recordedAt < visible.recordedAt
          || entry.presentedAt != Long.MAX_VALUE
          || entry.recordedAt > time) continue;
      if (!SkiaRaster.sameTouchTarget(surface, host, x, y, density, entry.frame, entry.frame)) {
        return fallback;
      }
      ambiguous |=
          !SkiaRaster.sameTouchTarget(surface, host, x, y, density, visible.frame, entry.frame);
    }
    if (ambiguous) return null;
    // Keep platform dispatch for an unchanged target, even when unrelated content moved.
    return SkiaRaster.sameTouchTarget(surface, host, x, y, density, visible.frame, fallback)
        ? fallback
        : visible.frame;
  }
}
