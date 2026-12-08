/**
 * This source code is licensed under the MIT license found in the LICENSE file in the root
 * directory of this source tree.
 */
package com.facebook.react.fabric;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Color;
import android.graphics.ImageDecoder;
import android.os.Build;
import android.os.Parcel;
import android.system.Os;
import android.system.OsConstants;
import androidx.annotation.RequiresApi;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;

/** Mutable CPU raster target backed by shareable pages, including on pre-ImageDecoder devices. */
final class SkiaCpuBitmap {
  private static final long PAGE_SIZE = Os.sysconf(OsConstants._SC_PAGESIZE);
  // Small bitmaps are inlined by Parcel. Pad the source so the parcel carries an fd.
  private static final int MIN_PARCEL_BYTES = 128 * 1024;

  private static int backingRows(int width, int height) {
    long stride = 4L * width;
    return Build.VERSION.SDK_INT >= 28
        ? height
        : Math.max(height, (int) ((MIN_PARCEL_BYTES + stride - 1) / stride));
  }

  static long retainedBytes(int width, int height, long allocated) {
    long capacity = Math.max(allocated, 4L * width * backingRows(width, height));
    long mapping = ((capacity + PAGE_SIZE - 1) / PAGE_SIZE) * PAGE_SIZE;
    // Legacy Picture recording makes a separate copy of the visible pixels.
    return mapping + (Build.VERSION.SDK_INT <= 26 ? 4L * width * height : 0);
  }

  static long peakBytes(int width, int height) {
    long retained = retainedBytes(width, height, 0);
    if (Build.VERSION.SDK_INT >= 28) return retained;
    long temporary = 4L * width * backingRows(width, height);
    long mapping = ((temporary + PAGE_SIZE - 1) / PAGE_SIZE) * PAGE_SIZE;
    return Math.max(retained, temporary + mapping);
  }

  static Bitmap create(int width, int height) {
    try {
      return Build.VERSION.SDK_INT >= 28
          ? SharedDecoder.create(width, height)
          : createParceled(width, height);
    } catch (IllegalArgumentException | OutOfMemoryError unavailable) {
      // BitmapFactory can reject inBitmap reuse. Let the frame keep its previous
      // pixels and retry, just as it would for an unavailable shared decoder.
      return null;
    }
  }

  private static Bitmap createParceled(int width, int height) {
    int rows = backingRows(width, height);
    Parcel parcel = Parcel.obtain();
    Bitmap bitmap;
    try {
      Bitmap blank = Bitmap.createBitmap(width, rows, Bitmap.Config.ARGB_8888);
      try {
        blank.writeToParcel(parcel, 0);
        if (!parcel.hasFileDescriptors()) return null;
        parcel.setDataPosition(0);
        bitmap = Bitmap.CREATOR.createFromParcel(parcel);
      } finally {
        blank.recycle();
      }
    } finally {
      parcel.recycle();
    }
    if (rows == height) return bitmap;
    boolean ready = false;
    try {
      if (Build.VERSION.SDK_INT >= 26) {
        bitmap.reconfigure(width, height, Bitmap.Config.ARGB_8888);
      } else if (!resizeWithDecoder(bitmap, width, height)) {
        return null;
      }
      bitmap.setHasAlpha(true);
      bitmap.setPremultiplied(true);
      bitmap.eraseColor(Color.TRANSPARENT);
      ready =
          bitmap.getConfig() == Bitmap.Config.ARGB_8888
              && bitmap.getWidth() == width
              && bitmap.getHeight() == height;
      return ready ? bitmap : null;
    } finally {
      if (!ready) bitmap.recycle();
    }
  }

  // On API 24–25 the decoder can resize the parceled allocation in place. An RLE8
  // bitmap needs only one encoded pixel and an end marker for any target size.
  private static boolean resizeWithDecoder(Bitmap bitmap, int width, int height) {
    ByteBuffer bmp = ByteBuffer.allocate(66).order(ByteOrder.LITTLE_ENDIAN);
    bmp.put((byte) 'B').put((byte) 'M').putInt(66).putInt(0).putInt(62);
    bmp.putInt(40).putInt(width).putInt(height).putShort((short) 1).putShort((short) 8);
    bmp.putInt(1).putInt(4);
    bmp.position(46);
    bmp.putInt(2);
    bmp.position(54);
    bmp.putInt(0).putInt(0x0000ff00);
    bmp.put((byte) 1).put((byte) 1).put((byte) 0).put((byte) 1);
    BitmapFactory.Options options = new BitmapFactory.Options();
    options.inBitmap = bitmap;
    options.inMutable = true;
    options.inPreferredConfig = Bitmap.Config.ARGB_8888;
    Bitmap decoded = BitmapFactory.decodeByteArray(bmp.array(), 0, bmp.capacity(), options);
    if (decoded == bitmap) return true;
    if (decoded != null) decoded.recycle();
    return false;
  }

  @RequiresApi(28)
  private static final class SharedDecoder {
    private static ImageDecoder.Source seed;

    private static synchronized ImageDecoder.Source transparentPixel() {
      if (seed == null) {
        ByteArrayOutputStream png = new ByteArrayOutputStream();
        Bitmap pixel = Bitmap.createBitmap(1, 1, Bitmap.Config.ARGB_8888);
        try {
          if (!pixel.compress(Bitmap.CompressFormat.PNG, 100, png)) return null;
        } finally {
          pixel.recycle();
        }
        seed = ImageDecoder.createSource(ByteBuffer.wrap(png.toByteArray()).asReadOnlyBuffer());
      }
      return seed;
    }

    static Bitmap create(int width, int height) {
      ImageDecoder.Source pixel = transparentPixel();
      if (pixel == null) return null;
      try {
        return ImageDecoder.decodeBitmap(
            pixel,
            (decoder, info, source) -> {
              decoder.setAllocator(ImageDecoder.ALLOCATOR_SHARED_MEMORY);
              decoder.setMutableRequired(true);
              decoder.setTargetSize(width, height);
            });
      } catch (IOException unavailable) {
        return null;
      }
    }
  }
}
