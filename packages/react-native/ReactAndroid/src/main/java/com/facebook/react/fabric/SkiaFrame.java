/**
 * This source code is licensed under the MIT license found in the LICENSE file in the root
 * directory of this source tree.
 */
package com.facebook.react.fabric;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Matrix;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RecordingCanvas;
import android.graphics.Rect;
import android.graphics.RectF;
import android.os.Build;
import android.os.Trace;
import android.util.LruCache;
import android.util.SparseIntArray;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewParent;
import android.view.accessibility.AccessibilityNodeProvider;
import com.facebook.react.R;
import com.facebook.react.bridge.ReadableArray;
import com.facebook.react.bridge.ReadableMap;
import com.facebook.react.bridge.UiThreadUtil;
import com.facebook.react.common.annotations.FrameworkAPI;
import com.facebook.react.fabric.SkiaTileCache.Tile;
import com.facebook.react.fabric.mounting.SurfaceMountingManager;
import com.facebook.react.uimanager.PixelUtil;
import com.facebook.react.uimanager.TouchTargetHelper;
import com.facebook.react.uimanager.TransformHelper;
import com.facebook.react.views.view.ReactViewGroup;
import java.lang.ref.WeakReference;
import java.util.ArrayList;

/** Composes Skia content and embedded views in Fabric paint order. */
@FrameworkAPI
public final class SkiaFrame {
  private static final int RASTER_WITH_PAINT_BOUNDS = 4;
  private static final int ELEVATED_OUTLINE = 8;
  private static final int ELLIPTICAL_CORNERS = 16;
  private ShadowCache shadows;

  // RenderNode records an outline without adding a View to the hierarchy. Android
  // projects its ambient and spot shadows with the window's actual light source.
  @android.annotation.TargetApi(29)
  private static final class ShadowCache {
    final LruCache<Integer, android.graphics.RenderNode> nodes = new LruCache<>(128);
    final android.graphics.Outline outline = new android.graphics.Outline();
    final Path path = new Path();
    final float[] corners = new float[8];

    void draw(Canvas canvas, int[] entries, int i, float density, float alpha) {
      int width = Math.round(number(entries, i + 5) * density);
      int height = Math.round(number(entries, i + 6) * density);
      if (width <= 0 || height <= 0) return;
      int tag = entries[i + 1];
      android.graphics.RenderNode node = nodes.get(tag);
      if (node == null) {
        node = new android.graphics.RenderNode("Fabric shadow");
        nodes.put(tag, node);
      }
      node.setPosition(0, 0, width, height);
      if (!node.hasDisplayList()) {
        node.beginRecording();
        node.endRecording();
      }
      readCorners(entries, i, corners, density);
      if ((entries[i + 2] & ELLIPTICAL_CORNERS) == 0 && corners[0] == corners[2] && corners[0] == corners[4] && corners[0] == corners[6]) {
        outline.setRoundRect(0, 0, width, height, corners[0]);
      } else {
        path.rewind();
        path.addRoundRect(0, 0, width, height, corners, Path.Direction.CW);
        outline.setConvexPath(path);
      }
      outline.setAlpha(alpha);
      node.setOutline(outline);
      node.setElevation(number(entries, i + HEADER) * density);
      int color = entries[i + HEADER + 1];
      node.setAmbientShadowColor(color);
      node.setSpotShadowColor(color);
      int save = canvas.save();
      canvas.scale(1 / density, 1 / density);
      canvas.enableZ();
      canvas.drawRenderNode(node);
      canvas.disableZ();
      canvas.restoreToCount(save);
    }
  }

  private static final int HEADER = 23;

  @FrameworkAPI
  public interface ChildDrawer {
    void drawSkiaChild(Canvas canvas, View child, long drawingTime);
  }

  final SkiaEmbeddedViews embeddedViews;
  private final ViewGroup root;
  private final int host;
  private final SurfaceMountingManager mountingManager;
  private final SkiaRaster.HitFrame[] recording = new SkiaRaster.HitFrame[1];
  private SkiaRaster.HitFrame drawnFrame;
  private final SkiaRaster.RenderFrame[] renderRecording = new SkiaRaster.RenderFrame[1];
  private SkiaRaster.RenderFrame sceneOwner;
  private int[] publishedEntries;
  private boolean checkedPublishedEntries;
  private boolean replayingPublishedTile;
  private final SkiaFrameInputGate inputGate = new SkiaFrameInputGate();
  private final Backend backend;
  private static final int FRAME_CURRENT = 3;

  enum PreparationResult {
    COMPLETE,
    NO_CAPTURE,
    TILE_FAILED,
    WAITING_FOR_IMAGE,
    WAITING_FOR_BUDGET,
    STALE_OR_RETIRED
  }

  private PreparationResult lastPreparation = PreparationResult.NO_CAPTURE;

  // Package-private seam: protocol tests need no loaded JNI or GPU context.
  interface Backend {
    int[] capture(
        int surface,
        int host,
        float density,
        SkiaRaster.HitFrame[] hit,
        SkiaRaster.RenderFrame[] render);

    boolean prepareFrameImages(int surface, int tag, int revision, SkiaRaster.RenderFrame frame);

    boolean current(int surface, int host, SkiaRaster.RenderFrame frame);

    boolean sameScene(SkiaRaster.RenderFrame first, SkiaRaster.RenderFrame second);

    default SkiaGpuRaster batchRaster(SurfaceMountingManager manager) {
      return null;
    }

    Bitmap gpu(
        SurfaceMountingManager manager,
        int surface,
        int tag,
        int revision,
        float density,
        Rect bounds,
        SkiaRaster.RenderFrame frame, TileWatches watches);

    boolean raster(
        int surface,
        int tag,
        int revision,
        Bitmap bitmap,
        float density,
        Rect bounds,
        SkiaRaster.RenderFrame frame);
  }

  private static final Backend NATIVE_BACKEND =
      new Backend() {
        public int[] capture(
            int surface,
            int host,
            float density,
            SkiaRaster.HitFrame[] hit,
            SkiaRaster.RenderFrame[] render) {
          return SkiaRaster.captureFrame(surface, host, density, hit, render);
        }

        public boolean prepareFrameImages(int surface, int tag, int revision, SkiaRaster.RenderFrame frame) {
          return SkiaRaster.prepareFrameImages(surface, tag, revision, frame);
        }

        public boolean current(int surface, int host, SkiaRaster.RenderFrame frame) {
          return frame != null && SkiaRaster.frameStatus(surface, host, frame) == FRAME_CURRENT;
        }

        public boolean sameScene(SkiaRaster.RenderFrame first, SkiaRaster.RenderFrame second) {
          return first != null && second != null && SkiaRaster.sameFrameScene(first, second);
        }

        @Override
        public SkiaGpuRaster batchRaster(SurfaceMountingManager manager) {
          return manager.getSkiaGpuRaster();
        }

        public Bitmap gpu(
            SurfaceMountingManager manager,
            int surface,
            int tag,
            int revision,
            float density,
            Rect bounds,
            SkiaRaster.RenderFrame frame, TileWatches watches) {
          SkiaGpuRaster gpu = manager.getSkiaGpuRaster();
          return gpu == null
              ? null
              : gpu.draw(manager.getContext(), surface, tag, revision, density, bounds, frame, watches);
        }

        public boolean raster(
            int surface,
            int tag,
            int revision,
            Bitmap bitmap,
            float density,
            Rect bounds,
            SkiaRaster.RenderFrame frame) {
          return SkiaRaster.rasterFrame(
              surface, tag, revision, bitmap, density, bounds.left, bounds.top, frame);
        }
      };
  private final SkiaFrameTimeline timeline;
  private final java.util.ArrayDeque<MotionEvent> pending = new java.util.ArrayDeque<>();
  private SkiaRaster.HitFrame pendingDownFrame;
  private final Runnable inputTimeout = () -> drainPending(true);
  private boolean ownsGesture;
  private boolean recognizerOwnsGesture;
  private SkiaGestureTarget.Receiver receiver;
  private java.util.List<SkiaGestureTarget> gesturePath;

  private void findGestureReceiver(MotionEvent event, SkiaRaster.HitFrame frame) {
    receiver = null;
    gesturePath = null;
    int[] records =
        SkiaRaster.gesturePath(
            surface, host, event.getX() / density, event.getY() / density, density, frame);
    java.util.ArrayList<SkiaGestureTarget> path = new java.util.ArrayList<>();
    for (int i = 0; i < records.length; i += 12) {
      SkiaGestureTarget target = new SkiaGestureTarget(records, i);
      path.add(target);
      View view = root.findViewById(target.tag);
      if (view instanceof SkiaGestureTarget.Receiver) {
        gesturePath = path;
        receiver = (SkiaGestureTarget.Receiver) view;
        break;
      }
    }
  }

  private void cancelRecognizer(MotionEvent event) {
    if (receiver == null) return;
    MotionEvent cancel = MotionEvent.obtain(event);
    cancel.setAction(MotionEvent.ACTION_CANCEL);
    try {
      receiver.onSkiaTouch(cancel, gesturePath);
    } finally {
      cancel.recycle();
      receiver = null;
      gesturePath = null;
    }
  }

  private final SkiaPortalRegistration portalRegistration;
  private final int surface;
  private final float density;
  private final Matrix matrix = new Matrix();
  private final float[] values = new float[9];
  private final Rect clip = new Rect();
  private final RectF destination = new RectF();
  private final Path path = new Path();
  private final float[] radii = new float[8];
  private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
  private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);

  private final SkiaTileCache tiles;

  public SkiaFrame(ViewGroup root, int surface, int host, SurfaceMountingManager mountingManager) {
    this(root, surface, host, mountingManager, null);
  }

  public SkiaFrame(
      ViewGroup root,
      int surface,
      int host,
      SurfaceMountingManager mountingManager,
      ChildDrawer childDrawer) {
    this(
        root, surface, host, mountingManager, childDrawer, NATIVE_BACKEND, SkiaTileCache.DEFAULT_BUDGET);
  }

  SkiaFrame(
      ViewGroup root,
      int surface,
      int host,
      SurfaceMountingManager mountingManager,
      ChildDrawer childDrawer,
      Backend backend,
      SkiaTileCache.Budget budget) {
    this.backend = backend;
    embeddedViews = new SkiaEmbeddedViews(root, mountingManager, childDrawer);
    capture = new SkiaEmbeddedTouchCapture(embeddedViews::find);
    this.mountingManager = mountingManager;
    this.root = root;
    this.surface = surface;
    tiles = new SkiaTileCache(surface, host, budget);
    timeline =
        Build.VERSION.SDK_INT >= 35
            ? new SkiaFrameTimeline(root, () -> drainPending(false), this::discardPending)
            : null;
    this.host = host;
    portalRegistration = host != surface ? new SkiaPortalRegistration(root, surface) : null;
    this.density = root.getResources().getDisplayMetrics().density;
    root.addOnAttachStateChangeListener(tiles);
    if (root.isAttachedToWindow()) tiles.onViewAttachedToWindow(root);
  }

  private SkiaAccessibility accessibility;

  public void onWindowHidden() {
    cancelAllocationRetry();
    boolean hadTiles = tiles.size() != 0;
    tiles.onLowMemory();
    // Re-record this host when its window becomes drawable again.
    if (hadTiles) root.invalidate();
  }

  public boolean belongsTo(SurfaceMountingManager manager) {
    return mountingManager == manager;
  }

  public boolean providesAccessibilityNodes() {
    return accessibility == null || !accessibility.initializingHost;
  }

  public android.view.accessibility.AccessibilityNodeProvider accessibilityProvider() {
    if (accessibility == null) accessibility = new SkiaAccessibility(root, surface, host);
    return accessibility;
  }

  public static void addAccessibilityChildren(
      ViewGroup group, android.view.accessibility.AccessibilityNodeInfo info) {
    for (ViewParent p = group.getParent(); p instanceof View; p = p.getParent()) {
      AccessibilityNodeProvider provider = ((View) p).getAccessibilityNodeProvider();
      if (provider instanceof SkiaAccessibility) {
        ((SkiaAccessibility) provider).addChildren(group, info);
        return;
      }
    }
  }

  public boolean hover(MotionEvent event) {
    if (accessibility == null) {
      android.view.accessibility.AccessibilityManager manager =
          (android.view.accessibility.AccessibilityManager)
              root.getContext().getSystemService(android.content.Context.ACCESSIBILITY_SERVICE);
      if (!manager.isTouchExplorationEnabled()) return false;
    }
    accessibilityProvider();
    return accessibility.hover(event);
  }

  private void discardPending() {
    capture.cancel();
    releaseLastInput();
    root.removeCallbacks(inputTimeout);
    while (!pending.isEmpty()) pending.removeFirst().recycle();
    pendingDownFrame = null;
  }

  public void removePortal() {
    inputGate.failed();
    // Retire the dialog's own dispatch state even for a queued DOWN it never forwarded.
    ModalTouchDispatcher modal = modalTouchOwner == null ? null : modalTouchOwner.get();
    if (modal != null && lastInputEvent != null) {
      modal.cancelActive(this);
      nativeStreamStarted = false;
    }
    cancelInterruptedInput();
    discardPending();
    tiles.clearStaged();
    root.removeOnAttachStateChangeListener(tiles);
    tiles.onViewDetachedFromWindow(root);
    cancelAllocationRetry();
    sceneOwner = null;
    publishedEntries = null;
    renderRecording[0] = null;
    shadows = null;
    if (timeline != null) timeline.dispose();
    drawnFrame = null;
    recording[0] = null;
    if (accessibility != null) {
      accessibility.release();
      accessibility = null;
    }
    if (portalRegistration != null) portalRegistration.remove(root);
  }

  public static void sendAccessibilityEvent(View root, int surface, int tag, int type) {
    SkiaPortalRegistration.sendAccessibilityEvent(root, surface, tag, type);
  }

  private int primaryPointerId = MotionEvent.INVALID_POINTER_ID;

  @FrameworkAPI
  public interface NativeTouchDispatcher {
    boolean dispatch(MotionEvent event);
  }

  private final SkiaEmbeddedTouchCapture capture;

  private boolean observingEmbedded;
  private boolean embeddedDisallowsIntercept;

  public void disallowEmbeddedIntercept(boolean disallow) {
    embeddedDisallowsIntercept = disallow;
  }

  // A modal dispatches into the portal before the window's JS touch dispatcher.
  // Only native fallback re-enters the same portal through Android's normal view tree.
  private boolean forwardingModalTouch;
  private boolean forwardingFailureCancel;
  private MotionEvent lastInputEvent;
  private boolean nativeStreamStarted;
  private WeakReference<ModalTouchDispatcher> modalTouchOwner;

  @FrameworkAPI
  public static final class ModalTouchDispatcher {
    private SkiaFrame active;
    private WeakReference<ViewGroup> dialogOwner;
    private MotionEvent lastDialogEvent;
    private boolean cancelling;

    private void releaseEvent() {
      if (lastDialogEvent != null) lastDialogEvent.recycle();
      lastDialogEvent = null;
    }

    private boolean cancelActive(SkiaFrame frame) {
      ViewGroup dialog = dialogOwner == null ? null : dialogOwner.get();
      if (active != frame
          || dialog == null
          || lastDialogEvent == null
          || frame.root.getParent() != dialog
          || portal(frame.root) != frame) return true;
      if (!frame.nativeStreamStarted) {
        releaseEvent();
        return true;
      }
      MotionEvent cancel = MotionEvent.obtain(lastDialogEvent);
      releaseEvent();
      cancel.setAction(MotionEvent.ACTION_CANCEL);
      boolean previousCancelling = cancelling;
      boolean previousForwarding = frame.forwardingFailureCancel;
      cancelling = true;
      frame.forwardingFailureCancel = true;
      try {
        // Re-enter the dialog, not just the portal: terminate its JS dispatchers
        // as well as the native child. No borrowed event closure survives dispatch.
        dialog.dispatchTouchEvent(cancel);
      } finally {
        frame.forwardingFailureCancel = previousForwarding;
        cancelling = previousCancelling;
        cancel.recycle();
      }
      // Keep active until the real terminal event so quarantine consumes the tail.
      return true;
    }

    private static SkiaFrame portal(View child) {
      if (!(child instanceof ReactViewGroup)) return null;
      return ((ReactViewGroup) child).getSkiaPortalFrame();
    }

    private static SkiaFrame target(ViewGroup dialog, MotionEvent event) {
      if (dialog.getChildCount() == 1) {
        View child = dialog.getChildAt(0);
        return child.getVisibility() == View.VISIBLE ? portal(child) : null;
      }
      for (int i = 0; i < dialog.getChildCount(); i++) {
        if (portal(dialog.getChildAt(i)) == null) continue;
        int[] nativeTag = new int[1];
        TouchTargetHelper.findTargetTagForTouch(event.getX(), event.getY(), dialog, nativeTag);
        View hit = dialog.findViewById(nativeTag[0]);
        while (hit != null && hit != dialog && hit.getParent() instanceof View) {
          if (hit.getParent() == dialog) return portal(hit);
          hit = (View) hit.getParent();
        }
        break;
      }
      return null;
    }

    public boolean dispatch(
        ViewGroup dialog, MotionEvent event, NativeTouchDispatcher nativeTouch) {
      if (cancelling && event.getActionMasked() == MotionEvent.ACTION_CANCEL)
        return nativeTouch.dispatch(event);
      int action = event.getActionMasked();
      if (action == MotionEvent.ACTION_DOWN) {
        releaseEvent();
        active = target(dialog, event);
      }
      SkiaFrame frame = active;
      if (frame == null) return nativeTouch.dispatch(event);
      releaseEvent();
      lastDialogEvent = MotionEvent.obtain(event);
      dialogOwner = new WeakReference<>(dialog);
      frame.modalTouchOwner = new WeakReference<>(this);
      MotionEvent local = event;
      try {
        View child = frame.root;
        if (child.getParent() != dialog || portal(child) != frame) return true;
        int dx = dialog.getScrollX() - child.getLeft();
        int dy = dialog.getScrollY() - child.getTop();
        if (dx != 0 || dy != 0 || !child.getMatrix().isIdentity()) {
          local = MotionEvent.obtain(event);
          local.offsetLocation(dx, dy);
          if (!child.getMatrix().isIdentity()) {
            Matrix inverse = new Matrix();
            if (!child.getMatrix().invert(inverse)) return true;
            local.transform(inverse);
          }
        }
        if (action == MotionEvent.ACTION_DOWN
            && (local.getX() < 0
                || local.getY() < 0
                || local.getX() >= child.getWidth()
                || local.getY() >= child.getHeight())) {
          active = null;
          releaseEvent();
          return nativeTouch.dispatch(event);
        }
        return frame.dispatchTouch(
            local,
            forwarded -> {
              // Android dispatch needs dialog coordinates, including when a scroll
              // takes the gesture and the portal sends a cancellation to the child.
              MotionEvent dialogEvent = event;
              if (forwarded.getAction() != event.getAction()) {
                dialogEvent = MotionEvent.obtain(event);
                dialogEvent.setAction(forwarded.getAction());
              }
              frame.forwardingModalTouch = true;
              try {
                return nativeTouch.dispatch(dialogEvent);
              } finally {
                frame.forwardingModalTouch = false;
                if (dialogEvent != event) dialogEvent.recycle();
              }
            });
      } finally {
        if (local != event) local.recycle();
        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
          active = null;
          releaseEvent();
          frame.modalTouchOwner = null;
        }
      }
    }
  }

  private void cancelFailedInput(MotionEvent event, NativeTouchDispatcher nativeTouch) {
    MotionEvent cancel = MotionEvent.obtain(event);
    cancel.setAction(MotionEvent.ACTION_CANCEL);
    try {
      cancelRecognizer(cancel);
      if (ownsGesture || observingEmbedded) cancelRasterTouch(cancel);
      boolean hadCapture = capture.cancel();
      if (!hadCapture && nativeStreamStarted) nativeTouch.dispatch(cancel);
    } finally {
      cancel.recycle();
      ownsGesture = false;
      recognizerOwnsGesture = false;
      observingEmbedded = false;
      capture.consumeRemainder();
      nativeStreamStarted = false;
    }
  }

  private void releaseLastInput() {
    if (lastInputEvent != null) lastInputEvent.recycle();
    lastInputEvent = null;
  }

  public boolean dispatchTouch(MotionEvent event, NativeTouchDispatcher nativeTouch) {
    if (forwardingModalTouch
        || (forwardingFailureCancel && event.getActionMasked() == MotionEvent.ACTION_CANCEL))
      return nativeTouch.dispatch(event);
    releaseLastInput();
    int action = event.getActionMasked();
    if (action != MotionEvent.ACTION_UP && action != MotionEvent.ACTION_CANCEL)
      lastInputEvent = MotionEvent.obtain(event);
    int decision = inputGate.event(action);
    if (decision == SkiaFrameInputGate.CANCEL_AND_CONSUME) {
      cancelFailedInput(event, nativeTouch);
    }
    if (decision != SkiaFrameInputGate.PASS) return true;
    NativeTouchDispatcher trackedNative =
        forwarded -> {
          int forwardedAction = forwarded.getActionMasked();
          if (forwardedAction == MotionEvent.ACTION_DOWN) nativeStreamStarted = true;
          try {
            return nativeTouch.dispatch(forwarded);
          } finally {
            if (forwardedAction == MotionEvent.ACTION_UP
                || forwardedAction == MotionEvent.ACTION_CANCEL) nativeStreamStarted = false;
          }
        };
    if (timeline != null && drawnFrame != null) {
      if (!pending.isEmpty()
          && (pending.size() >= 16 || event.getActionMasked() == MotionEvent.ACTION_DOWN)) {
        drainPending(true);
      }
      if (!pending.isEmpty()) {
        pending.addLast(MotionEvent.obtain(event));
        return true;
      }
      if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
        SkiaRaster.HitFrame selected = timeline.select(event, surface, host, density, drawnFrame);
        if (selected == null) {
          pending.addLast(MotionEvent.obtain(event));
          pendingDownFrame = drawnFrame;
          root.postDelayed(inputTimeout, 48);
          return true;
        }
        return dispatchInFrame(event, trackedNative, selected);
      }
    }
    return dispatchInFrame(event, trackedNative, drawnFrame);
  }

  private static final NativeTouchDispatcher DEFERRED_TOUCH = ignored -> false;

  private void drainPending(boolean timeout) {
    if (!inputGate.pendingAllowed()) {
      discardPending();
      return;
    }
    if (pending.isEmpty()) return;
    SkiaRaster.HitFrame selected =
        timeout
            ? pendingDownFrame
            : timeline.select(pending.getFirst(), surface, host, density, pendingDownFrame);
    if (selected == null && !timeout) return;
    root.removeCallbacks(inputTimeout);
    pendingDownFrame = null;
    java.util.ArrayDeque<MotionEvent> events = new java.util.ArrayDeque<>(pending);
    pending.clear();
    try {
      while (!events.isEmpty()) {
        MotionEvent event = events.removeFirst();
        try {
          if (root.isAttachedToWindow() && recording[0] != null)
            dispatchInFrame(event, DEFERRED_TOUCH, selected);
        } finally {
          event.recycle();
        }
      }
    } finally {
      while (!events.isEmpty()) events.removeFirst().recycle();
    }
  }

  private boolean dispatchInFrame(
      MotionEvent event, NativeTouchDispatcher nativeTouch, SkiaRaster.HitFrame hitFrame) {
    int action = event.getActionMasked();
    if (action == MotionEvent.ACTION_DOWN) {
      capture.reset();
      observingEmbedded = false;
      embeddedDisallowsIntercept = false;
      if (hitFrame != null && (hitFrame != drawnFrame || nativeTouch == DEFERRED_TOUCH)) {
        int[] record =
            SkiaRaster.embeddedTouchTarget(
                surface, host, event.getX() / density, event.getY() / density, density, hitFrame);
        if (record.length != 0) {
          capture.start(new SkiaGestureTarget(record, 0));
        }
      }
    }
    if (capture.ownsStream()) nativeTouch = capture;
    if (action != MotionEvent.ACTION_DOWN && observingEmbedded) {
      if (action == MotionEvent.ACTION_MOVE && !embeddedDisallowsIntercept) {
        int result =
            SkiaRaster.touch(
                surface,
                host,
                1,
                event.getX() / density,
                event.getY() / density,
                event.getRawX() / density,
                event.getRawY() / density,
                event.getEventTime());
        if (result == SkiaRaster.SCROLLED) {
          observingEmbedded = false;
          ownsGesture = true;
          MotionEvent cancel = MotionEvent.obtain(event);
          try {
            cancel.setAction(MotionEvent.ACTION_CANCEL);
            nativeTouch.dispatch(cancel);
          } finally {
            cancel.recycle();
          }
          return true;
        }
      } else if (action == MotionEvent.ACTION_UP
          || action == MotionEvent.ACTION_CANCEL
          || action == MotionEvent.ACTION_POINTER_DOWN) {
        // Leave multi-touch streams with the native widget.
        cancelRasterTouch(event);
        observingEmbedded = false;
      }
      return nativeTouch.dispatch(event) || observingEmbedded;
    }
    return touch(event, hitFrame) || nativeTouch.dispatch(event) || observingEmbedded;
  }

  private boolean touch(MotionEvent event, SkiaRaster.HitFrame selected) {
    int action = event.getActionMasked();
    if (action != MotionEvent.ACTION_DOWN && !ownsGesture) return false;
    int phase;
    switch (action) {
      case MotionEvent.ACTION_DOWN:
        primaryPointerId = event.getPointerId(0);
        phase = 0;
        break;
      case MotionEvent.ACTION_POINTER_DOWN:
      case MotionEvent.ACTION_POINTER_UP:
        if (receiver != null
            && receiver.onSkiaTouch(event, gesturePath)
            && !recognizerOwnsGesture) {
          recognizerOwnsGesture = true;
          cancelRasterTouch(event);
        }
        if (action == MotionEvent.ACTION_POINTER_UP
            && event.getPointerId(event.getActionIndex()) == primaryPointerId) {
          if (!recognizerOwnsGesture) cancelRasterTouch(event);
          primaryPointerId = MotionEvent.INVALID_POINTER_ID;
        }
        return ownsGesture;
      case MotionEvent.ACTION_MOVE:
        phase = 1;
        break;
      case MotionEvent.ACTION_UP:
        phase = 2;
        break;
      case MotionEvent.ACTION_CANCEL:
        phase = 3;
        break;
      default:
        return ownsGesture;
    }
    if (phase == 0) {
      recognizerOwnsGesture = false;
      receiver = null;
      gesturePath = null;
    }
    // Let a tap recognizer finish before releasing the same press to JS.
    if (phase == 2 && receiver != null && receiver.onSkiaTouch(event, gesturePath)) {
      phase = 3;
    }
    int result = SkiaRaster.IGNORED;
    if (!recognizerOwnsGesture && primaryPointerId != MotionEvent.INVALID_POINTER_ID) {
      result =
          SkiaRaster.touchInFrame(
              surface,
              host,
              phase,
              event.getX() / density,
              event.getY() / density,
              event.getRawX() / density,
              event.getRawY() / density,
              event.getEventTime(),
              phase == 0 ? selected : null);
    }
    if (phase == 0) {
      observingEmbedded = result == SkiaRaster.EMBEDDED_SCROLL_CANDIDATE;
      ownsGesture = !observingEmbedded && result != SkiaRaster.IGNORED;
      if (ownsGesture) findGestureReceiver(event, selected);
    }
    if (phase == 3 || result == SkiaRaster.SCROLLED) {
      cancelRecognizer(event);
    } else if (phase < 2
        && receiver != null
        && receiver.onSkiaTouch(event, gesturePath)
        && !recognizerOwnsGesture) {
      recognizerOwnsGesture = true;
      SkiaRaster.touch(
          surface,
          host,
          3,
          event.getX() / density,
          event.getY() / density,
          event.getRawX() / density,
          event.getRawY() / density,
          event.getEventTime());
    }
    boolean handled = ownsGesture;
    if (phase >= 2) {
      receiver = null;
      gesturePath = null;
      ownsGesture = false;
      recognizerOwnsGesture = false;
    }
    return handled;
  }

  private void cancelRasterTouch(MotionEvent event) {
    SkiaRaster.touch(
        surface,
        host,
        3,
        event.getX() / density,
        event.getY() / density,
        event.getRawX() / density,
        event.getRawY() / density,
        event.getEventTime());
  }

  public static boolean updateAnimated(int surface, int tag, ReadableMap props) {
    return updateAnimated(surface, tag, props, null);
  }

  public static boolean updateAnimated(int surface, int tag, ReadableMap props, View view) {
    float alpha = Float.NaN;
    float[] transform = null;
    if (props.hasKey("opacity"))
      alpha = props.isNull("opacity") ? 1 : (float) props.getDouble("opacity");
    if (props.hasKey("transform") || (view != null && props.hasKey("transformOrigin"))) {
      ReadableArray transforms =
          view == null ? props.getArray("transform") : (ReadableArray) view.getTag(R.id.transform);
      transform = resolveAnimatedTransform(transforms, view);
    }
    return (!Float.isNaN(alpha) || transform != null)
        && SkiaRaster.animated(surface, tag, alpha, transform);
  }

  public static void resizeAnimatedGroup(int surface, View view) {
    ReadableArray transforms = (ReadableArray) view.getTag(R.id.transform);
    SkiaRaster.animated(
        surface, view.getId(), Float.NaN, resolveAnimatedTransform(transforms, view));
  }

  private static float[] resolveAnimatedTransform(ReadableArray transforms, View view) {
    double[] result = new double[16];
    if (transforms != null) {
      TransformHelper.processTransform(
          transforms,
          result,
          view == null ? 0 : PixelUtil.toDIPFromPixel(view.getWidth()),
          view == null ? 0 : PixelUtil.toDIPFromPixel(view.getHeight()),
          view == null ? null : (ReadableArray) view.getTag(R.id.transform_origin));
    } else {
      result[0] = result[5] = result[10] = result[15] = 1;
    }
    float[] transform = new float[16];
    for (int i = 0; i < 16; ++i) transform[i] = (float) result[i];
    return transform;
  }

  public boolean drawSurface(Canvas canvas) {
    return draw(canvas);
  }

  public void invalidateDirectDrawing() {
    embeddedViews.invalidateDirectDrawing();
  }

  private void cancelInterruptedInput() {
    // A stationary native long-press must be cancelled now, not on the next MOVE.
    // Never retain a dispatcher closure: modal dispatchers borrow/recycle events.
    if (lastInputEvent != null && inputGate.takeCancellation()) {
      cancelFailedInput(
          lastInputEvent,
          cancel -> {
            ModalTouchDispatcher modal = modalTouchOwner == null ? null : modalTouchOwner.get();
            if (modalTouchOwner != null) {
              if (modal != null) modal.cancelActive(this);
              return true; // A retired dialog must not redirect CANCEL into a new parent.
            }
            forwardingFailureCancel = true;
            try {
              return root.dispatchTouchEvent(cancel);
            } finally {
              forwardingFailureCancel = false;
            }
          });
      releaseLastInput();
    }
  }

  private boolean checkingDisplay;
  private final android.util.SparseArray<Tile> reusableDisplay = new android.util.SparseArray<>();
  private boolean retryPosted;
  private int retryDelayMs = 24;
  private final Runnable allocationRetry = this::checkAllocation;

  private void checkAllocation() {
    retryPosted = false;
    if (!root.isAttachedToWindow() || !root.isShown() || root.getWindowVisibility() != View.VISIBLE)
      return;
    if (tiles.canRetryAllocation()) root.invalidate();
    else if (tiles.deniedCpuBytes > 0) scheduleAllocationRetry();
  }

  private void scheduleAllocationRetry() {
    if (!retryPosted
        && root.isAttachedToWindow()
        && root.isShown()
        && root.getWindowVisibility() == View.VISIBLE) {
      retryPosted = root.postDelayed(allocationRetry, retryDelayMs);
      retryDelayMs = Math.min(320, retryDelayMs * 2);
    }
  }

  private void cancelAllocationRetry() {
    if (retryPosted) root.removeCallbacks(allocationRetry);
    retryPosted = false;
    retryDelayMs = 24;
  }

  private void failedFrame() {
    // Never expose the new geometry or fall back to null/latest input state.
    boolean retry = inputGate.failed();
    cancelInterruptedInput();
    if (timeline != null) timeline.clear();
    root.removeCallbacks(inputTimeout);
    while (!pending.isEmpty()) pending.removeFirst().recycle();
    pendingDownFrame = null;
    if (retry) root.postInvalidateOnAnimation();
  }

  public boolean draw(Canvas canvas) {
    Trace.beginSection("Fabric Skia draw frame");
    try {
      return drawFrame(canvas);
    } finally {
      Trace.endSection();
    }
  }

  private boolean drawFrame(Canvas canvas) {
    tiles.beginFrame();
    embeddedViews.beginFrame();
    checkedPublishedEntries = false;
    replayingPublishedTile = false;
    int[] entries = backend.capture(surface, host, density, recording, renderRecording);
    SkiaRaster.RenderFrame token = renderRecording[0];
    try {
      if (entries.length == 0 || token == null) {
        tiles.clearDisplay();
        publishedEntries = null;
        lastPreparation = PreparationResult.NO_CAPTURE;
        failedFrame();
        return true; // Still own this renderer; do not invoke native super fallback.
      }
      if (!backend.sameScene(sceneOwner, token)) {
        tiles.evictAll();
        tiles.clearDisplay();
        publishedEntries = null;
        shadows = null;
      }
      sceneOwner = token;
      int drawEnd = entries[entries.length - 1];
      int save = canvas.save();
      boolean prepared = true;
      tileWatches.rejected = false;
      tileWatches.firstToken = 0;
      batchRaster =
          Build.VERSION.SDK_INT >= 29 && canvas.isHardwareAccelerated()
              ? backend.batchRaster(mountingManager)
              : null;
      batchCpuTiles =
          Build.VERSION.SDK_INT >= 29
              && canvas instanceof RecordingCanvas
              && backend == NATIVE_BACKEND
              && batchRaster == null
              && UiThreadUtil.isOnUiThread();
      try {
        canvas.scale(density, density);
        for (int i = 1; i < drawEnd; i = entries[i]) {
          if (!drawBranch(canvas, entries, i, true, token)) {
            prepared = false;
            break;
          }
        }
      } finally {
        canvas.restoreToCount(save);
      }
      if (prepared) prepared = finishRequiredTiles(canvas, token);
      if (prepared && cpuUpgrades.size() != 0) prepared = prepareCpuUpgrades(canvas, token);
      lastPreparation =
          !prepared
              ? PreparationResult.TILE_FAILED
              : !backend.current(surface, host, token)
                  ? PreparationResult.STALE_OR_RETIRED
                  : PreparationResult.COMPLETE;
      if (lastPreparation == PreparationResult.TILE_FAILED && tiles.deniedCpuBytes > 0) {
        scheduleAllocationRetry();
        if (backend.current(surface, host, token) && compatibleDisplay(entries, drawEnd)) {
          reusableDisplay.clear();
          checkingDisplay = true;
          save = canvas.save();
          try {
            canvas.scale(density, density);
            boolean complete = true;
            for (int i = 1; i < drawEnd && complete; i = entries[i]) {
              complete = drawBranch(canvas, entries, i, true, token);
            }
            if (complete) {
              embeddedViews.updateGeometry(entries, drawEnd);
              for (int i = 1; i < drawEnd; i = entries[i])
                drawBranch(canvas, entries, i, false, token);
              lastPreparation = PreparationResult.WAITING_FOR_BUDGET;
            }
          } finally {
            canvas.restoreToCount(save);
            checkingDisplay = false;
          }
        }
      }
      if (lastPreparation != PreparationResult.COMPLETE) {
        if (lastPreparation != PreparationResult.WAITING_FOR_BUDGET) {
          publishedEntries = null;
          tiles.clearDisplay();
        }
        failedFrame();
        return true;
      }
      // From this point emission cannot fail due to rasterization/cache eviction.
      if (!replayingPublishedTile) embeddedViews.updateGeometry(entries, drawEnd);
      save = canvas.save();
      try {
        canvas.scale(density, density);
        for (int i = 1; i < drawEnd; i = entries[i]) drawBranch(canvas, entries, i, false, token);
      } finally {
        canvas.restoreToCount(save);
      }
      if (replayingPublishedTile) {
        lastPreparation = PreparationResult.WAITING_FOR_IMAGE;
        failedFrame();
        return true;
      }
      cancelAllocationRetry();
      tiles.publishDisplay();
      publishedEntries = entries;
      drawnFrame = recording[0];
      inputGate.succeeded();
      if (accessibility != null) accessibility.sceneChanged();
      if (timeline != null) {
        if (canvas.isHardwareAccelerated()) timeline.record(drawnFrame);
        else timeline.clear();
      }
      // Speculative buffers must not take the reservation of a later batch in this frame.
      tiles.offerNextCpuBuffers();
      if (entries[0] != 0) root.postInvalidateOnAnimation();
      return true;
    } finally {
      reusableDisplay.clear();
      tiles.discardNextDisplay();
      pendingTiles.clear();
      cpuUpgrades.clear();
      batchRaster = null;
      batchCpuTiles = false;
      tiles.clearStaged();
    }
  }

  private static float number(int[] e, int i) {
    return Float.intBitsToFloat(e[i]);
  }

  private static int baseMode(int flags) {
    return flags & ~(ELEVATED_OUTLINE | ELLIPTICAL_CORNERS);
  }

  private static int entryWords(int flags) {
    return HEADER + ((flags & ELEVATED_OUTLINE) != 0 ? 2 : 0)
        + (baseMode(flags) == RASTER_WITH_PAINT_BOUNDS ? 4 : 0)
        + ((flags & ELLIPTICAL_CORNERS) != 0 ? 4 : 0);
  }

  private static void readCorners(int[] entries, int i, float[] corners, float scale) {
    int flags = entries[i + 2];
    int vertical = (flags & ELLIPTICAL_CORNERS) != 0 ? entryWords(flags) - 4 : 10;
    for (int j = 0; j < 4; j++) {
      corners[2 * j] = number(entries, i + 10 + j) * scale;
      corners[2 * j + 1] = number(entries, i + vertical + j) * scale;
    }
  }

  private boolean drawBranch(
      Canvas c, int[] e, int i, boolean prepare, SkiaRaster.RenderFrame token) {
    // Opacity affects painting. Transparent descendants still participate in hit testing.
    float alpha = number(e, i + 7);
    if (alpha <= 0) return true;
    int save = c.save();
    try {
      for (int j = 0; j < 9; j++) values[j] = number(e, i + 14 + j);
      matrix.setValues(values);
      c.concat(matrix);
      float w = number(e, i + 5), h = number(e, i + 6);
      boolean elevated = (e[i + 2] & ELEVATED_OUTLINE) != 0;
      int mode = baseMode(e[i + 2]);
      if (!prepare && elevated && Build.VERSION.SDK_INT >= 29 && c.isHardwareAccelerated()) {
        if (shadows == null) shadows = new ShadowCache();
        shadows.draw(c, e, i, density, alpha);
      }
      if (e[i + 4] != 0) {
        if (!c.clipRect(0, 0, w, h)) return true;
        readCorners(e, i, radii, 1);
        if (radii[0] > 0 || radii[2] > 0 || radii[4] > 0 || radii[6] > 0) {
          path.rewind();
          path.addRoundRect(0, 0, w, h, radii, Path.Direction.CW);
          if (!c.clipPath(path)) return true;
        }
      }
      if (!prepare && alpha < 1) c.saveLayerAlpha(null, Math.round(255 * alpha));
      int tag = e[i + 1];
      if (mode == 2) {
        if (!prepare && !c.quickReject(0, 0, w, h, Canvas.EdgeType.AA)) {
          View view = embeddedViews.find(tag);
          if (view != null && view.getVisibility() == View.VISIBLE) {
            c.scale(1 / density, 1 / density);
            embeddedViews.draw(c, view);
          }
        }
        return true;
      }
      if (!prepare && mode == 3 && !c.quickReject(0, 0, w, h, Canvas.EdgeType.AA)) {
        fill.setColor(e[i + 3]);
        readCorners(e, i, radii, 1);
        if (radii[0] == radii[2] && radii[0] == radii[4] && radii[0] == radii[6]
            && radii[1] == radii[3] && radii[1] == radii[5] && radii[1] == radii[7]) {
          if (radii[0] == 0 || radii[1] == 0) c.drawRect(0, 0, w, h, fill);
          else c.drawRoundRect(0, 0, w, h, radii[0], radii[1], fill);
        } else {
          path.rewind();
          path.addRoundRect(0, 0, w, h, radii, Path.Direction.CW);
          c.drawPath(path, fill);
        }
      }
      if (mode == RASTER_WITH_PAINT_BOUNDS) {
        int bounds = i + HEADER;
        float x = number(e, bounds), y = number(e, bounds + 1);
        if (!stageOrDrawTile(
            c,
            e,
            i,
            tag,
            e[i + 3],
            x,
            y,
            x + number(e, bounds + 2),
            y + number(e, bounds + 3),
            prepare,
            token)) return false;
      } else if (mode == 1) {
        if (!stageOrDrawTile(c, e, i, tag, e[i + 3], 0, 0, w, h, prepare, token)) return false;
      }
      c.translate(-number(e, i + 8), -number(e, i + 9));
      for (int child = i + entryWords(e[i + 2]); child < e[i]; child = e[child]) {
        if (!drawBranch(c, e, child, prepare, token)) return false;
      }
      return true;
    } finally {
      c.restoreToCount(save);
    }
  }

  static void expandRasterBounds(Rect bounds, int left, int top, int right, int bottom) {
    long width = (long) right - left;
    long height = (long) bottom - top;
    if (width <= 2048 && height <= 2048 && width * height <= 65536) {
      bounds.set(left, top, right, bottom);
      return;
    }
    // Align to the node's pixel grid even when the full paint span exceeds Integer.MAX_VALUE.
    final int step = 128;
    long columns = ((long) bounds.right - bounds.left + 2 * (step - 1)) / step;
    long rows = ((long) bounds.bottom - bounds.top + 2 * (step - 1)) / step;
    int x = (int) (bounds.left - ((long) bounds.left - left) % step);
    int y = (int) (bounds.top - ((long) bounds.top - top) % step);
    long expandedWidth = Math.min((long) right - x, columns * step);
    long expandedHeight = Math.min((long) bottom - y, rows * step);
    // Cache padding is optional. Preserve the visible clip if the expanded tile can never fit.
    int limit = SkiaTileCache.DEFAULT_BUDGET.surfaceBytes;
    if (expandedWidth <= 0 || expandedHeight <= 0 || expandedWidth > limit / 4 / expandedHeight
        || SkiaCpuBitmap.peakBytes((int) expandedWidth, (int) expandedHeight) > limit) return;
    bounds.set(x, y, (int) (x + expandedWidth), (int) (y + expandedHeight));
  }

  // An independent native child may move or update while raster contents wait.
  // Other geometry, clipping, ordering and directly painted entries must still match.
  private boolean compatibleDisplay(int[] entries, int drawEnd) {
    int[] previous = publishedEntries;
    if (previous == null
        || previous.length != entries.length
        || previous[previous.length - 1] != drawEnd) return false;
    for (int i = 1; i < drawEnd; ) {
      int mode = baseMode(entries[i + 2]);
      int words = entryWords(entries[i + 2]);
      for (int j = 0; j < words; j++) {
        if (j == 3 && (mode == 1 || mode == 2 || mode == RASTER_WITH_PAINT_BOUNDS)) continue;
        if (mode == 2 && (j == 16 || j == 19)) continue;
        if (entries[i + j] != previous[i + j]) return false;
      }
      i += words;
    }
    for (int i = drawEnd; i < entries.length - 1; ) {
      int words = 8 + entries[i + 7] * SkiaEmbeddedClip.SHAPE_WORDS;
      for (int j = 0; j < words; j++) {
        if (j != 1 && j != 2 && entries[i + j] != previous[i + j]) return false;
      }
      i += words;
    }
    return true;
  }

  // Only the raster contents at this entry may differ. All transforms, clips,
  // ordering and siblings must match, and native children cannot be replayed.
  private boolean canReplayPublishedTile(int[] entries, int entry) {
    // A second differing tile already rules out replay for this draw.
    if (checkedPublishedEntries) return false;
    checkedPublishedEntries = true;
    int drawEnd = entries[entries.length - 1];
    if (entries.length != publishedEntries.length || drawEnd != entries.length - 1) return false;
    for (int i = 0; i < entries.length; ++i) {
      if (i != entry + 3 && entries[i] != publishedEntries[i]) return false;
    }
    for (int i = 1; i < drawEnd; ) {
      int flags = entries[i + 2];
      int mode = baseMode(flags);
      if (mode == 2) return false;
      i += entryWords(flags);
    }
    return true;
  }

  private long tracedRasterPixels;
  private long tracedGpuRasterPixels;
  private final TileWatches tileWatches = new TileWatches();
  private long tracedTileMisses;

  // A batch and its single-tile retries share one registration decision per draw.
  static final class TileWatches {
    long firstToken;
    boolean rejected;
    boolean budgetDenied;

    boolean register(Object[] buffers) {
      firstToken = SkiaRaster.watchGpuTiles(buffers);
      rejected = firstToken == 0;
      return !rejected;
    }
  }

  static final class TileRequest {
    final int entry;
    final int tag;
    final int revision;
    final Rect bounds;
    int requiredBufferBytes;
    int reservedGpuBytes;
    long watchToken;

    void takeStagingCharge() {
      SkiaRaster.stageReservedGpuTile(reservedGpuBytes);
      reservedGpuBytes = 0;
    }

    TileRequest(int entry, int tag, int revision, Rect bounds) {
      this.entry = entry;
      this.tag = tag;
      this.revision = revision;
      this.bounds = new Rect(bounds);
    }
  }

  // Limit the number of imported GL objects and JNI local references per submission.
  private static final int MAX_BATCH_TILES = 16;
  private final ArrayList<TileRequest> pendingTiles = new ArrayList<>();
  private final SparseIntArray cpuUpgrades = new SparseIntArray();
  private SkiaGpuRaster batchRaster;
  private boolean batchCpuTiles;

  private boolean finishRequiredTiles(Canvas canvas, SkiaRaster.RenderFrame token) {
    // A matching ready batch already owns its entire allocation, including padding.
    if (batchCpuTiles && !SkiaCpuTileBuffers.matchesReady(tiles, pendingTiles)) {
      for (int i = pendingTiles.size() - 1; i >= 0; --i) {
        TileRequest request = pendingTiles.get(i);
        if (tiles.getStaged(request.entry) != null) {
          cpuUpgrades.put(request.entry, request.tag);
          pendingTiles.remove(i);
        }
      }
    }
    return finishPendingTiles(canvas, token);
  }

  // Keep the existing bitmap staged while required misses claim the frame's budget.
  // Only use the remaining room to replace a drawable tile with a tracked buffer.
  private boolean prepareCpuUpgrades(Canvas canvas, SkiaRaster.RenderFrame token) {
    for (int i = 0; i < cpuUpgrades.size(); i++) {
      int entry = cpuUpgrades.keyAt(i);
      Tile tile = tiles.getStaged(entry);
      if (!tiles.canRetryCpuBuffer(tile.cpuRetryBytes)) continue;
      TileRequest request = new TileRequest(entry, cpuUpgrades.valueAt(i), tile.revision, tile.bounds);
      request.requiredBufferBytes = tile.cpuRetryBytes;
      pendingTiles.add(request);
      if (pendingTiles.size() == MAX_BATCH_TILES && !finishPendingTiles(canvas, token)) return false;
    }
    return finishPendingTiles(canvas, token);
  }

  private boolean finishPendingTiles(Canvas canvas, SkiaRaster.RenderFrame token) {
    if (pendingTiles.isEmpty()) return true;
    try {
      if ((batchCpuTiles || pendingTiles.size() > 1)
          && SkiaGpuRaster.drawBatch(
              batchRaster,
              batchCpuTiles ? tiles : null,
              mountingManager.getContext(),
              surface,
              host,
              density,
              token,
              pendingTiles,
              tileWatches,
              (request, pixels) -> {
                Tile previous = tiles.takeStaged(request.entry);
                if (previous != null) tiles.releaseStaged(previous);
                request.takeStagingCharge();
                stagePixels(request.entry, request.tag, request.revision, request.bounds, pixels, true, request.watchToken, 0);
              })) {
        return true;
      }
      for (TileRequest request : pendingTiles) {
        int retryBytes =
            batchCpuTiles ? (tileWatches.budgetDenied ? request.requiredBufferBytes : -1) : 0;
        Tile staged = tiles.getStaged(request.entry);
        if (staged != null) {
          staged.cpuRetryBytes = retryBytes;
          continue;
        }
        Tile cached = batchCpuTiles ? tiles.get(request.tag) : null;
        if (cached != null && !cached.hardware && cached.revision == request.revision
            && cached.bounds.contains(request.bounds)) {
          cached.cpuRetryBytes = retryBytes;
          tiles.stage(request.entry, cached);
          continue;
        }
        if (!rasterTile(canvas, request.entry, request.tag, request.revision, request.bounds, token, retryBytes)) {
          return false;
        }
      }
      return true;
    } finally {
      pendingTiles.clear();
    }
  }

  private boolean stageOrDrawTile(
      Canvas c,
      int[] entries,
      int entry,
      int tag,
      int revision,
      float left,
      float top,
      float right,
      float bottom,
      boolean prepare,
      SkiaRaster.RenderFrame token) {
    if (!prepare) {
      Tile tile = checkingDisplay ? null : tiles.takeStaged(entry);
      boolean staged = tile != null;
      if (!staged) tile = reusableDisplay.get(entry);
      if (tile != null) {
        try {
          destination.set(
              tile.bounds.left / density,
              tile.bounds.top / density,
              tile.bounds.right / density,
              tile.bounds.bottom / density);
          if (staged) tiles.markEmitted(tile, c);
          if (!checkingDisplay) tiles.recordDisplay(tag, tile);
          tile.draw(c, destination, paint);
        } finally {
          if (staged) tiles.releaseStaged(tile);
        }
      }
      return true;
    }
    if (!c.getClipBounds(clip)) return true;
    int pixelLeft = (int) Math.floor(left * density);
    int pixelTop = (int) Math.floor(top * density);
    int pixelRight = (int) Math.ceil(right * density);
    int pixelBottom = (int) Math.ceil(bottom * density);
    clip.set(
        Math.max(pixelLeft, (int) Math.floor(clip.left * density)),
        Math.max(pixelTop, (int) Math.floor(clip.top * density)),
        Math.min(pixelRight, (int) Math.ceil(clip.right * density)),
        Math.min(pixelBottom, (int) Math.ceil(clip.bottom * density)));
    if (clip.isEmpty()) return true;
    Tile displayed = tiles.displayedTile(tag);
    if (checkingDisplay) {
      if (displayed == null
          || displayed.revision != publishedEntries[entry + 3]
          || !displayed.bounds.contains(clip)
          || (displayed.hardware && !c.isHardwareAccelerated())) return false;
      reusableDisplay.put(entry, displayed);
      return true;
    }
    Tile tile = tiles.get(tag);
    boolean coversClip =
        tile != null
            && tile.bounds.contains(clip)
            && (!tile.hardware
                || (c.isHardwareAccelerated()
                    && (batchCpuTiles || batchRaster != null || backend != NATIVE_BACKEND)));
    if ((!coversClip || tile.revision != revision)
        && displayed != null
        && displayed.revision == revision
        && displayed.bounds.contains(clip)
        && (!displayed.hardware || c.isHardwareAccelerated())) {
      reusableDisplay.put(entry, displayed);
      return true;
    }
    if (coversClip
        && tile.revision != revision
        && publishedEntries != null
        && entry + 3 < publishedEntries.length
        && publishedEntries[entry + 3] == tile.revision
        && canReplayPublishedTile(entries, entry)
        && !backend.prepareFrameImages(surface, tag, revision, token)) {
      replayingPublishedTile = true;
    } else if (!coversClip || tile.revision != revision) {
      if (Build.VERSION.SDK_INT >= 29 && Trace.isEnabled()) {
        Trace.setCounter("Fabric Skia tile misses " + host, ++tracedTileMisses);
      }
      expandRasterBounds(clip, pixelLeft, pixelTop, pixelRight, pixelBottom);
      if (batchCpuTiles || batchRaster != null) {
        TileRequest request = new TileRequest(entry, tag, revision, clip);
        pendingTiles.add(request);
        return pendingTiles.size() < MAX_BATCH_TILES || finishRequiredTiles(c, token);
      }
      return rasterTile(c, entry, tag, revision, clip, token, 0);
    }
    tiles.stage(entry, tile);
    if (batchCpuTiles && !tile.hardware && tile.revision == revision && tile.cpuRetryBytes >= 0) {
      if (SkiaCpuTileBuffers.readyOwner() == tiles) {
        TileRequest request = new TileRequest(entry, tag, revision, tile.bounds);
        request.requiredBufferBytes = tile.cpuRetryBytes;
        pendingTiles.add(request);
        return pendingTiles.size() < MAX_BATCH_TILES || finishRequiredTiles(c, token);
      }
      cpuUpgrades.append(entry, tag);
    }
    return true;
  }

  private boolean rasterTile(Canvas c, int entry, int tag, int revision, Rect clip,
      SkiaRaster.RenderFrame token, int cpuRetryBytes) {
    Bitmap pixels = null;
    if (Build.VERSION.SDK_INT >= 29 && c.isHardwareAccelerated()) {
      pixels = backend.gpu(mountingManager, surface, tag, revision, density, clip, token, tileWatches);
    }
    boolean hardware = pixels != null;
    long watchToken = hardware ? tileWatches.firstToken : 0;
    if (!hardware) {
      pixels = tiles.allocateCpuTile(clip);
      if (pixels == null) return false;
      boolean painted = false;
      try {
        if (!backend.raster(surface, tag, revision, pixels, density, clip, token)) return false;
        if (tiles.usesSharedCpuTiles()) {
          watchToken = SkiaRaster.openCpuTileWatch();
          if (watchToken == 0) {
            tiles.noteDeniedAllocation((int) SkiaCpuBitmap.peakBytes(clip.width(), clip.height()));
            return false;
          }
        }
        painted = true;
      } finally {
        if (!painted) tiles.discardCpuTile(pixels);
      }
    }
    stagePixels(entry, tag, revision, clip, pixels, hardware, watchToken, cpuRetryBytes);
    return true;
  }

  private void stagePixels(int entry, int tag, int revision, Rect clip, Bitmap pixels, boolean hardware, long watchToken, int cpuRetryBytes) {
    tiles.stageNew(entry, tag, revision, clip, pixels, hardware, watchToken, cpuRetryBytes);
    if (Build.VERSION.SDK_INT >= 29 && Trace.isEnabled()) {
      long area = (long) clip.width() * clip.height();
      if (hardware && !batchCpuTiles) {
        tracedGpuRasterPixels += area;
        Trace.setCounter("Fabric Skia GPU raster pixels " + host, tracedGpuRasterPixels);
      } else {
        tracedRasterPixels += area;
        Trace.setCounter("Fabric Skia raster pixels " + host, tracedRasterPixels);
      }
    }
  }
}
