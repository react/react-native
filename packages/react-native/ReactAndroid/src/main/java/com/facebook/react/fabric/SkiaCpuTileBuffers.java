/**
 * This source code is licensed under the MIT license found in the LICENSE file in the root
 * directory of this source tree.
 */
package com.facebook.react.fabric;

import android.hardware.HardwareBuffer;
import android.os.SystemClock;
import androidx.annotation.Nullable;
import com.facebook.react.bridge.UiThreadUtil;
import java.util.List;
import java.util.concurrent.RejectedExecutionException;

/** An optional batch of blank buffers for recurring CPU tile misses on a recording canvas. */
final class SkiaCpuTileBuffers {
  // The UI thread owns the slot and its reservation. The worker owns the handles until finish().
  private static @Nullable SkiaCpuTileBuffers pending;
  private static final int EXPIRY_MS = 100;

  final HardwareBuffer[] buffers;
  final int[] charges;
  final int bytes;
  long firstToken;
  private final SkiaTileCache owner;
  private final int[] sizes;
  private boolean ready;
  private volatile boolean canceled;

  private SkiaCpuTileBuffers(
      SkiaTileCache owner, List<SkiaFrame.TileRequest> requests, int[] charges, int bytes) {
    this.owner = owner;
    this.bytes = bytes;
    this.charges = charges.clone();
    buffers = new HardwareBuffer[charges.length];
    sizes = new int[charges.length * 2];
    for (int i = 0; i < charges.length; i++) {
      sizes[2 * i] = requests.get(i).bounds.width();
      sizes[2 * i + 1] = requests.get(i).bounds.height();
    }
  }

  @Nullable
  static SkiaCpuTileBuffers forNextFrame(
      SkiaTileCache owner, List<SkiaFrame.TileRequest> requests, int[] charges) {
    int shape = 1;
    int bytes = 0;
    for (int i = 0; i < charges.length; i++) {
      shape = 31 * shape + requests.get(i).bounds.width();
      shape = 31 * shape + requests.get(i).bounds.height();
      bytes += charges[i];
    }
    if (!owner.recurringCpuMiss(SystemClock.uptimeMillis(), shape) || pending != null) return null;

    // Reuse the measured charges, including driver padding. Check again on the worker.
    try {
      return new SkiaCpuTileBuffers(owner, requests, charges, bytes);
    } catch (OutOfMemoryError unavailable) {
      return null;
    }
  }

  void offer() {
    if (pending != null || !owner.reserveCpuBuffers(bytes)) return;
    pending = this;
    try {
      SkiaRaster.scheduleImagePreparation(this::allocate);
    } catch (RejectedExecutionException | OutOfMemoryError unavailable) {
      release();
      return;
    }
    UiThreadUtil.runOnUiThread(this::expire, EXPIRY_MS);
  }

  private void allocate() {
    try {
      for (int i = 0; i < buffers.length; i++) {
        if (canceled) return;
        int width = sizes[2 * i];
        int height = sizes[2 * i + 1];
        buffers[i] = SkiaGpuRaster.createCpuBuffer(width, height);
        if (SkiaGpuRaster.bufferCharge(buffers[i], width * height * 4) != charges[i]) return;
      }
      if (!canceled) firstToken = SkiaRaster.watchGpuTiles(buffers);
    } catch (IllegalArgumentException | IllegalStateException | UnsupportedOperationException
        | OutOfMemoryError ignored) {
      // On-demand rasterization can retry with current dimensions and available memory.
    } finally {
      UiThreadUtil.runOnUiThread(this::finish);
    }
  }

  private void finish() {
    ready = true;
    if (canceled || firstToken == 0) release();
  }

  @Nullable
  static SkiaCpuTileBuffers take(SkiaTileCache owner, List<SkiaFrame.TileRequest> requests) {
    SkiaCpuTileBuffers batch = pending;
    if (batch == null || batch.owner != owner || batch.canceled) return null;
    if (!batch.matches(requests)) {
      batch.expire();
      return null;
    }
    if (!batch.ready) return null;
    // The caller now owns both the handles and the existing process reservation.
    pending = null;
    owner.preparedCpuBytes = 0;
    return batch;
  }

  static boolean matchesReady(SkiaTileCache owner, List<SkiaFrame.TileRequest> requests) {
    return readyOwner() == owner && pending.matches(requests);
  }

  private boolean matches(List<SkiaFrame.TileRequest> requests) {
    if (requests.size() != buffers.length) return false;
    for (int i = 0; i < requests.size(); i++) {
      if (requests.get(i).bounds.width() != sizes[2 * i]
          || requests.get(i).bounds.height() != sizes[2 * i + 1]) return false;
    }
    return true;
  }

  static void cancel(SkiaTileCache owner) {
    if (!UiThreadUtil.isOnUiThread()) {
      UiThreadUtil.runOnUiThread(() -> cancel(owner));
      return;
    }
    if (pending != null && pending.owner == owner) pending.expire();
  }

  @Nullable
  static SkiaTileCache readyOwner() {
    return pending != null && pending.ready && !pending.canceled ? pending.owner : null;
  }

  static boolean yieldToDemand() {
    SkiaCpuTileBuffers batch = pending;
    if (batch == null) return false;
    batch.expire();
    return batch.ready;
  }

  private void expire() {
    if (pending != this) return;
    canceled = true;
    // A pending allocation retains its reservation until the worker closes or hands over all handles.
    if (ready) release();
  }

  private void release() {
    for (HardwareBuffer buffer : buffers) if (buffer != null) buffer.close();
    SkiaRaster.releaseGpuTileBytes(bytes);
    owner.preparedCpuBytes = 0;
    pending = null;
  }
}
