/**
 * This source code is licensed under the MIT license found in the LICENSE file in the root
 * directory of this source tree.
 */
package com.facebook.react.fabric;

import android.content.Context;
import android.view.View;
import android.view.ViewParent;
import android.view.accessibility.AccessibilityManager;
import android.view.accessibility.AccessibilityNodeProvider;
import java.util.Map;
import java.util.WeakHashMap;

/** Routes surface updates to portal hosts without retaining their views. */
final class SkiaPortalRegistration {
  private static final WeakHashMap<View, SkiaPortalRegistration> portals = new WeakHashMap<>();
  private final int surface;

  SkiaPortalRegistration(View host, int surface) {
    this.surface = surface;
    synchronized (portals) {
      portals.put(host, this);
    }
  }

  void remove(View host) {
    synchronized (portals) {
      portals.remove(host, this);
    }
  }

  static boolean isPortal(ViewParent parent) {
    synchronized (portals) {
      return portals.containsKey(parent);
    }
  }

  static void sendAccessibilityEvent(View root, int surface, int tag, int type) {
    if (root == null || !root.isAttachedToWindow()) return;
    AccessibilityManager manager =
        (AccessibilityManager) root.getContext().getSystemService(Context.ACCESSIBILITY_SERVICE);
    if (!manager.isEnabled()) return;
    if (sendVirtualEvent(root, tag, type)) return;
    // A native pager or modal can own the provider for its visible virtual descendants.
    synchronized (portals) {
      for (Map.Entry<View, SkiaPortalRegistration> entry : portals.entrySet()) {
        View host = entry.getKey();
        if (entry.getValue().surface == surface
            && host != null
            && host.isShown()
            && sendVirtualEvent(host, tag, type)) return;
      }
    }
  }

  private static boolean sendVirtualEvent(View host, int tag, int type) {
    AccessibilityNodeProvider provider = host.getAccessibilityNodeProvider();
    return provider instanceof SkiaAccessibility
        && ((SkiaAccessibility) provider).sendEventForTag(tag, type);
  }

  static void invalidatePortals(int surface) {
    synchronized (portals) {
      for (Map.Entry<View, SkiaPortalRegistration> entry : portals.entrySet()) {
        View view = entry.getKey();
        if (view != null && entry.getValue().surface == surface) view.postInvalidateOnAnimation();
      }
    }
  }
}
