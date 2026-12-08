/**
 * This source code is licensed under the MIT license found in the LICENSE file in the root
 * directory of this source tree.
 */
package com.facebook.react.fabric;

import android.graphics.Bitmap;
import com.facebook.react.bridge.UiThreadUtil;
import java.util.concurrent.RejectedExecutionException;

/** Enrolls a bounded batch of pinned CPU tiles with one maps read off the render thread. */
final class SkiaCpuTileWatches {
  private static final int BATCH_SIZE = 32;
  private static final int INITIAL_DELAY_MS = 24;
  private static final SkiaTileCache.Tile[] batch = new SkiaTileCache.Tile[BATCH_SIZE];
  private static final Bitmap[] pixels = new Bitmap[BATCH_SIZE];
  private static final long[] tokens = new long[BATCH_SIZE];

  // Only the UI thread owns the list. While the worker is running, its input arrays are frozen.
  private static SkiaTileCache.Tile head;
  private static SkiaTileCache.Tile tail;
  private static int count;
  private static int retryMs = INITIAL_DELAY_MS;
  private static boolean scheduled;

  static void enqueue(SkiaTileCache.Tile tile) {
    tile.awaitingMapping = true;
    if (tail == null) head = tile;
    else tail.nextMapping = tile;
    tail = tile;
    schedule();
  }

  private static void schedule() {
    if (!scheduled && head != null) {
      scheduled = true;
      UiThreadUtil.runOnUiThread(SkiaCpuTileWatches::start, retryMs);
    }
  }

  private static void start() {
    while (head != null && count < BATCH_SIZE) {
      SkiaTileCache.Tile tile = head;
      head = tile.nextMapping;
      if (head == null) tail = null;
      tile.nextMapping = null;
      batch[count] = tile;
      pixels[count] = tile.pixels;
      tokens[count++] = tile.watchToken;
    }
    if (count == 0) {
      scheduled = false;
      return;
    }
    try {
      SkiaRaster.scheduleImagePreparation(
          () -> {
            int enrolled = 0;
            try {
              enrolled = SkiaRaster.enrollCpuTileWatches(pixels, tokens, count);
            } catch (OutOfMemoryError unavailable) {
              // Local JNI references may be unavailable. The existing charge covers the retry.
            } finally {
              final int result = enrolled;
              UiThreadUtil.runOnUiThread(() -> finish(result));
            }
          });
    } catch (RejectedExecutionException | OutOfMemoryError unavailable) {
      finish(0);
    }
  }

  private static void finish(int enrolled) {
    for (int i = 0; i < count; ++i) {
      SkiaTileCache.Tile tile = batch[i];
      batch[i] = null;
      pixels[i] = null;
      if ((enrolled & (1 << i)) != 0) {
        tile.awaitingMapping = false;
        tile.recycleIfUnowned();
      } else {
        enqueue(tile);
      }
    }
    count = 0;
    retryMs = enrolled == 0 ? Math.min(320, retryMs * 2) : INITIAL_DELAY_MS;
    scheduled = false;
    schedule();
  }
}
