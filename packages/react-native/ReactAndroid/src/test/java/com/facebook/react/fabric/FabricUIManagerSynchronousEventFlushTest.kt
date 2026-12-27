/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.fabric

import android.app.Activity
import android.app.Dialog
import android.content.Context
import android.os.Looper
import android.view.Choreographer
import android.view.View
import android.view.ViewTreeObserver
import android.widget.FrameLayout
import com.facebook.react.bridge.UiThreadUtil
import com.facebook.react.bridge.WritableMap
import com.facebook.react.bridge.queue.MessageQueueThread
import com.facebook.react.bridge.queue.ReactQueueConfiguration
import com.facebook.react.fabric.mounting.MountItemDispatcher
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.fabric.mounting.mountitems.MountItem
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.modules.core.ReactChoreographer
import com.facebook.react.runtime.BridgelessReactContext
import com.facebook.react.runtime.ReactHostImpl
import com.facebook.react.uimanager.ViewManagerRegistry
import com.facebook.react.uimanager.events.Event
import com.facebook.react.uimanager.events.FabricEventDispatcher
import com.facebook.testutils.shadows.ShadowFabricUIManagerBinding
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowPerformanceTracer
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.any
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.atLeastOnce
import org.mockito.kotlin.eq
import org.mockito.kotlin.mock
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.util.ReflectionHelpers

/**
 * Tests when synchronous events are processed, relative to the draw of the frame that dispatched
 * them. The [ReactChoreographer] is a mock, so its frame callback, which processes events at the
 * start of a frame, only runs when a test calls it.
 */
@RunWith(RobolectricTestRunner::class)
@Config(
    shadows =
        [
            ShadowSoLoader::class,
            ShadowNativeLoader::class,
            ShadowPerformanceTracer::class,
            ShadowFabricUIManagerBinding::class,
        ],
)
class FabricUIManagerSynchronousEventFlushTest {

  private val log = mutableListOf<String>()
  private var onFlush: () -> Unit = {}
  private val reactChoreographer: ReactChoreographer = mock()
  private var originalReactChoreographer: ReactChoreographer? = null
  private lateinit var activity: Activity
  private lateinit var root: FrameLayout
  private lateinit var underTest: FabricUIManager

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()
    originalReactChoreographer = ReactChoreographer.overrideInstanceForTest(reactChoreographer)
    activity = Robolectric.buildActivity(Activity::class.java).setup().get()
  }

  @After
  fun tearDown() {
    ReactChoreographer.overrideInstanceForTest(originalReactChoreographer)
  }

  private fun startSurface() {
    val reactHost: ReactHostImpl = mock()
    val reactContext = BridgelessReactContext(activity.application, reactHost)
    val uiThread: MessageQueueThread = mock()
    whenever(uiThread.isOnThread()).thenAnswer { UiThreadUtil.isOnUiThread() }
    whenever(uiThread.runOnQueue(any())).thenAnswer {
      UiThreadUtil.runOnUiThread(it.getArgument(0))
    }
    val queues: ReactQueueConfiguration = mock()
    whenever(queues.getUIQueueThread()).thenReturn(uiThread)
    whenever(queues.getNativeModulesQueueThread()).thenReturn(mock())
    whenever(queues.getJSQueueThread()).thenReturn(mock())
    reactContext.initializeMessageQueueThreads(queues)
    underTest =
        FabricUIManager(reactContext, ViewManagerRegistry(emptyList())) {
          log.add("flush")
          onFlush()
        }
    whenever(reactHost.uiManager).thenReturn(underTest)
    whenever(reactHost.isInstanceInitialized).thenReturn(true)
    underTest.setBinding(FabricUIManagerBinding())
    underTest.initialize()
    // Like the views of React Native, it does not pass the layout requests of its children on.
    root =
        object : FrameLayout(activity) {
          override fun requestLayout() = Unit
        }
    underTest.startSurface(mock(), activity, root)
    activity.setContentView(root)
    shadowOf(Looper.getMainLooper()).idle()
    log.clear()
  }

  /** Runs the steps of a window traversal, in the order of ViewRootImpl. */
  private fun drawFrame(view: View, needsLayout: Boolean = false) {
    val window = view.rootView
    if (needsLayout) {
      window.measure(EXACTLY_100, EXACTLY_100)
      window.layout(0, 0, 100, 100)
      window.viewTreeObserver.dispatchOnGlobalLayout()
    }
    window.viewTreeObserver.dispatchOnPreDraw()
    log.add("draw")
  }

  /** Runs the callback that processes events at the start of a frame. */
  private fun runFrameCallback() {
    val callback = argumentCaptor<Choreographer.FrameCallback>()
    verify(reactChoreographer, atLeastOnce())
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), callback.capture())
    callback.lastValue.doFrame(0)
  }

  private fun mount(view: View) {
    val dispatcher: MountItemDispatcher =
        ReflectionHelpers.getField(underTest, "mMountItemDispatcher")
    dispatcher.addMountItem(
        object : MountItem {
          override fun execute(mountingManager: MountingManager) = root.addView(view)

          override fun getSurfaceId(): Int = View.NO_ID
        },
    )
    dispatcher.tryDispatchMountItems()
  }

  private fun dispatchEvent(isSynchronous: Boolean = true) {
    log.add("event")
    underTest.eventDispatcher.dispatchEvent(TestEvent(isSynchronous))
  }

  /** Dispatches an event from the first pre-draw after it attaches. */
  private inner class PreDrawEventView(
      context: Context,
      private val isSynchronous: Boolean = true,
  ) : View(context), ViewTreeObserver.OnPreDrawListener {
    override fun onAttachedToWindow() {
      super.onAttachedToWindow()
      viewTreeObserver.addOnPreDrawListener(this)
    }

    override fun onPreDraw(): Boolean {
      viewTreeObserver.removeOnPreDrawListener(this)
      dispatchEvent(isSynchronous)
      return true
    }
  }

  @Test
  fun eventFromPreDraw_isProcessedBeforeTheDraw() {
    startSurface()
    mount(PreDrawEventView(activity))

    drawFrame(root)

    assertThat(log).containsExactly("event", "flush", "draw")
  }

  @Test
  fun eventFromLayout_isProcessedBeforeTheDraw() {
    startSurface()
    val view =
        object : View(activity) {
          override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) = dispatchEvent()
        }
    mount(view)
    root.forceLayout()

    drawFrame(root, needsLayout = true)

    assertThat(log).containsExactly("event", "flush", "draw")
  }

  @Test
  fun eventFromPreDraw_viewAttachedDuringLayout_isProcessedBeforeTheDraw() {
    startSurface()
    val container =
        object : FrameLayout(activity) {
          override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) {
            if (childCount == 0) {
              addViewInLayout(PreDrawEventView(activity), 0, LayoutParams(1, 1))
            }
          }
        }
    mount(container)
    root.forceLayout()

    drawFrame(root, needsLayout = true)

    assertThat(log).containsExactly("event", "flush", "draw")
  }

  @Test
  fun eventFromPreDraw_inAnotherWindow_isProcessedBeforeTheDraw() {
    startSurface()
    val dialogRoot = FrameLayout(activity)
    (underTest.eventDispatcher as FabricEventDispatcher).flushSynchronousEventsBeforeDraw(
        dialogRoot
    )

    Dialog(activity).apply { setContentView(dialogRoot) }.show()
    // Attaches the views of the dialog.
    shadowOf(Looper.getMainLooper()).idle()
    log.clear()

    dialogRoot.addView(PreDrawEventView(activity))
    drawFrame(dialogRoot, needsLayout = true)

    assertThat(log).containsExactly("event", "flush", "draw")
  }

  @Test
  fun eventsInOneFrame_shareOneFlush() {
    startSurface()
    mount(PreDrawEventView(activity))
    mount(PreDrawEventView(activity))

    drawFrame(root)

    assertThat(log).containsExactly("event", "event", "flush", "draw")
  }

  @Test
  fun flushedEvent_isNotProcessedAgainWithoutARequest() {
    startSurface()
    mount(PreDrawEventView(activity))

    drawFrame(root)
    log.clear()
    drawFrame(root)

    assertThat(log).containsExactly("draw")
  }

  @Test
  fun asynchronousEventFromPreDraw_isProcessedInTheNextFrame() {
    startSurface()
    mount(PreDrawEventView(activity, isSynchronous = false))

    drawFrame(root)
    runFrameCallback()

    assertThat(log).containsExactly("event", "draw", "flush")
  }

  @Test
  fun eventFromFlush_isProcessedInTheNextFrame() {
    startSurface()
    onFlush = {
      onFlush = {}
      dispatchEvent()
    }
    mount(PreDrawEventView(activity))

    drawFrame(root)
    runFrameCallback()

    assertThat(log).containsExactly("event", "flush", "event", "draw", "flush")
  }

  @Test
  fun preDrawDuringFlush_doesNotStartAnotherFlush() {
    startSurface()
    dispatchEvent()
    onFlush = {
      onFlush = {}
      dispatchEvent()
      root.viewTreeObserver.dispatchOnPreDraw()
    }

    runFrameCallback()

    assertThat(log).containsExactly("event", "flush", "event")
  }

  @Test
  fun eventOffTheUiThread_isProcessedInTheNextFrame() {
    startSurface()
    val thread = Thread { dispatchEvent() }
    thread.start()
    thread.join()

    drawFrame(root)
    shadowOf(Looper.getMainLooper()).idle()
    runFrameCallback()

    assertThat(log).containsExactly("event", "draw", "flush")
  }

  @Test
  fun invalidate_removesThePreDrawListener() {
    startSurface()
    dispatchEvent()

    underTest.invalidate()
    shadowOf(Looper.getMainLooper()).idle()
    underTest.eventDispatcher.addBatchEventDispatchedListener { log.add("flush") }
    drawFrame(root)

    assertThat(log).doesNotContain("flush")
  }

  private class TestEvent(private val isSynchronous: Boolean) : Event<TestEvent>(1, 2) {
    override fun getEventName(): String = "topTest"

    override fun canCoalesce(): Boolean = false

    override fun getEventData(): WritableMap? = null

    override fun experimental_isSynchronous(): Boolean = isSynchronous
  }

  private companion object {
    private val EXACTLY_100 = View.MeasureSpec.makeMeasureSpec(100, View.MeasureSpec.EXACTLY)
  }
}
