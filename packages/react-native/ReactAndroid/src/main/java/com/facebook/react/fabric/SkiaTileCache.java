/**
 * This source code is licensed under the MIT license found in the LICENSE file in the root
 * directory of this source tree.
 */
package com.facebook.react.fabric;

import android.content.ComponentCallbacks2;
import android.content.res.Configuration;
import android.graphics.Bitmap;
import android.graphics.BitmapShader;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Picture;
import android.graphics.RecordingCanvas;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Shader;
import android.os.Build;
import android.os.SystemClock;
import android.os.Trace;
import android.util.LruCache;
import android.util.SparseArray;
import android.view.View;
import java.util.Collections;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.WeakHashMap;
import java.util.function.LongConsumer;
import java.util.function.Supplier;

/** Owns a Fabric host's cached and staged raster tiles and their shared memory reservations. */
final class SkiaTileCache extends LruCache<Integer, SkiaTileCache.Tile>
    implements View.OnAttachStateChangeListener, ComponentCallbacks2 {
  static final class Tile {
    final Rect bounds;
    final int revision;
    final Bitmap pixels;
    final boolean hardware;
    // Zero for software-only draws, positive after budget denial, negative for other failures.
    int cpuRetryBytes;
    private final long bytes;
    long watchToken;
    boolean emitted;
    boolean awaitingMapping;
    Tile nextMapping;
    private boolean mayRetainBitmap;
    private boolean cached;
    private boolean displayed;
    private int stagedReferences;

    Tile(Rect bounds, int revision, Bitmap pixels, boolean hardware, long bytes, int cpuRetryBytes) {
      this.bounds = new Rect(bounds);
      this.revision = revision;
      this.pixels = pixels;
      this.hardware = hardware;
      this.cpuRetryBytes = cpuRetryBytes;
      this.bytes = bytes;
    }

    private Picture picture;
    private RectF recordedBounds;

    void draw(Canvas canvas, RectF destination, Paint paint) {
      if (hardware || watchToken == 0) {
        canvas.drawBitmap(pixels, null, destination, paint);
        return;
      }
      if (Build.VERSION.SDK_INT >= 28) {
        // Preserve destination-space filtering and translation when another Picture
        // records this draw. Scaling a recording made at intrinsic size differs.
        if (picture == null || !destination.equals(recordedBounds)) {
          Picture next = new Picture();
          Canvas recording =
              next.beginRecording(
                  Math.max(1, (int) Math.ceil(destination.right)),
                  Math.max(1, (int) Math.ceil(destination.bottom)));
          try {
            recording.drawBitmap(pixels, null, destination, paint);
          } finally {
            next.endRecording();
          }
          recordedBounds = new RectF(destination);
          picture = next;
        }
        picture.draw(canvas);
      } else {
        // Legacy Picture may snapshot mutable pixels. Record once and keep a
        // native reference to the backing mapping in the recorded paint.
        if (picture == null) {
          Picture next = new Picture();
          Canvas recording = next.beginRecording(pixels.getWidth(), pixels.getHeight());
          try {
            Paint ink = new Paint(paint);
            ink.setShader(new BitmapShader(pixels, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP));
            recording.drawBitmap(
                pixels, null, new Rect(0, 0, pixels.getWidth(), pixels.getHeight()), ink);
          } finally {
            next.endRecording();
          }
          picture = next;
        }
        canvas.drawPicture(picture, destination);
      }
    }

    void recycleIfUnowned() {
      if (cached || displayed || stagedReferences != 0) return;
      if (!hardware && !emitted && watchToken != 0) {
        SkiaRaster.discardCpuTileWatch(watchToken);
        watchToken = 0;
      }
      if (!mayRetainBitmap && !awaitingMapping) pixels.recycle();
    }
  }

  interface Reservation {
    int limitForStagedTile(int bytes);
    void restageCachedTile(int bytes);
    void finishAdmission(int cacheBytes, int tileBytes);
  }

  interface RasterRevision {
    boolean isCurrent(int surface, int tag, int revision);
  }

  static final class Budget {
    final int surfaceBytes;
    final int processBytes;
    final LongConsumer changeStagedBytes;
    final Supplier<Reservation> reservationFactory;
    // Hosts (including portals) own their cache. The budget must not keep a host alive.
    private final Set<SkiaTileCache> caches = Collections.newSetFromMap(new WeakHashMap<>());

    Budget(
        int surfaceBytes,
        int processBytes,
        LongConsumer changeStagedBytes,
        Supplier<Reservation> reservationFactory) {
      this.changeStagedBytes = changeStagedBytes;
      this.reservationFactory = reservationFactory;
      this.surfaceBytes = surfaceBytes;
      this.processBytes = processBytes;
    }

    synchronized void register(SkiaTileCache cache) {
      caches.add(cache);
    }

    synchronized void removeDeletedTags(int surface, int[] tags, RasterRevision live) {
      for (SkiaTileCache cache : caches) {
        if (cache.surface == surface) {
          for (int tag : tags) {
            Tile tile = cache.get(tag);
            // The UI callback can run after a replacement with the same tag has drawn.
            if (tile != null && !live.isCurrent(surface, tag, tile.revision)) cache.remove(tag);
          }
        }
      }
    }

    private long surfaceRoom(int surface) {
      long room = surfaceBytes;
      for (SkiaTileCache cache : caches) {
        if (cache.surface == surface) room -= cache.size() + cache.stagedOnlyBytes + cache.preparedCpuBytes;
      }
      return room;
    }

    synchronized long cpuRetryRoom(int surface, int needed, boolean collect, long visibleAllowance) {
      // A ready batch can be taken by its owner or yielded to another host on demand.
      SkiaTileCache owner = SkiaCpuTileBuffers.readyOwner();
      int prepared = owner == null ? 0 : owner.preparedCpuBytes;
      long room = surfaceRoom(surface) + visibleAllowance;
      if (owner != null && owner.surface == surface) room += prepared;
      return SkiaRaster.cpuTileRetryRoom(surface, room, prepared, needed, collect);
    }

    boolean canPrepareGpuTile(int surface, int pendingBytes, int bytes) {
      return hasTileRoom(surface, pendingBytes, bytes, 0);
    }

    synchronized boolean hasTileRoom(
        int surface, int pendingBytes, int bytes, long visibleAllowance) {
      long room = surfaceRoom(surface) + visibleAllowance - pendingBytes;
      return bytes <= room && SkiaRaster.inFlightTileBytes(surface, room, bytes) <= room - bytes;
    }

    synchronized void admit(SkiaTileCache cache, int tag, Tile tile, int bytes) {
      long surfaceRoom = surfaceBytes;
      long processRoom = processBytes;
      for (SkiaTileCache other : caches) {
        // Only this cache's LRU entries can be replaced to admit the new tile.
        // The incoming tile already owns its staging charge.
        long held = other.stagedOnlyBytes + other.preparedCpuBytes + (other == cache ? -tile.bytes : other.size());
        processRoom -= held;
        if (other.surface == cache.surface) surfaceRoom -= held;
        if (bytes > processRoom || bytes > surfaceRoom) return;
      }
      if (this == DEFAULT_BUDGET) {
        // Reap before evicting or refusing a tile when current entries could still fit.
        surfaceRoom -= SkiaRaster.inFlightTileBytes(cache.surface, surfaceRoom - cache.size(), bytes);
        if (surfaceRoom < bytes) return;
      }
      int room = (int) Math.min(surfaceRoom, processRoom);
      cache.admit(tag, tile, bytes, Math.min(room, cache.maxSize()));
    }
  }

  static final Budget DEFAULT_BUDGET =
      new Budget(
          16 * 1024 * 1024,
          64 * 1024 * 1024,
          SkiaRaster::changeStagedTileBytes,
          SkiaRaster::createTileReservation);

  private final SparseArray<Tile> stagedTiles = new SparseArray<>();
  private final int surface;
  private final Budget budget;
  private final int host;
  // Bytes held only by preparation/emission, excluding tiles still charged to the LRU.
  private long stagedOnlyBytes;
  private long stagedCachedBytes;
  private boolean registered;
  private boolean trimmedDuringFrame;
  private boolean admitting;
  private Reservation reservation;
  volatile int preparedCpuBytes;
  private long lastCpuBatchMs;
  private int lastCpuShape;
  private boolean sawCpuBatch;
  private SkiaCpuTileBuffers nextCpuBuffers;

  void recordCpuBatch(List<SkiaFrame.TileRequest> requests, int[] charges) {
    if (sawCpuBatch) return;
    sawCpuBatch = true;
    nextCpuBuffers = SkiaCpuTileBuffers.forNextFrame(this, requests, charges);
  }

  void offerNextCpuBuffers() {
    if (nextCpuBuffers != null && !trimmedDuringFrame) nextCpuBuffers.offer();
  }

  boolean recurringCpuMiss(long now, int shape) {
    if (trimmedDuringFrame || !registered) return false;
    boolean recurring = lastCpuBatchMs != 0 && now - lastCpuBatchMs <= 250 && shape == lastCpuShape;
    lastCpuBatchMs = now;
    lastCpuShape = shape;
    return recurring;
  }

  boolean reserveCpuBuffers(int bytes) {
    if (!budget.canPrepareGpuTile(surface, 0, bytes) || !SkiaRaster.tryReserveGpuTileBytes(bytes)) {
      return false;
    }
    preparedCpuBytes = bytes;
    return true;
  }

  SkiaTileCache(int surface, int host, Budget budget) {
    super(budget.surfaceBytes);
    this.surface = surface;
    this.budget = budget;
    this.host = host;
    budget.register(this);
  }

  @Override
  protected int sizeOf(Integer key, Tile tile) {
    return (int) Math.min(Integer.MAX_VALUE, tile.bytes);
  }

  boolean usesSharedCpuTiles() {
    return budget == DEFAULT_BUDGET;
  }

  Bitmap allocateCpuTile(Rect bounds) {
    int width = bounds.width();
    int height = bounds.height();
    long pixels = (long) width * height;
    // Bitmap reports its allocation in a signed int.
    if (width <= 0 || height <= 0 || pixels > Integer.MAX_VALUE / 4) return null;
    if (usesSharedCpuTiles()) return allocateSharedCpuTile(width, height);
    long payload = pixels * 4;
    changeStagedBytes(payload);
    Bitmap bitmap = null;
    try {
      bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
      long padding = bitmap.getAllocationByteCount() - payload;
      if (padding != 0) changeStagedBytes(padding);
      return bitmap;
    } catch (RuntimeException | Error failure) {
      if (bitmap != null) bitmap.recycle();
      changeStagedBytes(-payload);
      throw failure;
    }
  }

  int deniedCpuBytes;
  private long discardedRetryBytes;
  private long retrySurfaceAllowance;
  private SparseArray<Tile> displayed = new SparseArray<>();
  private SparseArray<Tile> nextDisplay = new SparseArray<>();

  Tile displayedTile(int tag) {
    return displayed.get(tag);
  }

  void recordDisplay(int tag, Tile tile) {
    if (!trimmedDuringFrame && tile.watchToken != 0) {
      nextDisplay.put(tag, tile);
      tile.displayed = true;
    }
  }

  private static void releaseDisplay(SparseArray<Tile> previous, SparseArray<Tile> retained) {
    for (int i = 0; i < previous.size(); i++) {
      Tile tile = previous.valueAt(i);
      if (retained.get(previous.keyAt(i)) != tile) {
        tile.displayed = false;
        tile.recycleIfUnowned();
      }
    }
    previous.clear();
  }

  void publishDisplay() {
    releaseDisplay(displayed, nextDisplay);
    SparseArray<Tile> previous = displayed;
    displayed = nextDisplay;
    nextDisplay = previous;
  }

  void discardNextDisplay() {
    releaseDisplay(nextDisplay, displayed);
  }

  void clearDisplay() {
    discardNextDisplay();
    releaseDisplay(displayed, nextDisplay);
  }

  // Required output larger than the ordinary surface share must still fit the process
  // budget. Leave the ordinary share available for other layers in this host's frame.
  // A retired tile held only by an external draw no longer qualifies for this allowance.
  private long visibleAllowance(int needed) {
    Set<Tile> required = new HashSet<>();
    long bytes = needed;
    for (int i = 0; i < stagedTiles.size(); i++) {
      Tile tile = stagedTiles.valueAt(i);
      if (required.add(tile)) bytes += tile.bytes;
    }
    // The published frame stays drawable until the entire replacement is ready.
    // Include both generations, charging reused storage only once.
    for (int i = 0; i < displayed.size(); i++) {
      Tile tile = displayed.valueAt(i);
      if (required.add(tile)) bytes += tile.bytes;
    }
    return bytes > budget.surfaceBytes ? bytes : 0;
  }

  void noteDeniedAllocation(int needed) {
    deniedCpuBytes = needed;
    // Rollback clears preparation before the retry callback runs. Keep its surface
    // allowance for the wakeup check. Allocation always checks the current frame again.
    retrySurfaceAllowance = visibleAllowance(needed);
  }

  private boolean reserveRequiredCpuBytes(int pending, int bytes) {
    if (SkiaGpuRaster.reserveGpuBytes(surface, pending, bytes)) return true;
    long allowance = visibleAllowance(pending + bytes);
    if (allowance > 0
        && budget.hasTileRoom(surface, pending, bytes, allowance)
        && SkiaRaster.tryReserveGpuTileBytes(bytes)) return true;
    deniedCpuBytes = pending + bytes;
    retrySurfaceAllowance = allowance;
    return false;
  }

  boolean canRetryAllocation() {
    if (deniedCpuBytes == 0) return false;
    long needed = discardedRetryBytes + deniedCpuBytes;
    if (needed > budget.processBytes) return false;
    return budget.cpuRetryRoom(surface, (int) needed, true, retrySurfaceAllowance) >= needed;
  }

  private Bitmap allocateSharedCpuTile(int width, int height) {
    long peak = SkiaCpuBitmap.peakBytes(width, height);
    if (peak > Integer.MAX_VALUE) return null;
    if (!reserveRequiredCpuBytes(0, (int) peak)) return null;
    int reserved = (int) peak;
    Bitmap bitmap = null;
    try {
      bitmap = SkiaCpuBitmap.create(width, height);
      if (bitmap == null) {
        noteDeniedAllocation(reserved);
        return null;
      }
      long retained = cpuTileBytes(bitmap);
      if (retained > Integer.MAX_VALUE) return null;
      int difference = (int) retained - reserved;
      if (difference > 0 && !reserveRequiredCpuBytes(reserved, difference)) return null;
      if (difference < 0) SkiaRaster.releaseGpuTileBytes(-difference);
      reserved = (int) retained;
      SkiaRaster.stageReservedGpuTile(reserved);
      changeHostStagedBytes(reserved);
      reserved = 0;
      Bitmap result = bitmap;
      bitmap = null;
      return result;
    } finally {
      if (bitmap != null) bitmap.recycle();
      if (reserved != 0) SkiaRaster.releaseGpuTileBytes(reserved);
    }
  }

  private long cpuTileBytes(Bitmap bitmap) {
    int bytes = bitmap.getAllocationByteCount();
    return usesSharedCpuTiles()
        ? SkiaCpuBitmap.retainedBytes(bitmap.getWidth(), bitmap.getHeight(), bytes)
        : bytes;
  }

  void discardCpuTile(Bitmap bitmap) {
    long bytes = cpuTileBytes(bitmap);
    bitmap.recycle();
    changeStagedBytes(-bytes);
  }

  void changeStagedBytes(long delta) {
    budget.changeStagedBytes.accept(delta);
    changeHostStagedBytes(delta);
  }

  private void changeHostStagedBytes(long delta) {
    stagedOnlyBytes += delta;
    if (Build.VERSION.SDK_INT >= 29 && Trace.isEnabled()) {
      Trace.setCounter("Fabric Skia staged-only tile bytes " + host, stagedOnlyBytes);
    }
  }

  private void changeStagedOwnership(Tile tile, long delta) {
    if (tile.cached) stagedCachedBytes += delta;
    else changeStagedBytes(delta);
  }

  void stage(int entry, Tile tile) {
    stagedTiles.put(entry, tile);
    if (++tile.stagedReferences == 1) changeStagedOwnership(tile, tile.bytes);
  }

  Tile getStaged(int entry) {
    return stagedTiles.get(entry);
  }

  Tile takeStaged(int entry) {
    Tile tile = stagedTiles.get(entry);
    if (tile != null) stagedTiles.remove(entry);
    return tile;
  }

  private long retryRoom;
  private long nextRetrySweepMs;

  boolean canRetryCpuBuffer(int needed) {
    if (needed <= 0) return needed == 0;
    if (retryRoom < 0) {
      long now = SystemClock.uptimeMillis();
      boolean collect = now >= nextRetrySweepMs;
      retryRoom = budget.cpuRetryRoom(surface, needed, collect, 0);
      if (collect) nextRetrySweepMs = now + 250;
    }
    if (needed > retryRoom) return false;
    // Select upgrades within this frame's headroom. drawBatch still reserves the actual bytes.
    retryRoom -= needed;
    return true;
  }

  void beginFrame() {
    deniedCpuBytes = 0;
    discardedRetryBytes = 0;
    retrySurfaceAllowance = 0;
    sawCpuBatch = false;
    retryRoom = -1;
    trimmedDuringFrame = false;
    clearStaged();
  }

  void clearStaged() {
    nextCpuBuffers = null;
    for (int i = 0; i < stagedTiles.size(); i++) releaseStaged(stagedTiles.valueAt(i));
    stagedTiles.clear();
  }

  void markEmitted(Tile tile, Canvas canvas) {
    // Framework draws only need native pixels. A custom Canvas may retain the Java bitmap.
    if (canvas.getClass() != Canvas.class
        && (Build.VERSION.SDK_INT < 29 || !(canvas instanceof RecordingCanvas))) {
      tile.mayRetainBitmap = true;
    }
    if (tile.emitted) return;
    if (!tile.hardware && tile.watchToken != 0) SkiaCpuTileWatches.enqueue(tile);
    if (tile.watchToken != 0 && tile.cached && reservation instanceof SkiaRaster.TileReservation) {
      SkiaRaster.setGpuTileCacheOwner(
          tile.watchToken, (SkiaRaster.TileReservation) reservation, surface, (int) tile.bytes);
    }
    tile.emitted = true;
  }

  void releaseStaged(Tile tile) {
    if (--tile.stagedReferences != 0) return;
    if (deniedCpuBytes > 0 && !tile.cached && !tile.emitted) {
      // The next attempt needs both the denied allocation and the prepared pixels
      // it lost on rollback. Cached or previously displayed pixels remain charged.
      discardedRetryBytes += tile.bytes;
    }
    tile.recycleIfUnowned();
    if (!tile.cached && tile.emitted && tile.watchToken != 0) {
      SkiaRaster.retireGpuTile(tile.watchToken, surface, (int) tile.bytes);
      changeHostStagedBytes(-tile.bytes);
    } else {
      changeStagedOwnership(tile, -tile.bytes);
    }
  }

  @Override
  protected void entryRemoved(boolean evicted, Integer tag, Tile oldTile, Tile replacement) {
    oldTile.cached = false;
    oldTile.recycleIfUnowned();
    if (oldTile.stagedReferences != 0) {
      if (oldTile.watchToken != 0 && (oldTile.emitted || !oldTile.hardware)) {
        SkiaRaster.setGpuTileCacheOwner(oldTile.watchToken, null, surface, 0);
      }
      stagedCachedBytes -= oldTile.bytes;
      // Eviction transfers the existing cache lease to the unfinished frame.
      reservation.restageCachedTile(sizeOf(tag, oldTile));
      changeHostStagedBytes(oldTile.bytes);
    } else if (oldTile.emitted && oldTile.watchToken != 0) {
      int bytes = sizeOf(tag, oldTile);
      reservation.restageCachedTile(bytes);
      SkiaRaster.retireGpuTile(oldTile.watchToken, surface, bytes);
    } else if (!admitting && reservation != null) {
      reservation.finishAdmission(size(), 0);
    }
  }

  private void admit(int tag, Tile tile, int bytes, int room) {
    if (bytes > room - stagedCachedBytes) return;
    if (reservation == null) reservation = budget.reservationFactory.get();
    int granted = Math.min(room, reservation.limitForStagedTile(bytes));
    if (bytes > granted - stagedCachedBytes) return;
    admitting = true;
    try {
      if (size() > granted - bytes && !makeRoomFor(tag, granted - bytes)) return;
      put(tag, tile);
      tile.cached = true;
      if (!tile.hardware
          && tile.watchToken != 0
          && reservation instanceof SkiaRaster.TileReservation) {
        // A cache can become unreachable before this tile is drawn. Its lease
        // owns the empty watch until emission supplies a consumer byte charge.
        SkiaRaster.setGpuTileCacheOwner(
            tile.watchToken, (SkiaRaster.TileReservation) reservation, surface, 0);
      }
      changeHostStagedBytes(-tile.bytes);
      stagedCachedBytes += tile.bytes;
      trimToSize(granted);
    } finally {
      admitting = false;
      reservation.finishAdmission(size(), tile.cached ? bytes : 0);
    }
  }

  private boolean makeRoomFor(int tag, int remaining) {
    // Evicting an emitted hardware tile transfers its bytes to the GPU consumer.
    // Only replace entries that can actually fund this admission.
    Map<Integer, Tile> entries = snapshot();
    Tile replaced = entries.remove(tag);
    long retained = size();
    if (replaced != null && canRelease(replaced)) retained -= replaced.bytes;
    long pinned = retained;
    for (Tile tile : entries.values()) {
      if (canRelease(tile)) pinned -= tile.bytes;
    }
    if (pinned > remaining) {
      // Start retiring old display-list tiles without spending their bytes twice.
      // Keeping them in the LRU would prevent future frames from recovering room.
      if (replaced != null && replaced.stagedReferences == 0 && !canRelease(replaced)) {
        remove(tag);
        pinned -= replaced.bytes;
      }
      for (Map.Entry<Integer, Tile> entry : entries.entrySet()) {
        if (pinned <= remaining) break;
        Tile victim = entry.getValue();
        if (victim.stagedReferences == 0 && !canRelease(victim)) {
          remove(entry.getKey());
          pinned -= victim.bytes;
        }
      }
      return false;
    }
    for (Map.Entry<Integer, Tile> entry : entries.entrySet()) {
      if (retained <= remaining) break;
      if (canRelease(entry.getValue())) {
        remove(entry.getKey());
        retained -= entry.getValue().bytes;
      }
    }
    return true;
  }

  private static boolean canRelease(Tile tile) {
    return tile.stagedReferences == 0 && !(tile.emitted && tile.watchToken != 0);
  }

  void stageNew(int entry, int tag, int revision, Rect bounds, Bitmap pixels, boolean hardware, long watchToken, int cpuRetryBytes) {
    long allocation = pixels.getAllocationByteCount();
    // Hardware allocations can include row padding and driver overhead.
    long charge =
        hardware
            ? Math.max(allocation, (long) bounds.width() * bounds.height() * 4)
            : cpuTileBytes(pixels);
    // CPU painting already charged this host. GPU wrapping transferred its native
    // reservation to staging before handing the bitmap to this host.
    Tile tile;
    try {
      if (hardware) changeHostStagedBytes(charge);
      tile = new Tile(bounds, revision, pixels, hardware, charge, cpuRetryBytes);
      tile.watchToken = watchToken;
      tile.stagedReferences = 1;
      stagedTiles.put(entry, tile);
    } catch (RuntimeException | Error failure) {
      if (!hardware && watchToken != 0) SkiaRaster.discardCpuTileWatch(watchToken);
      // Frame cleanup can only release tiles that made it into the staging table.
      pixels.recycle();
      changeStagedBytes(-charge);
      throw failure;
    }
    // LruCache.put would evict every other tile before discarding an oversized entry.
    int bytes = sizeOf(tag, tile);
    if (!trimmedDuringFrame && bytes <= maxSize()) budget.admit(this, tag, tile, bytes);
  }

  @Override
  public void onViewAttachedToWindow(View view) {
    if (!registered) {
      view.getContext().getApplicationContext().registerComponentCallbacks(this);
      registered = true;
    }
  }

  @Override
  public void onViewDetachedFromWindow(View view) {
    if (registered) {
      view.getContext().getApplicationContext().unregisterComponentCallbacks(this);
      registered = false;
    }
    onLowMemory();
  }

  @Override
  public void onTrimMemory(int level) {
    if (level >= TRIM_MEMORY_RUNNING_LOW) onLowMemory();
  }

  @Override
  public void onLowMemory() {
    // Finish drawing the active frame, but keep its remaining tiles out of the LRU.
    trimmedDuringFrame = true;
    clearDisplay();
    lastCpuBatchMs = 0;
    if (preparedCpuBytes != 0) SkiaCpuTileBuffers.cancel(this);
    evictAll();
  }

  @Override
  public void onConfigurationChanged(Configuration newConfig) {}
}
