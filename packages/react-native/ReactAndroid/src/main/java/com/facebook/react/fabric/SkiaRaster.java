/**
 * This source code is licensed under the MIT license found in the LICENSE file in the root
 * directory of this source tree.
 */
package com.facebook.react.fabric;

import android.content.Context;
import android.graphics.Bitmap;
import android.os.Trace;
import androidx.annotation.Nullable;
import com.facebook.common.executors.CallerThreadExecutor;
import com.facebook.common.references.CloseableReference;
import com.facebook.datasource.DataSource;
import com.facebook.drawee.backends.pipeline.Fresco;
import com.facebook.imagepipeline.datasource.BaseBitmapDataSubscriber;
import com.facebook.imagepipeline.image.CloseableImage;
import com.facebook.imagepipeline.request.ImageRequest;
import com.facebook.jni.HybridData;
import com.facebook.proguard.annotations.DoNotStrip;
import com.facebook.react.bridge.ReadableNativeArray;
import com.facebook.react.common.annotations.FrameworkAPI;
import com.facebook.react.views.image.ReactImageRequests;
import java.util.WeakHashMap;
import java.util.concurrent.Executor;
import java.util.concurrent.Executors;

/** JNI interface shared by the Fabric mounting manager and the root bitmap host. */
@DoNotStrip
@FrameworkAPI
public final class SkiaRaster {
  // Native admission bounds queued and running preparations across all surfaces.
  private static final Executor preparationExecutor = Executors.newCachedThreadPool();

  @DoNotStrip
  static void scheduleImagePreparation(Runnable task) {
    preparationExecutor.execute(task);
  }

  private final Context context;
  private final Runnable invalidateRoot;

  SkiaRaster(Context context, Runnable invalidateRoot) {
    this.context = context.getApplicationContext();
    this.invalidateRoot = invalidateRoot;
    SkiaFonts.initialize(this.context);
  }

  static native boolean isAvailable();

  static native long createGpu();

  static native boolean ensureGpuContext(long raster);

  static native void trimGpuRasterCache();

  static native void releaseGpu(long raster);

  static native boolean gpuNode(
      long raster,
      Object buffer,
      int surface,
      int tag,
      int revision,
      int width,
      int height,
      float scale,
      int left,
      int top);

  public native void attach(int surfaceId);

  @DoNotStrip
  private static final class DecodedBitmap {
    @DoNotStrip private final HybridData mHybridData;
    private int generation;

    @DoNotStrip
    private DecodedBitmap(HybridData data) {
      mHybridData = data;
    }
  }

  @DoNotStrip
  static final class TileReservation implements SkiaTileCache.Reservation {
    @DoNotStrip private final HybridData mHybridData;

    @DoNotStrip
    private TileReservation(HybridData data) {
      mHybridData = data;
    }

    @Override
    public int limitForStagedTile(int bytes) {
      return stagedTileCacheLimit(this, bytes);
    }

    @Override
    public void restageCachedTile(int bytes) {
      SkiaRaster.restageCachedTile(this, bytes);
    }

    @Override
    public void finishAdmission(int cacheBytes, int tileBytes) {
      finishTileAdmission(this, cacheBytes, tileBytes);
    }
  }

  static native TileReservation createTileReservation();

  static native boolean tryReserveGpuTileBytes(int bytes);

  static native void releaseGpuTileBytes(int bytes);

  static native void changeStagedTileBytes(long delta);

  public static native void trimRasterCaches(int surface);

  static native void stageReservedGpuTile(int bytes);

  private static native int stagedTileCacheLimit(TileReservation reservation, int bytes);

  private static native void restageCachedTile(TileReservation reservation, int bytes);

  private static native void finishTileAdmission(TileReservation reservation, int cacheBytes, int tileBytes);

  // Neither the lookup key nor the native handle keeps the decoded pixels alive.
  private static final WeakHashMap<Bitmap, DecodedBitmap> decodedBitmaps = new WeakHashMap<>();

  private static synchronized DecodedBitmap entryFor(Bitmap bitmap) {
    DecodedBitmap entry = decodedBitmaps.get(bitmap);
    if (entry == null) {
      entry = createDecodedBitmap();
      decodedBitmaps.put(bitmap, entry);
    }
    return entry;
  }

  private static native DecodedBitmap createDecodedBitmap();

  private static native boolean reuse(
      int surface, int tag, long request, String uri, @Nullable DecodedBitmap entry);

  private static native void changeImageConversionBytes(long delta);

  private static native void complete(
      int surfaceId,
      int tag,
      long request,
      String uri,
      @Nullable Bitmap bitmap,
      @Nullable DecodedBitmap entry);

  @DoNotStrip
  private void invalidate(int surface) {
    SkiaPortalRegistration.invalidatePortals(surface);
    invalidateRoot.run();
  }

  @DoNotStrip
  private Runnable load(
      int surfaceId, int tag, long request, ReadableNativeArray sources, int width, int height) {
    try {
      ImageRequest imageRequest = ReactImageRequests.forScene(context, sources, width, height);
      if (imageRequest == null) throw new IllegalArgumentException("No image source");
      String uri = imageRequest.getSourceUri().toString();
      DataSource<CloseableReference<CloseableImage>> data =
          Fresco.getImagePipeline().fetchDecodedImage(imageRequest, this);
      data.subscribe(
          new BaseBitmapDataSubscriber() {
            @Override
            protected void onNewResultImpl(@Nullable Bitmap bitmap) {
              if (bitmap == null) {
                complete(surfaceId, tag, request, uri, null, null);
                return;
              }
              DecodedBitmap entry = entryFor(bitmap);
              synchronized (entry) {
                DecodedBitmap cached = entry.generation == bitmap.getGenerationId() ? entry : null;
                if (reuse(surfaceId, tag, request, uri, cached)) return;
                Bitmap copy = null;
                long conversionBytes = 0;
                Trace.beginSection("Fabric Skia copy decoded bitmap");
                try {
                  Bitmap pixels = bitmap;
                  Bitmap.Config config = bitmap.getConfig();
                  if (config != Bitmap.Config.ARGB_8888 && config != Bitmap.Config.RGB_565) {
                    // Charge the copy before allocation, then reconcile its actual row storage.
                    conversionBytes = (long) bitmap.getWidth() * bitmap.getHeight() * 4;
                    changeImageConversionBytes(conversionBytes);
                    copy = bitmap.copy(Bitmap.Config.ARGB_8888, false);
                    long actual = copy == null ? 0 : (copy.getAllocationByteCount() & 0xffffffffL);
                    if (actual != conversionBytes) {
                      changeImageConversionBytes(actual - conversionBytes);
                      conversionBytes = actual;
                    }
                    pixels = copy;
                  }
                  complete(surfaceId, tag, request, uri, pixels, entry);
                  // Unlocking software pixels through the NDK can advance the bitmap generation.
                  entry.generation = bitmap.getGenerationId();
                } finally {
                  if (copy != null) copy.recycle();
                  if (conversionBytes != 0) changeImageConversionBytes(-conversionBytes);
                  Trace.endSection();
                }
              }
            }

            @Override
            protected void onFailureImpl(DataSource<CloseableReference<CloseableImage>> source) {
              complete(surfaceId, tag, request, "", null, null);
            }
          },
          CallerThreadExecutor.getInstance());
      return data::close;
    } catch (RuntimeException error) {
      complete(surfaceId, tag, request, "", null, null);
      return () -> {};
    }
  }

  public static native int[] geometry(int id, float density);

  static native void semantics(int surface, int host, SkiaAccessibility collector);

  static native boolean semanticAction(int surface, int tag, int action);

  @DoNotStrip
  static final class HitFrame {
    @DoNotStrip private final HybridData mHybridData;

    @DoNotStrip
    private HitFrame(HybridData data) {
      mHybridData = data;
    }
  }

  @DoNotStrip
  static final class RenderFrame {
    @DoNotStrip private final HybridData mHybridData;

    @DoNotStrip
    private RenderFrame(HybridData data) {
      mHybridData = data;
    }
  }

  static native int[] captureFrame(
      int surface, int host, float density, HitFrame[] hit, RenderFrame[] render);

  // Matches skia::FrameStatus; Current does not mean GPU-presented.
  static native void acknowledgeNativeMount(int surface, long ticket);

  static native int frameStatus(int surface, int host, @Nullable RenderFrame frame);

  static native boolean sameFrameScene(@Nullable RenderFrame first, @Nullable RenderFrame second);

  static native boolean prepareFrameImages(int surface, int tag, int revision, RenderFrame frame);

  static native boolean rasterHardwareFrame(
      int surface, int tag, int revision, Object buffer, float scale, int left, int top,
      RenderFrame frame);

  static native boolean rasterFrame(
      int surface,
      int tag,
      int revision,
      Bitmap bitmap,
      float scale,
      int left,
      int top,
      @Nullable RenderFrame frame);

  static native long openCpuTileWatch();

  static native int enrollCpuTileWatches(Object[] bitmaps, long[] tokens, int count);

  static native void discardCpuTileWatch(long token);

  static native long watchGpuTiles(Object[] buffers);

  static native void setGpuTileCacheOwner(long token, @Nullable TileReservation owner, int surface, int bytes);

  static native void retireGpuTile(long token, int surface, int bytes);

  static native long cpuTileRetryRoom(int surface, long room, int prepared, int needed, boolean collect);

  static native long inFlightTileBytes(int surface, long room, int needed);

  static native boolean gpuFrames(
      long raster, int surface, int host, float density, Object[] buffers, int[] geometry,
      RenderFrame frame);

  static native boolean gpuFrame(
      long raster,
      Object buffer,
      int surface,
      int tag,
      int revision,
      int width,
      int height,
      float scale,
      int left,
      int top,
      @Nullable RenderFrame frame);

  static native int[] frame(int surface, int host, float density, HitFrame[] recorded);

  public static native boolean portal(int surface, int tag, boolean redirected);

  static native boolean rasterNode(
      int surface, int tag, int revision, Bitmap bitmap, float scale, int left, int top);

  static native boolean isCurrentRasterRevision(int surface, int tag, int revision);

  public static native boolean hasVirtualNode(int surface, int tag);

  static native boolean animated(int surface, int tag, float alpha, @Nullable float[] matrix);

  // Values from skia::TouchResult.
  public static final int IGNORED = 0;
  public static final int SCROLLED = 2;
  static final int EMBEDDED_SCROLL_CANDIDATE = 3;

  static native int[] gesturePath(
      int surface, int host, float x, float y, float density, @Nullable HitFrame frame);

  static native int[] embeddedTouchTarget(
      int surface, int host, float x, float y, float density, HitFrame frame);

  static native boolean sameTouchTarget(
      int surface, int host, float x, float y, float density, HitFrame first, HitFrame second);

  static native int touchInFrame(
      int surfaceId,
      int host,
      int phase,
      float x,
      float y,
      float screenX,
      float screenY,
      double time,
      @Nullable HitFrame frame);

  public static int touch(
      int surfaceId,
      int host,
      int phase,
      float x,
      float y,
      float screenX,
      float screenY,
      double time) {
    return touchInFrame(surfaceId, host, phase, x, y, screenX, screenY, time, null);
  }
}
