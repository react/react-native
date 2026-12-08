/**
 * This source code is licensed under the MIT license found in the LICENSE file in the root
 * directory of this source tree.
 */
package com.facebook.react.fabric;

import android.content.Context;
import android.graphics.Rect;
import android.graphics.RectF;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.accessibility.AccessibilityEvent;
import android.view.accessibility.AccessibilityManager;
import android.view.accessibility.AccessibilityNodeInfo;
import android.view.accessibility.AccessibilityNodeProvider;
import androidx.annotation.Nullable;
import androidx.core.view.accessibility.AccessibilityNodeInfoCompat;
import com.facebook.proguard.annotations.DoNotStrip;
import com.facebook.react.uimanager.ReactAccessibilityDelegate;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.Map;

/** Exposes visible scene content alongside the host's native accessibility children. */
@DoNotStrip
final class SkiaAccessibility extends AccessibilityNodeProvider {
  private static final int NONE = Integer.MIN_VALUE;
  // Shared with skia::SemanticFlag.
  private static final int TEXT = 1,
      CLICK = 2,
      DISABLED = 4,
      SELECTED = 8,
      CHECKABLE = 16,
      CHECKED = 32,
      FORWARD = 64,
      BACKWARD = 128,
      NON_FOCUSABLE_TEXT = 256,
      NATIVE_CHILD = 512;
  private final ViewGroup view;
  private final int surface, host;
  private final float density;
  private final AccessibilityManager manager;
  private final Map<Integer, Node> nodes = new LinkedHashMap<>();
  private final Map<Integer, ArrayList<Integer>> childrenByParent = new LinkedHashMap<>();
  private final Rect viewport = new Rect();
  private final int[] screen = new int[2];
  private boolean dirty = true;
  private boolean pending;
  boolean initializingHost;
  private int focused = NONE;
  private int hovered = NONE;

  private static final class Node {
    final Rect bounds, parentBounds;
    final String label, role;
    final int flags, nativeParent;

    Node(Rect bounds, Rect parentBounds, String label, String role, int flags, int nativeParent) {
      this.bounds = bounds;
      this.parentBounds = parentBounds;
      this.label = label;
      this.role = role;
      this.flags = flags;
      this.nativeParent = nativeParent;
    }

    boolean has(int flag) {
      return (flags & flag) != 0;
    }
  }

  SkiaAccessibility(ViewGroup view, int surface, int host) {
    this.view = view;
    this.surface = surface;
    this.host = host;
    density = view.getResources().getDisplayMetrics().density;
    manager =
        (AccessibilityManager) view.getContext().getSystemService(Context.ACCESSIBILITY_SERVICE);
  }

  @DoNotStrip
  private void add(
      int tag,
      float left,
      float top,
      float right,
      float bottom,
      String label,
      String role,
      int flags,
      int nativeParent,
      float parentLeft,
      float parentTop,
      float parentRight,
      float parentBottom) {
    if (flags == NATIVE_CHILD) {
      childrenByParent.computeIfAbsent(nativeParent, key -> new ArrayList<>()).add(tag);
      return;
    }
    Rect bounds =
        new Rect(
            (int) Math.floor(left * density),
            (int) Math.floor(top * density),
            (int) Math.ceil(right * density),
            (int) Math.ceil(bottom * density));
    if (bounds.intersect(viewport)) {
      Rect parentBounds =
          nativeParent == host
              ? bounds
              : new Rect(
                  (int) Math.floor(parentLeft * density), (int) Math.floor(parentTop * density),
                  (int) Math.ceil(parentRight * density), (int) Math.ceil(parentBottom * density));
      nodes.put(tag, new Node(bounds, parentBounds, label, role, flags, nativeParent));
      childrenByParent.computeIfAbsent(nativeParent, key -> new ArrayList<>()).add(tag);
    }
  }

  private void refresh() {
    if (!dirty) return;
    dirty = false;
    nodes.clear();
    childrenByParent.clear();
    if (view.getLocalVisibleRect(viewport)) SkiaRaster.semantics(surface, host, this);
    if (focused != NONE && !nodes.containsKey(focused)) {
      send(focused, AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUS_CLEARED);
      focused = NONE;
    }
    if (!nodes.containsKey(hovered)) hovered = NONE;
  }

  private final Runnable notifyChange = this::notifyContentChanged;

  private void notifyContentChanged() {
    pending = false;
    if (!manager.isEnabled() || !view.isAttachedToWindow()) return;
    view.sendAccessibilityEvent(AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED);
  }

  void sceneChanged() {
    dirty = true;
    if (!pending && manager.isEnabled() && view.isAttachedToWindow()) {
      pending = view.postDelayed(notifyChange, 100);
    }
  }

  void release() {
    view.removeCallbacks(notifyChange);
    pending = false;
    nodes.clear();
    childrenByParent.clear();
    focused = hovered = NONE;
  }

  @Override
  public @Nullable AccessibilityNodeInfo createAccessibilityNodeInfo(int id) {
    refresh();
    if (id == HOST_VIEW_ID) {
      AccessibilityNodeInfo info = AccessibilityNodeInfo.obtain(view);
      // Let Android add embedded native children using its visibility and traversal rules.
      initializingHost = true;
      try {
        view.onInitializeAccessibilityNodeInfo(info);
        addChildren(view, info);
      } finally {
        initializingHost = false;
      }
      return info;
    }
    Node node = nodes.get(id);
    if (node == null) return null;
    View parent = node.nativeParent == host ? view : view.findViewById(node.nativeParent);
    if (parent == null) return null;
    Rect boundsInParent = node.parentBounds;
    if (parent != view && parent instanceof ViewGroup && ((ViewGroup) parent).getChildCount() > 0) {
      // Ask a real child which ancestor this service sees as its accessible parent.
      View child = ((ViewGroup) parent).getChildAt(0);
      if (child.getParentForAccessibility() instanceof View) {
        View exposed = (View) child.getParentForAccessibility();
        if (exposed != parent) {
          RectF mapped = new RectF(boundsInParent);
          while (parent != exposed && parent.getParent() instanceof View) {
            View ancestor = (View) parent.getParent();
            parent.getMatrix().mapRect(mapped);
            mapped.offset(
                parent.getLeft() - ancestor.getScrollX(), parent.getTop() - ancestor.getScrollY());
            parent = ancestor;
          }
          if (parent != exposed) return null;
          boundsInParent = new Rect();
          mapped.roundOut(boundsInParent);
        }
      }
    }
    AccessibilityNodeInfo info = AccessibilityNodeInfo.obtain();
    info.setSource(view, id);
    info.setParent(parent);
    info.setPackageName(view.getContext().getPackageName());
    info.setClassName(node.has(TEXT) ? "android.widget.TextView" : "android.view.ViewGroup");
    if (!node.role.isEmpty()) {
      for (ReactAccessibilityDelegate.AccessibilityRole role :
          ReactAccessibilityDelegate.AccessibilityRole.values()) {
        if (role.name().equalsIgnoreCase(node.role)) {
          ReactAccessibilityDelegate.setRole(
              AccessibilityNodeInfoCompat.wrap(info), role, view.getContext());
          break;
        }
      }
    }
    if (node.has(TEXT)) info.setText(node.label);
    else if (!node.label.isEmpty()) info.setContentDescription(node.label);
    info.setBoundsInParent(boundsInParent);
    Rect absolute = new Rect(node.bounds);
    view.getLocationOnScreen(screen);
    absolute.offset(screen[0], screen[1]);
    info.setBoundsInScreen(absolute);
    info.setVisibleToUser(view.isShown());
    info.setEnabled(!node.has(DISABLED));
    info.setFocusable(!node.has(NON_FOCUSABLE_TEXT));
    info.setSelected(node.has(SELECTED));
    info.setCheckable(node.has(CHECKABLE));
    info.setChecked(node.has(CHECKED));
    info.setClickable(node.has(CLICK));
    if (node.has(CLICK) && !node.has(DISABLED)) info.addAction(AccessibilityNodeInfo.ACTION_CLICK);
    info.setScrollable(node.has(FORWARD | BACKWARD));
    if (node.has(FORWARD)) info.addAction(AccessibilityNodeInfo.ACTION_SCROLL_FORWARD);
    if (node.has(BACKWARD)) info.addAction(AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD);
    info.setAccessibilityFocused(focused == id);
    info.addAction(
        focused == id
            ? AccessibilityNodeInfo.ACTION_CLEAR_ACCESSIBILITY_FOCUS
            : AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS);
    return info;
  }

  @Override
  public @Nullable AccessibilityNodeInfo findFocus(int focus) {
    refresh();
    return focus == AccessibilityNodeInfo.FOCUS_ACCESSIBILITY && focused != NONE
        ? createAccessibilityNodeInfo(focused)
        : null;
  }

  @Override
  public boolean performAction(int id, int action, Bundle arguments) {
    if (id == HOST_VIEW_ID) return view.performAccessibilityAction(action, arguments);
    refresh();
    Node node = nodes.get(id);
    if (node == null) return false;
    switch (action) {
      case AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS:
        if (focused == id) return false;
        if (focused != NONE)
          send(focused, AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUS_CLEARED);
        focused = id;
        send(id, AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUSED);
        view.invalidate();
        return true;
      case AccessibilityNodeInfo.ACTION_CLEAR_ACCESSIBILITY_FOCUS:
        if (focused != id) return false;
        focused = NONE;
        send(id, AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUS_CLEARED);
        view.invalidate();
        return true;
      case AccessibilityNodeInfo.ACTION_CLICK:
        if (!node.has(CLICK) || !SkiaRaster.semanticAction(surface, id, CLICK)) return false;
        send(id, AccessibilityEvent.TYPE_VIEW_CLICKED);
        return true;
      case AccessibilityNodeInfo.ACTION_SCROLL_FORWARD:
      case AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD:
        int direction = action == AccessibilityNodeInfo.ACTION_SCROLL_FORWARD ? FORWARD : BACKWARD;
        return node.has(direction) && SkiaRaster.semanticAction(surface, id, direction);
      default:
        return false;
    }
  }

  boolean hover(MotionEvent e) {
    if (!manager.isTouchExplorationEnabled()) return false;
    int next = NONE;
    switch (e.getActionMasked()) {
      case MotionEvent.ACTION_HOVER_ENTER:
      case MotionEvent.ACTION_HOVER_MOVE:
        refresh();
        for (Map.Entry<Integer, Node> entry : nodes.entrySet()) {
          if (entry.getValue().bounds.contains((int) e.getX(), (int) e.getY()))
            next = entry.getKey();
        }
        break;
      case MotionEvent.ACTION_HOVER_EXIT:
        break;
      default:
        return false;
    }
    int previous = hovered;
    hovered = next;
    if (next != previous) {
      if (next != NONE) send(next, AccessibilityEvent.TYPE_VIEW_HOVER_ENTER);
      if (previous != NONE) send(previous, AccessibilityEvent.TYPE_VIEW_HOVER_EXIT);
    }
    return next != NONE || previous != NONE;
  }

  void addChildren(ViewGroup group, AccessibilityNodeInfo info) {
    refresh();
    ArrayList<Integer> children = childrenByParent.get(group.getId());
    if (children == null) return;
    ArrayList<View> nativeChildren = new ArrayList<>();
    group.addChildrenForAccessibility(nativeChildren);
    Map<Integer, View> direct = new LinkedHashMap<>();
    Map<Integer, View> descendants = new LinkedHashMap<>();
    for (View child : nativeChildren) {
      direct.put(child.getId(), child);
      for (View item = child;
          item != group && item != null;
          item = item.getParent() instanceof View ? (View) item.getParent() : null) {
        descendants.putIfAbsent(item.getId(), child);
      }
    }
    Map<View, ArrayList<Integer>> before = new LinkedHashMap<>();
    ArrayList<Integer> pending = new ArrayList<>();
    mergeChildren(children, direct, descendants, before, pending);
    if (!before.isEmpty()) {
      for (View child : nativeChildren) {
        if (!info.removeChild(child)) continue;
        ArrayList<Integer> preceding = before.get(child);
        if (preceding != null) for (int tag : preceding) info.addChild(view, tag);
        info.addChild(child);
      }
    }
    for (int tag : pending) info.addChild(view, tag);
  }

  private void mergeChildren(
      ArrayList<Integer> children,
      Map<Integer, View> direct,
      Map<Integer, View> descendants,
      Map<View, ArrayList<Integer>> before,
      ArrayList<Integer> pending) {
    for (int tag : children) {
      if (nodes.containsKey(tag)) {
        pending.add(tag);
        continue;
      }
      View anchor = direct.get(tag);
      if (anchor == null) {
        ArrayList<Integer> nested = childrenByParent.get(tag);
        if (nested != null) {
          // Android skipped this geometry host. Splice its children into the exposed parent.
          mergeChildren(nested, direct, descendants, before, pending);
          continue;
        }
        anchor = descendants.get(tag);
      }
      if (anchor != null && !pending.isEmpty()) {
        before.computeIfAbsent(anchor, key -> new ArrayList<>()).addAll(pending);
        pending.clear();
      }
    }
  }

  boolean sendEventForTag(int tag, int type) {
    // A JS request can arrive between a mount and the host's next draw.
    dirty = true;
    refresh();
    if (!nodes.containsKey(tag)) return false;
    if (type == AccessibilityEvent.TYPE_VIEW_FOCUSED && manager.isTouchExplorationEnabled()) {
      performAction(tag, AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS, null);
    }
    send(tag, type);
    return true;
  }

  private void send(int id, int type) {
    if (view.getParent() == null || !manager.isEnabled()) return;
    AccessibilityEvent event = AccessibilityEvent.obtain(type);
    event.setPackageName(view.getContext().getPackageName());
    event.setClassName(View.class.getName());
    event.setSource(view, id);
    Node node = nodes.get(id);
    if (node != null) event.setContentDescription(node.label);
    view.getParent().requestSendAccessibilityEvent(view, event);
  }
}
