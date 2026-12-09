/**
 * This source code is licensed under the MIT license found in the LICENSE file in the root
 * directory of this source tree.
 */
package com.facebook.react.fabric;

import android.graphics.Matrix;
import android.view.MotionEvent;
import com.facebook.react.common.annotations.FrameworkAPI;
import java.util.List;

/** A Fabric touch target expressed in the pixel coordinate system of its drawing host. */
@FrameworkAPI
public final class SkiaGestureTarget {
  public final int tag;
  public final int width;
  public final int height;
  public final Matrix hostToLocal;

  SkiaGestureTarget(int[] path, int offset) {
    tag = path[offset];
    width = path[offset + 1];
    height = path[offset + 2];
    float[] values = new float[9];
    for (int i = 0; i < values.length; i++) {
      values[i] = Float.intBitsToFloat(path[offset + 3 + i]);
    }
    hostToLocal = new Matrix();
    hostToLocal.setValues(values);
  }

  @FrameworkAPI
  public interface Receiver {
    boolean onSkiaTouch(MotionEvent event, List<SkiaGestureTarget> path);
  }
}
