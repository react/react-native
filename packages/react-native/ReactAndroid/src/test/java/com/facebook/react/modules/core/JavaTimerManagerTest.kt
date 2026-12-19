/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.core

import android.app.Activity
import android.content.Context
import android.os.Looper
import android.view.Choreographer
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.common.LifecycleState
import com.facebook.react.common.SystemClock
import com.facebook.react.devsupport.interfaces.DevSupportManager
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.testutils.shadows.ShadowArguments
import java.time.Duration
import java.util.PriorityQueue
import java.util.Random
import java.util.concurrent.Callable
import java.util.concurrent.Executors
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.Mockito.mockStatic
import org.mockito.Mockito.withSettings
import org.mockito.kotlin.any
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.atLeastOnce
import org.mockito.kotlin.clearInvocations
import org.mockito.kotlin.doAnswer
import org.mockito.kotlin.doReturn
import org.mockito.kotlin.eq
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.times
import org.mockito.kotlin.verify
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.shadows.ShadowDisplay
import org.robolectric.shadows.ShadowSystemClock

@Config(shadows = [ShadowArguments::class])
@RunWith(RobolectricTestRunner::class)
class JavaTimerManagerTest {
  private lateinit var reactChoreographer: ReactChoreographer
  private lateinit var timerExecutor: JavaScriptTimerExecutor

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    reactChoreographer = mock()
    timerExecutor = mock()
  }

  @After
  fun tearDown() {
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  private fun newTimerManager(
      keepTimersRunningWhileHostPaused: Boolean,
      reactApplicationContext: ReactApplicationContext = mock(),
      scheduleTimersFrameCallbackByDueTime: Boolean = false,
  ): JavaTimerManager {
    ReactNativeFeatureFlags.dangerouslyReset()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun keepTimersRunningWhileHostPausedAndroid(): Boolean =
              keepTimersRunningWhileHostPaused

          override fun scheduleTimersFrameCallbackByDueTimeAndroid(): Boolean =
              scheduleTimersFrameCallbackByDueTime
        }
    )
    val timerManager =
        JavaTimerManager(
            reactApplicationContext,
            timerExecutor,
            reactChoreographer,
            mock<DevSupportManager>(),
        )
    shadowOf(Looper.getMainLooper()).idle()
    return timerManager
  }

  private fun postedTimerCallback(): Choreographer.FrameCallback {
    val captor = argumentCaptor<Choreographer.FrameCallback>()
    verify(reactChoreographer)
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), captor.capture())
    return captor.firstValue
  }

  @Test
  fun `timers run from creation, survive host pause, and stop on instance destroy`() {
    val timerManager = newTimerManager(keepTimersRunningWhileHostPaused = true)
    timerManager.onHostPause()
    timerManager.createTimer(timerId = 1, delay = 0, repeat = false)

    val frameCallback = postedTimerCallback()
    frameCallback.doFrame(Long.MAX_VALUE)
    verify(timerExecutor).callTimers(any())

    timerManager.onInstanceDestroy()
    timerManager.createTimer(timerId = 2, delay = 0, repeat = false)
    frameCallback.doFrame(Long.MAX_VALUE)
    verify(timerExecutor).callTimers(any())
  }

  @Test
  fun `instance destroy stops timers even while a headless task is active`() {
    for (keepTimersRunningWhileHostPaused in listOf(true, false)) {
      reactChoreographer = mock()
      timerExecutor = mock()
      val timerManager = newTimerManager(keepTimersRunningWhileHostPaused)
      timerManager.onHeadlessJsTaskStart(taskId = 1)
      val frameCallback = postedTimerCallback()

      timerManager.onInstanceDestroy()
      timerManager.createTimer(timerId = 1, delay = 0, repeat = false)
      frameCallback.doFrame(Long.MAX_VALUE)

      verify(timerExecutor, never()).callTimers(any())
      verify(reactChoreographer, times(1))
          .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
    }
  }

  @Test
  fun `a headless task starting after instance destroy does not run timers`() {
    for (keepTimersRunningWhileHostPaused in listOf(true, false)) {
      reactChoreographer = mock()
      timerExecutor = mock()
      val timerManager = newTimerManager(keepTimersRunningWhileHostPaused)
      timerManager.createTimer(timerId = 1, delay = 0, repeat = false)

      timerManager.onInstanceDestroy()
      timerManager.onHeadlessJsTaskStart(taskId = 1)
      val captor = argumentCaptor<Choreographer.FrameCallback>()
      verify(reactChoreographer, atLeastOnce())
          .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), captor.capture())
      clearInvocations(reactChoreographer)
      captor.lastValue.doFrame(Long.MAX_VALUE)

      verify(timerExecutor, never()).callTimers(any())
      verify(reactChoreographer, never())
          .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
    }
  }

  @Test
  fun `with the flag, timers stop while no activity of the app is resumed`() {
    val timerManager =
        newTimerManager(
            keepTimersRunningWhileHostPaused = true,
            reactApplicationContext =
                mock { on { applicationContext } doReturn RuntimeEnvironment.getApplication() },
        )
    val activity = Robolectric.buildActivity(Activity::class.java).create().start().resume()
    timerManager.onHostPause()
    val frameCallback = postedTimerCallback()

    activity.pause()
    timerManager.createTimer(timerId = 1, delay = 0, repeat = false)
    frameCallback.doFrame(Long.MAX_VALUE)
    verify(timerExecutor, never()).callTimers(any())

    activity.resume()
    verify(reactChoreographer, times(2))
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))
    frameCallback.doFrame(Long.MAX_VALUE)
    verify(timerExecutor).callTimers(any())
  }

  @Test
  fun `with the flag, a pause of an activity resumed before the manager does not stop timers while another one is resumed`() {
    val activityA = Robolectric.buildActivity(Activity::class.java).create().start().resume()
    val timerManager =
        newTimerManager(
            keepTimersRunningWhileHostPaused = true,
            reactApplicationContext =
                mock { on { applicationContext } doReturn RuntimeEnvironment.getApplication() },
        )
    val frameCallback = postedTimerCallback()

    // Both resumed, e.g. side by side in multi-window.
    Robolectric.buildActivity(Activity::class.java).create().start().resume()
    activityA.pause()
    timerManager.createTimer(timerId = 1, delay = 0, repeat = false)
    frameCallback.doFrame(Long.MAX_VALUE)
    verify(timerExecutor).callTimers(any())
  }

  @Test
  fun `with the flag, the React host's resumed activity counts while another one resumed before the manager pauses`() {
    val reactActivity = Robolectric.buildActivity(Activity::class.java).create().start().resume()
    val otherActivity = Robolectric.buildActivity(Activity::class.java).create().start().resume()
    val timerManager =
        newTimerManager(
            keepTimersRunningWhileHostPaused = true,
            reactApplicationContext =
                mock {
                  on { applicationContext } doReturn RuntimeEnvironment.getApplication()
                  on { lifecycleState } doReturn LifecycleState.RESUMED
                  on { currentActivity } doReturn reactActivity.get()
                },
        )
    val frameCallback = postedTimerCallback()

    // Both resumed, e.g. side by side in multi-window.
    otherActivity.pause()
    timerManager.createTimer(timerId = 1, delay = 0, repeat = false)
    frameCallback.doFrame(Long.MAX_VALUE)
    verify(timerExecutor).callTimers(any())
  }

  @Test
  fun `with the flag, a paused React host's activity does not count`() {
    // The React activity is stopped under another activity when the manager is created.
    val reactActivity = Robolectric.buildActivity(Activity::class.java).create().start().resume()
    val nativeActivity = Robolectric.buildActivity(Activity::class.java).create().start()
    reactActivity.pause().stop()
    nativeActivity.resume()
    val timerManager =
        newTimerManager(
            keepTimersRunningWhileHostPaused = true,
            reactApplicationContext =
                mock {
                  on { applicationContext } doReturn RuntimeEnvironment.getApplication()
                  on { lifecycleState } doReturn LifecycleState.BEFORE_RESUME
                  on { currentActivity } doReturn reactActivity.get()
                },
        )
    val frameCallback = postedTimerCallback()

    nativeActivity.pause()
    timerManager.createTimer(timerId = 1, delay = 0, repeat = false)
    frameCallback.doFrame(Long.MAX_VALUE)
    verify(timerExecutor, never()).callTimers(any())
  }

  @Test
  fun `timers wait for host resume without the flag`() {
    newTimerManager(keepTimersRunningWhileHostPaused = false)

    verify(reactChoreographer, never())
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
  }

  private fun withDueTimeScheduling(test: (JavaTimerManager, Choreographer.FrameCallback) -> Unit) {
    mockStatic(SystemClock::class.java).use { clock ->
      // Timer target times follow the looper's clock, which idleFor advances.
      clock
          .`when`<Long> { SystemClock.nanoTime() }
          .thenAnswer { android.os.SystemClock.uptimeMillis() * 1_000_000 }
      val timerManager =
          newTimerManager(
              keepTimersRunningWhileHostPaused = false,
              scheduleTimersFrameCallbackByDueTime = true,
          )
      timerManager.onHostResume()
      test(timerManager, postedTimerCallback())
    }
  }

  private fun frameNow(): Long = android.os.SystemClock.uptimeMillis() * 1_000_000

  private fun advanceBy(ms: Long) {
    shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(ms))
  }

  private fun verifyTimerFramePosts(count: Int) {
    verify(reactChoreographer, times(count))
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
  }

  @Test
  fun `without due-time scheduling, the frame callback is re-posted every frame`() {
    val timerManager = newTimerManager(keepTimersRunningWhileHostPaused = false)
    timerManager.onHostResume()

    postedTimerCallback().doFrame(frameNow())

    verifyTimerFramePosts(2)
  }

  @Test
  fun `with due-time scheduling, no timers post nothing`() = withDueTimeScheduling { _, frame ->
    frame.doFrame(frameNow())
    advanceBy(10_000)

    verifyTimerFramePosts(1)
  }

  @Test
  fun `with due-time scheduling, a far timer gets one wake-up shortly before it is due`() =
      withDueTimeScheduling { timerManager, frame ->
        timerManager.createTimer(timerId = 1, delay = 1000, repeat = false)
        shadowOf(Looper.getMainLooper()).idle()
        frame.doFrame(frameNow())
        advanceBy(1000 - 34 - 1)
        verifyTimerFramePosts(1)

        advanceBy(1)
        verifyTimerFramePosts(2)

        advanceBy(34)
        frame.doFrame(frameNow() + 1_000_000)
        verify(timerExecutor).callTimers(any())
      }

  @Test
  fun `with due-time scheduling, a timer due within two frames keeps the frame callback posted`() =
      withDueTimeScheduling { timerManager, frame ->
        timerManager.createTimer(timerId = 1, delay = 30, repeat = false)
        frame.doFrame(frameNow())

        verifyTimerFramePosts(2)
      }

  @Test
  fun `with due-time scheduling, creating an earlier timer re-aims the wake-up`() =
      withDueTimeScheduling { timerManager, frame ->
        timerManager.createTimer(timerId = 1, delay = 1000, repeat = false)
        frame.doFrame(frameNow())

        timerManager.createTimer(timerId = 2, delay = 100, repeat = false)
        advanceBy(100 - 34)

        verifyTimerFramePosts(2)
      }

  @Test
  fun `with due-time scheduling, deleting the earliest timer re-aims the wake-up`() =
      withDueTimeScheduling { timerManager, frame ->
        timerManager.createTimer(timerId = 1, delay = 100, repeat = false)
        timerManager.createTimer(timerId = 2, delay = 1000, repeat = false)
        frame.doFrame(frameNow())

        timerManager.deleteTimer(timerId = 1)
        advanceBy(100)
        verifyTimerFramePosts(1)

        advanceBy(1000 - 34 - 100)
        verifyTimerFramePosts(2)
      }

  @Test
  fun `with due-time scheduling, host pause cancels the wake-up`() =
      withDueTimeScheduling { timerManager, frame ->
        timerManager.createTimer(timerId = 1, delay = 1000, repeat = false)
        frame.doFrame(frameNow())

        timerManager.onHostPause()
        advanceBy(2000)

        verifyTimerFramePosts(1)
      }

  /**
   * Runs one seeded random sequence of timer operations, frames and lifecycle changes, and returns
   * the timer ids called on each frame. With due-time scheduling it also checks after every step
   * that the frame callback is posted or exactly one wake-up is aimed at the earliest timer, and
   * that the Choreographer is only used on the UI thread. Frames tick at [refreshRate], which the
   * display reports, and the UI thread is sometimes busy for up to 1.9 frame periods, delaying
   * wake-ups and frames.
   */
  private fun runSequence(seed: Long, dueTime: Boolean, refreshRate: Float): List<String> {
    val posted = mutableListOf<Choreographer.FrameCallback>()
    // Stub-only mocks: millions of frames would otherwise be recorded.
    reactChoreographer =
        mock(stubOnly = true) {
          on {
            postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
          } doAnswer
              {
                assertThat(Looper.myLooper()).isEqualTo(Looper.getMainLooper())
                posted.add(it.getArgument(1))
                Unit
              }
          on {
            removeFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
          } doAnswer
              {
                assertThat(Looper.myLooper()).isEqualTo(Looper.getMainLooper())
                posted.remove(it.getArgument<Choreographer.FrameCallback>(1))
                Unit
              }
        }
    val called = mutableListOf<String>()
    var frame = 0
    timerExecutor =
        mock(stubOnly = true) {
          on { callTimers(any()) } doAnswer
              {
                val ids = it.getArgument<com.facebook.react.bridge.WritableArray>(0).toArrayList()
                called.add("$frame:${ids.map { id -> (id as Number).toInt() }.sorted()}")
                Unit
              }
        }
    val timerManager =
        newTimerManager(
            keepTimersRunningWhileHostPaused = false,
            reactApplicationContext = displayContext(refreshRate),
            scheduleTimersFrameCallbackByDueTime = dueTime,
        )
    val looper = shadowOf(Looper.getMainLooper())
    val framePeriodNanos = (1_000_000_000 / refreshRate).toLong()
    val timersField = JavaTimerManager::class.java.getDeclaredField("timers")
    timersField.isAccessible = true
    fun earliestTarget(): Long? =
        (timersField.get(timerManager) as PriorityQueue<*>).peek()?.let { timer ->
          timer.javaClass
              .getDeclaredField("targetTime")
              .apply { isAccessible = true }
              .getLong(timer)
        }

    val random = Random(seed)
    val startMs = android.os.SystemClock.uptimeMillis()
    var paused = false
    var tasksRunning = false
    val ids = mutableListOf<Int>()
    var nextId = 1

    fun checkInvariant(step: String) {
      if (!dueTime) return
      val earliest = earliestTarget()
      val wakeUp = looper.nextScheduledTaskTime.takeIf { it != Duration.ZERO }?.toMillis()
      val stopped = paused && !tasksRunning
      val context = "seed $seed, $step"
      if (stopped || earliest == null) {
        assertThat(wakeUp).describedAs("no wake-up: $context").isNull()
        if (stopped) assertThat(posted).describedAs("no frame callback: $context").isEmpty()
      } else if (posted.isEmpty()) {
        assertThat(wakeUp)
            .describedAs("wake-up aimed at the earliest timer: $context")
            .isEqualTo(earliest - TIMER_FRAME_WINDOW_MS.getValue(refreshRate))
      } else {
        assertThat(wakeUp).describedAs("no wake-up while posted: $context").isNull()
      }
    }

    fun frameNanos(frame: Int) = startMs * 1_000_000 + frame * framePeriodNanos

    fun tick() {
      frame++
      val frameNanos = frameNanos(frame)
      looper.idleFor(
          Duration.ofMillis(
              maxOf(0, frameNanos / 1_000_000 - android.os.SystemClock.uptimeMillis())
          )
      )
      val callbacks = posted.toList()
      posted.clear()
      callbacks.forEach { it.doFrame(frameNanos) }
      looper.idle()
      checkInvariant("frame $frame")
    }

    timerManager.onHostResume()
    looper.idle()
    repeat(40) { step ->
      // Operations land somewhere inside the current frame.
      looper.idleFor(Duration.ofMillis(random.nextInt(16).toLong()))
      val roll = random.nextInt(100)
      when {
        roll < 30 -> {
          val delay =
              if (random.nextBoolean()) random.nextInt(200).toLong()
              else random.nextInt(5001).toLong()
          val id = nextId++
          ids.add(id)
          jsThread { timerManager.createTimer(id, delay, repeat = random.nextInt(4) == 0) }
        }
        roll < 40 ->
            if (ids.isNotEmpty()) {
              val id = ids.removeAt(random.nextInt(ids.size))
              jsThread { timerManager.deleteTimer(id) }
            }
        roll < 48 ->
            if (paused) {
              paused = false
              timerManager.onHostResume()
            } else {
              paused = true
              timerManager.onHostPause()
            }
        roll < 54 ->
            if (tasksRunning) {
              tasksRunning = false
              timerManager.onHeadlessJsTaskFinish(1)
            } else {
              tasksRunning = true
              timerManager.onHeadlessJsTaskStart(1)
            }
        roll < 64 -> {
          // The UI thread is busy: nothing runs until it is done. A frame callback posted before
          // then runs once afterwards, for the last frame that began meanwhile; one posted
          // afterwards waits for the next frame.
          val requested = posted.toList()
          posted.clear()
          ShadowSystemClock.advanceBy(
              Duration.ofMillis(1L + random.nextInt((1.9 * framePeriodNanos / 1_000_000).toInt()))
          )
          looper.idle()
          val lastFrame =
              ((android.os.SystemClock.uptimeMillis() * 1_000_000 - startMs * 1_000_000) /
                      framePeriodNanos)
                  .toInt()
          if (lastFrame > frame) {
            frame = lastFrame
            requested.forEach { it.doFrame(frameNanos(frame)) }
          } else {
            posted.addAll(0, requested)
          }
        }
        else -> Unit
      }
      looper.idle()
      checkInvariant("step $step (roll $roll)")
      val frames = if (roll >= 95) 60 + random.nextInt(120) else 1 + random.nextInt(30)
      repeat(frames) { tick() }
    }
    timerManager.onInstanceDestroy()
    looper.idle()
    return called
  }

  // Runs [block] on a separate thread standing in for the JS thread, with the same fake clock.
  private fun jsThread(block: () -> Unit) {
    jsExecutor.submit(Callable { block() }).get()
  }

  private val jsExecutor by lazy { Executors.newSingleThreadExecutor() }

  @Test
  fun `with due-time scheduling, timers fire on the same frames as without it`() {
    mockStatic(SystemClock::class.java, withSettings().stubOnly()).use { clock ->
      clock
          .`when`<Long> { SystemClock.nanoTime() }
          .thenAnswer { android.os.SystemClock.uptimeMillis() * 1_000_000 }
      val jsClock =
          jsExecutor
              .submit(
                  Callable {
                    mockStatic(SystemClock::class.java, withSettings().stubOnly()).also {
                      it.`when`<Long> { SystemClock.nanoTime() }
                          .thenAnswer { android.os.SystemClock.uptimeMillis() * 1_000_000 }
                    }
                  }
              )
              .get()
      try {
        for (refreshRate in TIMER_FRAME_WINDOW_MS.keys) {
          for (seed in 1L..SEQUENCES) {
            // Whole milliseconds, so both runs see the same frame times.
            shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(1000))
            val expected = runSequence(seed, dueTime = false, refreshRate)
            shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(1000))
            val actual = runSequence(seed, dueTime = true, refreshRate)
            assertThat(actual)
                .describedAs("timers called per frame, seed $seed at $refreshRate Hz")
                .isEqualTo(expected)
          }
        }
      } finally {
        jsExecutor.submit { jsClock.close() }.get()
        jsExecutor.shutdown()
      }
    }
  }

  // A context whose display reports [refreshRate].
  private fun displayContext(refreshRate: Float): ReactApplicationContext {
    shadowOf(ShadowDisplay.getDefaultDisplay()).setRefreshRate(refreshRate)
    val displayManager =
        RuntimeEnvironment.getApplication().getSystemService(Context.DISPLAY_SERVICE)
    return mock { on { getSystemService(Context.DISPLAY_SERVICE) } doReturn displayManager }
  }

  @Test
  fun `with due-time scheduling, the wake-up is aimed two frame periods before the timer`() {
    mockStatic(SystemClock::class.java).use { clock ->
      clock
          .`when`<Long> { SystemClock.nanoTime() }
          .thenAnswer { android.os.SystemClock.uptimeMillis() * 1_000_000 }
      for ((refreshRate, window) in TIMER_FRAME_WINDOW_MS) {
        reactChoreographer = mock()
        val timerManager =
            newTimerManager(
                keepTimersRunningWhileHostPaused = false,
                reactApplicationContext = displayContext(refreshRate),
                scheduleTimersFrameCallbackByDueTime = true,
            )
        timerManager.onHostResume()
        val start = android.os.SystemClock.uptimeMillis()
        timerManager.createTimer(timerId = 1, delay = 1000, repeat = false)
        postedTimerCallback().doFrame(start * 1_000_000)
        shadowOf(Looper.getMainLooper()).idle()

        assertThat(shadowOf(Looper.getMainLooper()).nextScheduledTaskTime.toMillis())
            .describedAs("at $refreshRate Hz")
            .isEqualTo(start + 1000 - window)
        timerManager.onInstanceDestroy()
        shadowOf(Looper.getMainLooper()).idle()
      }
    }
  }

  private companion object {
    const val SEQUENCES = 1000L

    // Display refresh rate (Hz) to the expected wake-up window: two frame periods, rounded up.
    val TIMER_FRAME_WINDOW_MS = mapOf(60f to 34L, 90f to 23L, 120f to 17L, 30f to 67L)
  }
}
