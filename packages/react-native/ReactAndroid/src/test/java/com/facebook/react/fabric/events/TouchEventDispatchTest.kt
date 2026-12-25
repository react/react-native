/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.fabric.events

import android.os.Looper
import android.os.MessageQueue
import android.util.DisplayMetrics
import android.view.Choreographer
import android.view.MotionEvent
import android.view.MotionEvent.PointerCoords
import android.view.MotionEvent.PointerProperties
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.WritableMap
import com.facebook.react.bridge.queue.MessageQueueThread
import com.facebook.react.bridge.queue.ReactQueueConfiguration
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.modules.core.ReactChoreographer
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.events.BatchEventDispatchedListener
import com.facebook.react.uimanager.events.Event
import com.facebook.react.uimanager.events.EventDispatcher
import com.facebook.react.uimanager.events.FabricEventDispatcher
import com.facebook.react.uimanager.events.TouchEvent
import com.facebook.react.uimanager.events.TouchEventCoalescingKeyHelper
import com.facebook.react.uimanager.events.TouchEventType
import com.facebook.testutils.shadows.ShadowArguments
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowNativeMap
import com.facebook.testutils.shadows.ShadowSoLoader
import com.facebook.testutils.shadows.ShadowTouchesHelper
import com.facebook.testutils.shadows.ShadowWritableNativeMap
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.ArgumentCaptor
import org.mockito.ArgumentMatchers.*
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.atLeastOnce
import org.mockito.kotlin.eq
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.times
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.shadow.api.Shadow

@RunWith(RobolectricTestRunner::class)
@Config(
    shadows =
        [
            ShadowSoLoader::class,
            ShadowNativeLoader::class,
            ShadowArguments::class,
            ShadowWritableNativeMap::class,
            ShadowTouchesHelper::class,
        ]
)
class TouchEventDispatchTest {
  private val touchEventCoalescingKeyHelper = TouchEventCoalescingKeyHelper()

  /** Events (1 pointer): START -> MOVE -> MOVE -> UP */
  private val startMoveEndSequence =
      listOf(
          createTouchEvent(
              gestureTime = GESTURE_START_TIME,
              action = MotionEvent.ACTION_DOWN,
              pointerId = 0,
              pointerIds = intArrayOf(0),
              pointerCoords = arrayOf(pointerCoords(1f, 1f)),
          ),
          createTouchEvent(
              gestureTime = GESTURE_START_TIME,
              action = MotionEvent.ACTION_MOVE,
              pointerId = 0,
              pointerIds = intArrayOf(0),
              pointerCoords = arrayOf(pointerCoords(1f, 2f)),
          ),
          createTouchEvent(
              gestureTime = GESTURE_START_TIME,
              action = MotionEvent.ACTION_MOVE,
              pointerId = 0,
              pointerIds = intArrayOf(0),
              pointerCoords = arrayOf(pointerCoords(1f, 3f)),
          ),
          createTouchEvent(
              gestureTime = GESTURE_START_TIME,
              action = MotionEvent.ACTION_UP,
              pointerId = 0,
              pointerIds = intArrayOf(0),
              pointerCoords = arrayOf(pointerCoords(1f, 3f)),
          ),
      )

  /** Expected values for [startMoveEndSequence] */
  private val startMoveEndExpectedSequence =
      listOf(
          /*
           * START event for touch 1:
           * {
           *   touches: [touch1],
           *   changed: [touch1]
           * }
           */
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 1f,
              locationY = 1f,
              time = GESTURE_START_TIME,
              pointerId = 0,
              touches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 1f, GESTURE_START_TIME, 0)),
              changedTouches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 1f, GESTURE_START_TIME, 0)),
          ),
          /*
           * MOVE event for touch 1:
           * {
           *   touches: [touch1],
           *   changed: [touch1]
           * }
           */
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 1f,
              locationY = 2f,
              time = GESTURE_START_TIME,
              pointerId = 0,
              touches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 2f, GESTURE_START_TIME, 0)),
              changedTouches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 2f, GESTURE_START_TIME, 0)),
          ),
          /*
           * MOVE event for touch 1:
           * {
           *   touches: [touch1],
           *   changed: [touch1]
           * }
           */
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 1f,
              locationY = 3f,
              time = GESTURE_START_TIME,
              pointerId = 0,
              touches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 3f, GESTURE_START_TIME, 0)),
              changedTouches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 3f, GESTURE_START_TIME, 0)),
          ),
          /*
           * END event for touch 1:
           * {
           *   touches: [],
           *   changed: [touch1]
           * }
           */
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 1f,
              locationY = 3f,
              time = GESTURE_START_TIME,
              pointerId = 0,
              touches = emptyList(),
              changedTouches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 3f, GESTURE_START_TIME, 0)),
          ),
      )

  /** Events (2 pointer): START 1st -> START 2nd -> MOVE 1st -> UP 2st -> UP 1st */
  private val startPointerMoveUpSequence =
      listOf(
          createTouchEvent(
              gestureTime = GESTURE_START_TIME,
              action = MotionEvent.ACTION_DOWN,
              pointerId = 0,
              pointerIds = intArrayOf(0),
              pointerCoords = arrayOf(pointerCoords(1f, 1f)),
          ),
          createTouchEvent(
              gestureTime = GESTURE_START_TIME,
              action = MotionEvent.ACTION_POINTER_DOWN,
              pointerId = 1,
              pointerIds = intArrayOf(0, 1),
              pointerCoords = arrayOf(pointerCoords(1f, 1f), pointerCoords(2f, 1f)),
          ),
          createTouchEvent(
              gestureTime = GESTURE_START_TIME,
              action = MotionEvent.ACTION_MOVE,
              pointerId = 0,
              pointerIds = intArrayOf(0, 1),
              pointerCoords = arrayOf(pointerCoords(1f, 2f), pointerCoords(2f, 1f)),
          ),
          createTouchEvent(
              gestureTime = GESTURE_START_TIME,
              action = MotionEvent.ACTION_POINTER_UP,
              pointerId = 1,
              pointerIds = intArrayOf(0, 1),
              pointerCoords = arrayOf(pointerCoords(1f, 2f), pointerCoords(2f, 1f)),
          ),
          createTouchEvent(
              gestureTime = GESTURE_START_TIME,
              action = MotionEvent.ACTION_POINTER_UP,
              pointerId = 0,
              pointerIds = intArrayOf(0),
              pointerCoords = arrayOf(pointerCoords(1f, 2f)),
          ),
      )

  /** Expected values for [startPointerMoveUpSequence] */
  private val startPointerMoveUpExpectedSequence =
      listOf(
          /*
           * START event for touch 1:
           * {
           *   touch: 0,
           *   touches: [touch1],
           *   changed: [touch1]
           * }
           */
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 1f,
              locationY = 1f,
              time = GESTURE_START_TIME,
              pointerId = 0,
              touches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 1f, GESTURE_START_TIME, 0)),
              changedTouches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 1f, GESTURE_START_TIME, 0)),
          ),
          /*
           * START event for touch 2:
           * {
           *   touch: 1,
           *   touches: [touch0, touch1],
           *   changed: [touch1]
           * }
           */
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 2f,
              locationY = 1f,
              time = GESTURE_START_TIME,
              pointerId = 1,
              touches =
                  listOf(
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 1f, GESTURE_START_TIME, 0),
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1),
                  ),
              changedTouches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1)),
          ),
          /*
           * MOVE event for touch 1:
           * {
           *   touch: 0,
           *   touches: [touch0, touch1],
           *   changed: [touch0, touch1]
           * }
           * {
           *   touch: 1,
           *   touches: [touch0, touch1],
           *   changed: [touch0, touch1]
           * }
           */
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 1f,
              locationY = 2f,
              time = GESTURE_START_TIME,
              pointerId = 0,
              touches =
                  listOf(
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 2f, GESTURE_START_TIME, 0),
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1),
                  ),
              changedTouches =
                  listOf(
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 2f, GESTURE_START_TIME, 0),
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1),
                  ),
          ),
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 2f,
              locationY = 1f,
              time = GESTURE_START_TIME,
              pointerId = 1,
              touches =
                  listOf(
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 2f, GESTURE_START_TIME, 0),
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1),
                  ),
              changedTouches =
                  listOf(
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 2f, GESTURE_START_TIME, 0),
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1),
                  ),
          ),
          /*
           * UP event pointer 1:
           * {
           *   touch: 1,
           *   touches: [touch0],
           *   changed: [touch1]
           * }
           */
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 2f,
              locationY = 1f,
              time = GESTURE_START_TIME,
              pointerId = 1,
              touches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 2f, GESTURE_START_TIME, 0)),
              changedTouches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1)),
          ),
          /*
           * UP event pointer 0:
           * {
           *   touch: 0,
           *   touches: [],
           *   changed: [touch0]
           * }
           */
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 1f,
              locationY = 2f,
              time = GESTURE_START_TIME,
              pointerId = 0,
              touches = emptyList(),
              changedTouches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 2f, GESTURE_START_TIME, 0)),
          ),
      )

  /** Events (2 pointer): START 1st -> START 2nd -> MOVE 1st -> CANCEL */
  private val startMoveCancelSequence =
      listOf(
          createTouchEvent(
              gestureTime = GESTURE_START_TIME,
              action = MotionEvent.ACTION_DOWN,
              pointerId = 0,
              pointerIds = intArrayOf(0),
              pointerCoords = arrayOf(pointerCoords(1f, 1f)),
          ),
          createTouchEvent(
              gestureTime = GESTURE_START_TIME,
              action = MotionEvent.ACTION_POINTER_DOWN,
              pointerId = 1,
              pointerIds = intArrayOf(0, 1),
              pointerCoords = arrayOf(pointerCoords(1f, 1f), pointerCoords(2f, 1f)),
          ),
          createTouchEvent(
              gestureTime = GESTURE_START_TIME,
              action = MotionEvent.ACTION_MOVE,
              pointerId = 0,
              pointerIds = intArrayOf(0, 1),
              pointerCoords = arrayOf(pointerCoords(1f, 2f), pointerCoords(2f, 1f)),
          ),
          createTouchEvent(
              gestureTime = GESTURE_START_TIME,
              action = MotionEvent.ACTION_CANCEL,
              pointerId = 0,
              pointerIds = intArrayOf(0, 1),
              pointerCoords = arrayOf(pointerCoords(1f, 3f), pointerCoords(2f, 1f)),
          ),
      )

  /** Expected values for [startMoveCancelSequence] */
  private val startMoveCancelExpectedSequence =
      listOf(
          /*
           * START event for touch 1:
           * {
           *   touch: 0,
           *   touches: [touch1],
           *   changed: [touch1]
           * }
           */
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 1f,
              locationY = 1f,
              time = GESTURE_START_TIME,
              pointerId = 0,
              touches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 1f, GESTURE_START_TIME, 0)),
              changedTouches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 1f, GESTURE_START_TIME, 0)),
          ),
          /*
           * START event for touch 2:
           * {
           *   touch: 1,
           *   touches: [touch0, touch1],
           *   changed: [touch1]
           * }
           */
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 2f,
              locationY = 1f,
              time = GESTURE_START_TIME,
              pointerId = 1,
              touches =
                  listOf(
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 1f, GESTURE_START_TIME, 0),
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1),
                  ),
              changedTouches =
                  listOf(buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1)),
          ),
          /*
           * MOVE event for touch 1:
           * {
           *   touch: 0,
           *   touches: [touch0, touch1],
           *   changed: [touch0, touch1]
           * }
           * {
           *   touch: 1,
           *   touches: [touch0, touch1],
           *   changed: [touch0, touch1]
           * }
           */
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 1f,
              locationY = 2f,
              time = GESTURE_START_TIME,
              pointerId = 0,
              touches =
                  listOf(
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 2f, GESTURE_START_TIME, 0),
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1),
                  ),
              changedTouches =
                  listOf(
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 2f, GESTURE_START_TIME, 0),
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1),
                  ),
          ),
          buildGestureEvent(
              SURFACE_ID,
              TARGET_VIEW_ID,
              2f,
              1f,
              GESTURE_START_TIME,
              1,
              listOf(
                  buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 2f, GESTURE_START_TIME, 0),
                  buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1),
              ),
              listOf(
                  buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 2f, GESTURE_START_TIME, 0),
                  buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1),
              ),
          ),
          /*
           * CANCEL event:
           * {
           *   touch: 0,
           *   touches: [],
           *   changed: [touch0, touch1]
           * }
           * {
           *   touch: 1,
           *   touches: [],
           *   changed: [touch0, touch1]
           * }
           */
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 1f,
              locationY = 3f,
              time = GESTURE_START_TIME,
              pointerId = 0,
              touches = emptyList(),
              changedTouches =
                  listOf(
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 3f, GESTURE_START_TIME, 0),
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1),
                  ),
          ),
          buildGestureEvent(
              surfaceId = SURFACE_ID,
              viewTag = TARGET_VIEW_ID,
              locationX = 2f,
              locationY = 1f,
              time = GESTURE_START_TIME,
              pointerId = 1,
              touches = emptyList(),
              changedTouches =
                  listOf(
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 1f, 3f, GESTURE_START_TIME, 0),
                      buildGesture(SURFACE_ID, TARGET_VIEW_ID, 2f, 1f, GESTURE_START_TIME, 1),
                  ),
          ),
      )

  private lateinit var eventDispatcher: EventDispatcher
  private lateinit var eventEmitter: FabricEventEmitter
  private var reactChoreographerOriginal: ReactChoreographer? = null
  private lateinit var reactChoreographerMock: ReactChoreographer

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()

    val metrics = DisplayMetrics()
    metrics.xdpi = 1f
    metrics.ydpi = 1f
    metrics.density = 1f
    DisplayMetricsHolder.setScreenDisplayMetrics(metrics)

    val reactContext = ReactTestHelper.createTestReactApplicationContext()
    val uiQueueThread: MessageQueueThread = mock()
    whenever(uiQueueThread.isOnThread()).thenReturn(true)
    val queueConfig: ReactQueueConfiguration = mock()
    whenever(queueConfig.getUIQueueThread()).thenReturn(uiQueueThread)
    whenever(queueConfig.getNativeModulesQueueThread()).thenReturn(uiQueueThread)
    whenever(queueConfig.getJSQueueThread()).thenReturn(uiQueueThread)
    reactContext.initializeMessageQueueThreads(queueConfig)

    eventEmitter = mock()
    eventDispatcher = FabricEventDispatcher(reactContext, eventEmitter)

    // Ignore scheduled choreographer work
    reactChoreographerMock = mock()
    reactChoreographerOriginal = ReactChoreographer.overrideInstanceForTest(reactChoreographerMock)
  }

  @After
  fun tearDown() {
    ReactChoreographer.overrideInstanceForTest(reactChoreographerOriginal)
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun testFabric_startMoveEnd() {
    for (event in startMoveEndSequence) {
      eventDispatcher.dispatchEvent(event)
    }
    val argument = ArgumentCaptor.forClass(WritableMap::class.java)
    verify(eventEmitter, times(4))
        .receiveEvent(
            anyInt(),
            anyInt(),
            anyString(),
            anyBoolean(),
            anyInt(),
            argument.capture(),
            anyInt(),
            anyLong(),
        )
    assertThat(startMoveEndExpectedSequence).isEqualTo(argument.payloads())
  }

  @Test
  fun testFabric_startMoveCancel() {
    for (event in startMoveCancelSequence) {
      eventDispatcher.dispatchEvent(event)
    }
    val argument = ArgumentCaptor.forClass(WritableMap::class.java)
    verify(eventEmitter, times(6))
        .receiveEvent(
            anyInt(),
            anyInt(),
            anyString(),
            anyBoolean(),
            anyInt(),
            argument.capture(),
            anyInt(),
            anyLong(),
        )
    assertThat(startMoveCancelExpectedSequence).isEqualTo(argument.payloads())
  }

  @Test
  fun testFabric_immediateTouchEventBeat_flushesAfterStartAndEnd() {
    enableImmediateTouchEventBeat()
    val listener: BatchEventDispatchedListener = mock()
    eventDispatcher.addBatchEventDispatchedListener(listener)

    // START, MOVE, MOVE, END. The Choreographer is mocked, so frame callbacks never run and every
    // notification below comes from the posted flush.
    eventDispatcher.dispatchEvent(startMoveEndSequence[0])
    // The flush runs after the current UI-thread message, not inside dispatchEvent.
    verify(listener, never()).onBatchEventDispatched()
    idleMainLooper()
    verify(listener, times(1)).onBatchEventDispatched()

    eventDispatcher.dispatchEvent(startMoveEndSequence[1])
    eventDispatcher.dispatchEvent(startMoveEndSequence[2])
    idleMainLooper()
    verify(listener, times(1)).onBatchEventDispatched()

    eventDispatcher.dispatchEvent(startMoveEndSequence[3])
    idleMainLooper()
    verify(listener, times(2)).onBatchEventDispatched()
  }

  @Test
  fun testFabric_immediateTouchEventBeat_flushesAfterCancel() {
    enableImmediateTouchEventBeat()
    val listener: BatchEventDispatchedListener = mock()
    eventDispatcher.addBatchEventDispatchedListener(listener)

    // START, POINTER_DOWN (a START), MOVE, CANCEL.
    eventDispatcher.dispatchEvent(startMoveCancelSequence[0])
    eventDispatcher.dispatchEvent(startMoveCancelSequence[1])
    // Events dispatched in the same UI-thread message share one flush.
    idleMainLooper()
    verify(listener, times(1)).onBatchEventDispatched()

    eventDispatcher.dispatchEvent(startMoveCancelSequence[2])
    idleMainLooper()
    verify(listener, times(1)).onBatchEventDispatched()

    eventDispatcher.dispatchEvent(startMoveCancelSequence[3])
    idleMainLooper()
    verify(listener, times(2)).onBatchEventDispatched()
  }

  @Test
  fun testFabric_immediateTouchEventBeat_ignoresOtherEvents() {
    enableImmediateTouchEventBeat()
    val listener: BatchEventDispatchedListener = mock()
    eventDispatcher.addBatchEventDispatchedListener(listener)

    eventDispatcher.dispatchEvent(OtherEvent())
    idleMainLooper()
    verify(listener, never()).onBatchEventDispatched()
  }

  @Test
  fun testFabric_immediateTouchEventBeat_offByDefault() {
    val listener: BatchEventDispatchedListener = mock()
    eventDispatcher.addBatchEventDispatchedListener(listener)

    for (event in startMoveEndSequence) {
      eventDispatcher.dispatchEvent(event)
    }
    idleMainLooper()
    verify(listener, never()).onBatchEventDispatched()
  }

  @Test
  fun testFabric_immediateTouchEventBeat_sharesFlushWithEventsOfTheSameMessage() {
    enableImmediateTouchEventBeat()
    val listener: BatchEventDispatchedListener = mock()
    eventDispatcher.addBatchEventDispatchedListener(listener)

    // A touch start and the events dispatched after it for the same MotionEvent (for example its
    // pointer events) reach JS in one flush.
    eventDispatcher.dispatchEvent(startMoveEndSequence[0])
    eventDispatcher.dispatchEvent(OtherEvent())
    eventDispatcher.dispatchEvent(OtherEvent())
    idleMainLooper()
    verify(listener, times(1)).onBatchEventDispatched()
  }

  @Test
  fun testFabric_immediateTouchEventBeat_ignoresDispatchOffTheUiThread() {
    enableImmediateTouchEventBeat()
    val listener: BatchEventDispatchedListener = mock()
    eventDispatcher.addBatchEventDispatchedListener(listener)

    // reactContext is a mock, so the frame callback that dispatchEvent schedules through
    // runOnUiQueueThread never runs here; only an immediate flush could notify the listener.
    val thread = Thread { eventDispatcher.dispatchEvent(startMoveEndSequence[0]) }
    thread.start()
    thread.join()
    idleMainLooper()
    verify(listener, never()).onBatchEventDispatched()
  }

  @Test
  fun testFabric_immediateTouchEventBeat_skipsFlushWhilePaused() {
    enableImmediateTouchEventBeat()
    val listener: BatchEventDispatchedListener = mock()
    eventDispatcher.addBatchEventDispatchedListener(listener)

    (eventDispatcher as FabricEventDispatcher).onHostPause()
    eventDispatcher.dispatchEvent(startMoveEndSequence[0])
    idleMainLooper()
    verify(listener, never()).onBatchEventDispatched()

    (eventDispatcher as FabricEventDispatcher).onHostResume()
    eventDispatcher.dispatchEvent(startMoveEndSequence[3])
    idleMainLooper()
    verify(listener, times(1)).onBatchEventDispatched()
  }

  @Test
  fun testFabric_immediateTouchEventBeat_recoversFromThrowingListener() {
    enableImmediateTouchEventBeat()
    var calls = 0
    eventDispatcher.addBatchEventDispatchedListener(
        BatchEventDispatchedListener {
          calls++
          if (calls == 1) {
            throw IllegalStateException("listener failed")
          }
        }
    )

    eventDispatcher.dispatchEvent(startMoveEndSequence[0])
    try {
      idleMainLooper()
    } catch (e: IllegalStateException) {
      // The first flush throws; the next touch must still schedule a flush.
    }
    assertThat(calls).isEqualTo(1)
    eventDispatcher.dispatchEvent(startMoveEndSequence[3])
    idleMainLooper()
    assertThat(calls).isEqualTo(2)
  }

  @Test
  fun testFabric_immediateTouchEventBeat_worksWithIdleFrameCallbackFlag() {
    enableImmediateTouchEventBeat(disableIdleRearm = true)
    val listener: BatchEventDispatchedListener = mock()
    eventDispatcher.addBatchEventDispatchedListener(listener)

    eventDispatcher.dispatchEvent(startMoveEndSequence[0])
    idleMainLooper()
    verify(listener, times(1)).onBatchEventDispatched()

    // The one-shot frame callback that dispatchEvent armed still runs, and a later touch still
    // gets its own flush.
    val callback = argumentCaptor<Choreographer.FrameCallback>()
    verify(reactChoreographerMock, atLeastOnce())
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), callback.capture())
    callback.lastValue.doFrame(0)
    verify(listener, times(2)).onBatchEventDispatched()
    eventDispatcher.dispatchEvent(startMoveEndSequence[3])
    idleMainLooper()
    verify(listener, times(3)).onBatchEventDispatched()
  }

  @Test
  fun testFabric_immediateTouchEventBeat_passesTheTraversalSyncBarrier() {
    enableImmediateTouchEventBeat()
    val listener: BatchEventDispatchedListener = mock()
    eventDispatcher.addBatchEventDispatchedListener(listener)

    // A scheduled traversal holds a sync barrier on the UI thread until the frame runs. Only
    // asynchronous messages get past it, and the flush has to, or it would run after the frame.
    val queue = Looper.getMainLooper().queue
    val token = MessageQueue::class.java.getMethod("postSyncBarrier").invoke(queue) as Int
    try {
      eventDispatcher.dispatchEvent(startMoveEndSequence[0])
      idleMainLooper()
      verify(listener, times(1)).onBatchEventDispatched()
    } finally {
      MessageQueue::class
          .java
          .getMethod("removeSyncBarrier", Int::class.javaPrimitiveType)
          .invoke(queue, token)
    }
  }

  private fun enableImmediateTouchEventBeat(disableIdleRearm: Boolean = false) {
    // setUp() already read other flags, so a plain override() would throw.
    ReactNativeFeatureFlags.dangerouslyForceOverride(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enableImmediateTouchEventBeatAndroid(): Boolean = true

          override fun disableIdleEventDispatchFrameCallbackRearmAndroid(): Boolean =
              disableIdleRearm
        }
    )
  }

  private fun idleMainLooper() = shadowOf(Looper.getMainLooper()).idle()

  private class OtherEvent : Event<OtherEvent>(SURFACE_ID, TARGET_VIEW_ID) {
    override fun getEventName(): String = "topOther"
  }

  @Test
  fun testFabric_startPointerUpCancel() {
    for (event in startPointerMoveUpSequence) {
      eventDispatcher.dispatchEvent(event)
    }
    val argument = ArgumentCaptor.forClass(WritableMap::class.java)
    verify(eventEmitter, times(6))
        .receiveEvent(
            anyInt(),
            anyInt(),
            anyString(),
            anyBoolean(),
            anyInt(),
            argument.capture(),
            anyInt(),
            anyLong(),
        )
    assertThat(startPointerMoveUpExpectedSequence).isEqualTo(argument.payloads())
  }

  private fun createTouchEvent(
      gestureTime: Int,
      action: Int,
      pointerId: Int,
      pointerIds: IntArray,
      pointerCoords: Array<PointerCoords>,
  ): TouchEvent {
    touchEventCoalescingKeyHelper.addCoalescingKey(gestureTime.toLong())
    val shiftedAction = action or (pointerId shl MotionEvent.ACTION_POINTER_INDEX_SHIFT)
    return TouchEvent.obtain(
        SURFACE_ID,
        TARGET_VIEW_ID,
        getType(shiftedAction),
        MotionEvent.obtain(
            gestureTime.toLong(),
            gestureTime.toLong(),
            shiftedAction,
            pointerIds.size,
            pointerIds.toPointerProperties(),
            pointerCoords,
            0,
            0,
            0f,
            0f,
            0,
            0,
            0,
            0,
        ),
        gestureTime.toLong(),
        pointerCoords[0].x,
        pointerCoords[0].y,
        touchEventCoalescingKeyHelper,
    )
  }

  companion object {
    private const val SURFACE_ID = 121
    private const val TARGET_VIEW_ID = 42
    private const val GESTURE_START_TIME = 1

    private fun getType(action: Int): TouchEventType {
      when (action and MotionEvent.ACTION_POINTER_INDEX_MASK.inv()) {
        MotionEvent.ACTION_DOWN,
        MotionEvent.ACTION_POINTER_DOWN -> return TouchEventType.START
        MotionEvent.ACTION_UP,
        MotionEvent.ACTION_POINTER_UP -> return TouchEventType.END
        MotionEvent.ACTION_MOVE -> return TouchEventType.MOVE
        MotionEvent.ACTION_CANCEL -> return TouchEventType.CANCEL
      }
      return TouchEventType.START
    }

    private fun buildGestureEvent(
        surfaceId: Int,
        viewTag: Int,
        locationX: Float,
        locationY: Float,
        time: Int,
        pointerId: Int,
        touches: List<WritableMap>,
        changedTouches: List<WritableMap>,
    ): ReadableMap =
        buildGesture(surfaceId, viewTag, locationX, locationY, time, pointerId).apply {
          putArray("changedTouches", JavaOnlyArray.from(changedTouches))
          putArray("touches", JavaOnlyArray.from(touches))
        }

    private fun buildGesture(
        surfaceId: Int,
        viewTag: Int,
        locationX: Float,
        locationY: Float,
        time: Int,
        pointerId: Int,
    ): WritableMap =
        JavaOnlyMap().apply {
          putInt("targetSurface", surfaceId)
          putInt("target", viewTag)
          putDouble("locationX", locationX.toDouble())
          putDouble("locationY", locationY.toDouble())
          putDouble("pageX", locationX.toDouble())
          putDouble("pageY", locationY.toDouble())
          putDouble("identifier", pointerId.toDouble())
          putDouble("timestamp", time.toDouble())
        }

    private fun pointerCoords(x: Float, y: Float): PointerCoords =
        PointerCoords().apply {
          this.x = x
          this.y = y
        }
  }
}

/** The contents of the captured payloads, which are shadowed native maps. */
private fun ArgumentCaptor<WritableMap>.payloads(): List<JavaOnlyMap> =
    allValues.map { Shadow.extract<ShadowNativeMap>(it).backingMap }

private fun IntArray.toPointerProperties(): Array<PointerProperties> =
    this.map { PointerProperties().apply { id = it } }.toTypedArray()
