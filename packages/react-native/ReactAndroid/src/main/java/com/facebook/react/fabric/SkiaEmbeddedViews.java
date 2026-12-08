/**
 * This source code is licensed under the MIT license found in the LICENSE file in the root
 * directory of this source tree.
 */
package com.facebook.react.fabric;

import android.graphics.Canvas;
import android.graphics.Rect;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewParent;
import com.facebook.react.fabric.mounting.SurfaceMountingManager;
import com.facebook.react.views.view.ReactViewGroup;

/** Resolves, positions and draws native children owned by one Fabric composition host. */
final class SkiaEmbeddedViews {
  private final ViewGroup root;
  private final SurfaceMountingManager mountingManager;
  private final SkiaFrame.ChildDrawer childDrawer;
  private final Rect clip = new Rect();
  private boolean drewChildDirectly;

  SkiaEmbeddedViews(
      ViewGroup root, SurfaceMountingManager mountingManager, SkiaFrame.ChildDrawer childDrawer) {
    this.root = root;
    this.mountingManager = mountingManager;
    this.childDrawer = childDrawer;
  }

  void beginFrame() {
    drewChildDirectly = false;
  }

  View find(int tag) {
    View view = mountingManager.getViewForSkia(tag);
    if (view == null || view.getId() != tag) {
      return null;
    }
    // A pager can reparent a mounted view. Only its current host may draw or move it.
    for (ViewParent parent = view.getParent(); parent != null; parent = parent.getParent()) {
      if (parent == root) {
        return view;
      }
      if (SkiaPortalRegistration.isPortal(parent)) return null;
    }
    return null;
  }

  void updateGeometry(int[] entries, int start) {
    for (int offset = start; offset < entries.length - 1; ) {
      int i = offset;
      int shapeCount = entries[i + 7];
      offset += 8 + shapeCount * SkiaEmbeddedClip.SHAPE_WORDS;
      View view = find(entries[i]);
      if (view == null) continue;
      SkiaEmbeddedClip.update(view, entries, i + 8, shapeCount);
      view.offsetLeftAndRight(entries[i + 1] - view.getLeft());
      view.offsetTopAndBottom(entries[i + 2] - view.getTop());
      if (entries[i + 3] < 0) {
        if (view.getClipBounds(clip)) view.setClipBounds(null);
      } else {
        clip.set(entries[i + 3], entries[i + 4], entries[i + 5], entries[i + 6]);
        view.setClipBounds(clip);
      }
    }
  }

  void draw(Canvas canvas, View child) {
    ViewParent parent = child.getParent();
    if (childDrawer == null
        || (parent != root && !(parent instanceof ReactViewGroup))
        || !canvas.isHardwareAccelerated()
        || !child.getMatrix().isIdentity()
        || child.getAlpha() != 1f
        || child.getZ() != 0f
        || child.getAnimation() != null) {
      drewChildDirectly = true;
      child.draw(canvas);
      return;
    }
    // The scene positioned the canvas. drawChild adds the child's origin in its real parent.
    canvas.translate(-child.getLeft(), -child.getTop());
    long time = root.getDrawingTime();
    if (parent == root) {
      childDrawer.drawSkiaChild(canvas, child, time);
    } else {
      ((ReactViewGroup) parent).drawSkiaChild(canvas, child, time);
    }
  }

  void invalidateDirectDrawing() {
    // A directly recorded child has no display list in the host's drawing commands.
    if (drewChildDirectly) root.invalidate();
  }
}
