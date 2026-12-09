/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.fabric;

import android.content.ComponentCallbacks2;
import android.content.Context;
import android.content.res.Configuration;
import android.graphics.Bitmap;
import android.graphics.ColorSpace;
import android.graphics.Rect;
import android.hardware.HardwareBuffer;
import android.os.SystemClock;
import android.os.Trace;
import androidx.annotation.Nullable;
import androidx.annotation.RequiresApi;
import com.facebook.react.bridge.UiThreadUtil;
import com.facebook.react.common.annotations.FrameworkAPI;
import java.util.List;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.function.BiConsumer;

/** UI-thread Ganesh context shared by the Fabric surface and its embedded view hosts. */
@RequiresApi(29)
@FrameworkAPI
public final class SkiaGpuRaster implements AutoCloseable {
  private static final long BUFFER_USAGE =
      HardwareBuffer.USAGE_GPU_COLOR_OUTPUT | HardwareBuffer.USAGE_GPU_SAMPLED_IMAGE;
  private static final long CPU_BUFFER_USAGE =
      HardwareBuffer.USAGE_CPU_WRITE_OFTEN | HardwareBuffer.USAGE_GPU_SAMPLED_IMAGE;
  private final AtomicBoolean closed = new AtomicBoolean();
  // Only the UI thread creates, draws with, or releases the native context.
  private long context;
  private boolean checkContextBeforeAllocation;
  private long nextContextAttemptMs;
  private long retryDelayMs = 1000;
  private boolean observesPressure;

  @Nullable
  Bitmap draw(int surface, int tag, int revision, float density, Rect bounds) {
    return drawInternal(null, surface, tag, revision, density, bounds, null, null);
  }

  @Nullable
  Bitmap draw(
      @Nullable Context hostContext,
      int surface,
      int tag,
      int revision,
      float density,
      Rect bounds,
      @Nullable SkiaRaster.RenderFrame frame,
      SkiaFrame.TileWatches watches) {
    if (frame == null) return null;
    return drawInternal(hostContext, surface, tag, revision, density, bounds, frame, watches);
  }

  @Nullable
  private Bitmap drawInternal(
      @Nullable Context hostContext,
      int surface,
      int tag,
      int revision,
      float density,
      Rect bounds,
      @Nullable SkiaRaster.RenderFrame frame,
      @Nullable SkiaFrame.TileWatches watches) {
    boolean guarded = watches != null;
    if (guarded && watches.rejected) return null;
    if (!prepareContext(hostContext)) return null;
    int width = bounds.width();
    int height = bounds.height();
    long area = (long) width * height;
    if (width <= 0 || height <= 0 || area > Integer.MAX_VALUE / 4) return null;
    int payload = (int) area * 4;
    int bytes = payload;
    if (!HardwareBuffer.isSupported(width, height, HardwareBuffer.RGBA_8888, 1, BUFFER_USAGE)) {
      return null;
    }
    // Reserve the known payload before allocation, then reconcile once Android wraps the buffer.
    // A frame takes the staging charge with the returned bitmap.
    if (!reserveGpuBytes(surface, 0, bytes)) return null;
    try (HardwareBuffer buffer = createBuffer(width, height, BUFFER_USAGE)) {
      int padding = reserveBufferPadding(surface, bytes, buffer, payload);
      if (padding < 0) return null;
      bytes += padding;
      if (guarded && !watches.register(new HardwareBuffer[] {buffer})) return null;
      boolean painted =
          guarded
              ? SkiaRaster.gpuFrame(
                  context,
                  buffer,
                  surface,
                  tag,
                  revision,
                  width,
                  height,
                  density,
                  bounds.left,
                  bounds.top,
                  frame)
              : SkiaRaster.gpuNode(
                  context,
                  buffer,
                  surface,
                  tag,
                  revision,
                  width,
                  height,
                  density,
                  bounds.left,
                  bounds.top);
      checkContextBeforeAllocation = !painted;
      if (painted) {
        Bitmap tile = wrapChargedBuffer(buffer, payload, bytes);
        if (tile == null) return null;
        if (guarded) {
          SkiaRaster.stageReservedGpuTile(bytes);
          bytes = 0;
        }
        return tile;
      }
    } catch (IllegalArgumentException
        | IllegalStateException
        | UnsupportedOperationException ignored) {
      // Allocation or import may fail for this tile. The caller can still paint it in software.
    } finally {
      if (bytes != 0) SkiaRaster.releaseGpuTileBytes(bytes);
    }
    return null;
  }

  private boolean prepareContext(@Nullable Context hostContext) {
    if (!UiThreadUtil.isOnUiThread() || closed.get()) return false;
    if (context == 0) {
      // Only retry on a tile miss. A temporarily unavailable EGL context can recover
      // without repeatedly initializing the driver for every tile in a software frame.
      if (SystemClock.uptimeMillis() < nextContextAttemptMs) return false;
      context = SkiaRaster.createGpu();
      if (context == 0) {
        nextContextAttemptMs = SystemClock.uptimeMillis() + retryDelayMs;
        retryDelayMs = Math.min(60_000, retryDelayMs * 2);
        return false;
      }
    }
    if (!observesPressure && hostContext != null) {
      MEMORY_CALLBACKS.acquire(hostContext);
      observesPressure = true;
    }
    // After a failed draw, recover the shared context before allocating another tile.
    if (checkContextBeforeAllocation && !SkiaRaster.ensureGpuContext(context)) return false;
    checkContextBeforeAllocation = false;
    return true;
  }

  static boolean drawBatch(
      @Nullable SkiaGpuRaster gpu,
      @Nullable SkiaTileCache cpuCache,
      Context hostContext,
      int surface,
      int host,
      float density,
      SkiaRaster.RenderFrame frame,
      List<SkiaFrame.TileRequest> requests,
      SkiaFrame.TileWatches watches,
      BiConsumer<SkiaFrame.TileRequest, Bitmap> accept) {
    watches.budgetDenied = false;
    if (watches.rejected || (gpu != null && !gpu.prepareContext(hostContext))) return false;
    long usage = gpu == null ? CPU_BUFFER_USAGE : BUFFER_USAGE;
    int count = requests.size();
    int[] geometry = gpu == null ? null : new int[count * 6];
    int[] charges = new int[count];
    long bytes = 0;
    for (int i = 0; i < count; ++i) {
      SkiaFrame.TileRequest request = requests.get(i);
      int width = request.bounds.width();
      int height = request.bounds.height();
      long area = (long) width * height;
      if (width <= 0
          || height <= 0
          || area > (Integer.MAX_VALUE - bytes) / 4
          || !HardwareBuffer.isSupported(width, height, HardwareBuffer.RGBA_8888, 1, usage)) {
        return false;
      }
      charges[i] = (int) area * 4;
      request.requiredBufferBytes = Math.max(request.requiredBufferBytes, charges[i]);
      bytes += charges[i];
      if (geometry != null) {
        int offset = i * 6;
        geometry[offset] = request.tag;
        geometry[offset + 1] = request.revision;
        geometry[offset + 2] = width;
        geometry[offset + 3] = height;
        geometry[offset + 4] = request.bounds.left;
        geometry[offset + 5] = request.bounds.top;
      }
    }
    Bitmap[] pixels = new Bitmap[count];
    SkiaCpuTileBuffers prepared = cpuCache == null ? null : SkiaCpuTileBuffers.take(cpuCache, requests);
    HardwareBuffer[] buffers;
    int held;
    if (prepared == null) {
      buffers = new HardwareBuffer[count];
      held = (int) bytes;
      if (!reserveGpuBytes(surface, 0, held)) {
        watches.budgetDenied = true;
        return false;
      }
    } else {
      buffers = prepared.buffers;
      charges = prepared.charges;
      held = prepared.bytes;
    }
    long firstToken;
    try {
      try {
        if (prepared == null) {
          for (int i = 0; i < count; ++i) {
            Rect bounds = requests.get(i).bounds;
            buffers[i] = createBuffer(bounds.width(), bounds.height(), usage);
            int charge = bufferCharge(buffers[i], charges[i]);
            if (charge < 0) return false;
            requests.get(i).requiredBufferBytes = charge;
            int padding = charge - charges[i];
            if (padding != 0 && !reserveGpuBytes(surface, held, padding)) {
              watches.budgetDenied = true;
              return false;
            }
            held += padding;
            charges[i] = charge;
          }
          if (!watches.register(buffers)) return false;
          firstToken = watches.firstToken;
        } else {
          firstToken = prepared.firstToken;
        }
        if (gpu == null) {
          for (int i = 0; i < count; ++i) {
            SkiaFrame.TileRequest request = requests.get(i);
            if (!SkiaRaster.rasterHardwareFrame(
                surface, request.tag, request.revision, buffers[i], density,
                request.bounds.left, request.bounds.top, frame)) return false;
          }
        } else if (!SkiaRaster.gpuFrames(
            gpu.context, surface, host, density, buffers, geometry, frame)) {
          gpu.checkContextBeforeAllocation = true;
          return false;
        }
        for (int i = 0; i < count; ++i) {
          Rect bounds = requests.get(i).bounds;
          int payload = bounds.width() * bounds.height() * 4;
          pixels[i] = wrapChargedBuffer(buffers[i], payload, charges[i]);
          if (pixels[i] == null) return false;
        }
      } catch (IllegalArgumentException | IllegalStateException | UnsupportedOperationException failed) {
        return false;
      }
      // A receiver can transfer its reservation to staging. Keep unclaimed
      // charges here so an aborted delivery also returns its remaining bytes.
      for (int i = 0; i < count; ++i) {
        SkiaFrame.TileRequest request = requests.get(i);
        request.reservedGpuBytes = charges[i];
        request.watchToken = firstToken + i;
        Bitmap tile = pixels[i];
        pixels[i] = null;
        try {
          accept.accept(request, tile);
        } finally {
          int unclaimed = request.reservedGpuBytes;
          if (unclaimed != 0) SkiaRaster.releaseGpuTileBytes(unclaimed);
          request.reservedGpuBytes = 0;
          held -= charges[i];
        }
      }
      if (cpuCache != null) cpuCache.recordCpuBatch(requests, charges);
      return true;
    } finally {
      for (Bitmap unused : pixels) if (unused != null) unused.recycle();
      for (HardwareBuffer buffer : buffers) if (buffer != null) buffer.close();
      if (held != 0) SkiaRaster.releaseGpuTileBytes(held);
    }
  }

  static boolean reserveGpuBytes(int surface, int pendingBytes, int bytes) {
    SkiaTileCache.Budget budget = SkiaTileCache.DEFAULT_BUDGET;
    if (budget.canPrepareGpuTile(surface, pendingBytes, bytes)
        && SkiaRaster.tryReserveGpuTileBytes(bytes)) return true;
    return SkiaCpuTileBuffers.yieldToDemand()
        && budget.canPrepareGpuTile(surface, pendingBytes, bytes)
        && SkiaRaster.tryReserveGpuTileBytes(bytes);
  }

  // Release the read-only view before the GPU writes. Failure leaves the payload reservation intact.
  private static int reserveBufferPadding(
      int surface, int pendingBytes, HardwareBuffer buffer, int payload) {
    int charge = bufferCharge(buffer, payload);
    if (charge < 0) return -1;
    int padding = charge - payload;
    return padding == 0 || reserveGpuBytes(surface, pendingBytes, padding) ? padding : -1;
  }

  static HardwareBuffer createCpuBuffer(int width, int height) {
    return createBuffer(width, height, CPU_BUFFER_USAGE);
  }

  static int bufferCharge(HardwareBuffer buffer, int payload) {
    Bitmap probe = Bitmap.wrapHardwareBuffer(buffer, ColorSpace.get(ColorSpace.Named.SRGB));
    if (probe == null) return -1;
    try {
      return Math.max(payload, probe.getAllocationByteCount());
    } finally {
      probe.recycle();
    }
  }

  @Nullable
  private static Bitmap wrapChargedBuffer(HardwareBuffer buffer, int payload, int charge) {
    Bitmap tile = Bitmap.wrapHardwareBuffer(buffer, ColorSpace.get(ColorSpace.Named.SRGB));
    if (tile != null && Math.max(payload, tile.getAllocationByteCount()) != charge) {
      tile.recycle();
      return null;
    }
    return tile;
  }

  private static HardwareBuffer createBuffer(int width, int height, long usage) {
    Trace.beginSection("Fabric Skia create HardwareBuffer");
    try {
      return HardwareBuffer.create(width, height, HardwareBuffer.RGBA_8888, 1, usage);
    } finally {
      Trace.endSection();
    }
  }

  // All GPU surfaces on the UI thread share one Ganesh cache, even with their views detached.
  private static final MemoryCallbacks MEMORY_CALLBACKS = new MemoryCallbacks();

  private static final class MemoryCallbacks implements ComponentCallbacks2 {
    private @Nullable Context application;
    private int owners;

    void acquire(Context hostContext) {
      if (owners == 0) {
        application = hostContext.getApplicationContext();
        application.registerComponentCallbacks(this);
      }
      owners++;
    }

    void release() {
      if (--owners == 0 && application != null) {
        application.unregisterComponentCallbacks(this);
        application = null;
      }
    }

    @Override
    public void onTrimMemory(int level) {
      if (level >= TRIM_MEMORY_RUNNING_LOW) onLowMemory();
    }

    @Override
    public void onLowMemory() {
      if (!UiThreadUtil.isOnUiThread()) {
        UiThreadUtil.runOnUiThread(this::onLowMemory);
      } else if (owners != 0) {
        SkiaRaster.trimGpuRasterCache();
      }
    }

    @Override
    public void onConfigurationChanged(Configuration config) {}
  }

  @Override
  public void close() {
    if (UiThreadUtil.isOnUiThread()) {
      closed.set(true);
      releaseOnUiThread();
    } else if (!closed.getAndSet(true)) {
      UiThreadUtil.runOnUiThread(this::releaseOnUiThread);
    }
  }

  private void releaseOnUiThread() {
    if (observesPressure) {
      MEMORY_CALLBACKS.release();
      observesPressure = false;
    }
    if (context != 0) {
      SkiaRaster.releaseGpu(context);
      context = 0;
    }
  }
}
