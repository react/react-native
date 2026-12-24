/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.core

import android.app.Activity
import android.os.Looper
import android.view.Choreographer
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.WritableArray
import com.facebook.react.common.LifecycleState
import com.facebook.react.common.SystemClock
import com.facebook.react.common.SystemClock.nanoTime
import com.facebook.react.devsupport.interfaces.DevSupportManager
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.testutils.shadows.ShadowArguments
import java.util.concurrent.TimeUnit
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.Mockito.mockStatic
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
import org.mockito.kotlin.whenever
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config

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
      enableIdleTimerStop: Boolean = false,
      enableTimerSleep: Boolean = false,
  ): JavaTimerManager {
    ReactNativeFeatureFlags.dangerouslyReset()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enableIdleTimerStopAndroid(): Boolean = enableIdleTimerStop

          override fun enableTimerSleepAndroid(): Boolean = enableTimerSleep

          override fun keepTimersRunningWhileHostPausedAndroid(): Boolean =
              keepTimersRunningWhileHostPaused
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

  @Test
  fun `empty timer queue keeps frame polling when idle timer stop is disabled`() {
    val timerManager = newTimerManager(keepTimersRunningWhileHostPaused = false)
    timerManager.onHostResume()
    val frameCallback = postedTimerCallback()
    clearInvocations(reactChoreographer)

    frameCallback.doFrame(1_000_000_000L)
    verify(reactChoreographer, times(1))
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))
  }

  @Test
  fun `empty timer queue stops vsync polling and createTimer rearms`() {
    val timerManager =
        newTimerManager(keepTimersRunningWhileHostPaused = false, enableIdleTimerStop = true)
    timerManager.onHostResume()
    val frameCallback = postedTimerCallback()
    clearInvocations(reactChoreographer)

    // Empty queue: doFrame must not re-post Choreographer.
    frameCallback.doFrame(1_000_000_000L)
    verify(reactChoreographer, never())
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())

    // Creating a new timer immediately re-arms Choreographer on the UI thread.
    timerManager.createTimer(timerId = 42, delay = 0, repeat = false)
    shadowOf(Looper.getMainLooper()).idle()
    verify(reactChoreographer, times(1))
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))
  }

  @Test
  fun `firing the last timer keeps polling until the next quiet frame`() {
    val timerManager =
        newTimerManager(keepTimersRunningWhileHostPaused = false, enableIdleTimerStop = true)
    timerManager.onHostResume()
    val frameCallback = postedTimerCallback()
    timerManager.createTimer(timerId = 1, delay = 0, repeat = false)
    shadowOf(Looper.getMainLooper()).idle()
    clearInvocations(reactChoreographer)

    val firstFrameTime = nanoTime() + 16_000_000L
    frameCallback.doFrame(firstFrameTime)
    verify(timerExecutor).callTimers(any())
    verify(reactChoreographer)
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))

    clearInvocations(reactChoreographer)
    frameCallback.doFrame(firstFrameTime + 16_000_000L)
    verify(reactChoreographer, never())
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
  }

  @Test
  fun `a future timer retains frame polling until deleted`() {
    val timerManager =
        newTimerManager(keepTimersRunningWhileHostPaused = false, enableIdleTimerStop = true)
    timerManager.onHostResume()
    val frameCallback = postedTimerCallback()
    timerManager.createTimer(timerId = 1, delay = 1_000, repeat = false)
    clearInvocations(reactChoreographer)

    frameCallback.doFrame(nanoTime())
    verify(reactChoreographer, times(1))
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))

    clearInvocations(reactChoreographer)
    timerManager.deleteTimer(1)
    frameCallback.doFrame(nanoTime())
    verify(reactChoreographer, never())
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
  }

  @Test
  fun `createTimer does not rearm Choreographer if host pauses before UI runnable runs`() {
    val timerManager =
        newTimerManager(keepTimersRunningWhileHostPaused = false, enableIdleTimerStop = true)
    timerManager.onHostResume()
    val frameCallback = postedTimerCallback()
    clearInvocations(reactChoreographer)

    frameCallback.doFrame(1_000_000_000L)
    timerManager.createTimer(timerId = 1, delay = 0, repeat = false)
    timerManager.onHostPause()
    shadowOf(Looper.getMainLooper()).idle()

    verify(reactChoreographer, never())
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
  }

  @Test
  fun `headless task timers restart polling while the host is paused`() {
    val timerManager =
        newTimerManager(keepTimersRunningWhileHostPaused = false, enableIdleTimerStop = true)
    timerManager.onHeadlessJsTaskStart(taskId = 1)
    val frameCallback = postedTimerCallback()
    clearInvocations(reactChoreographer)

    // Empty queue: polling stops even though a task is running.
    frameCallback.doFrame(nanoTime())
    verify(reactChoreographer, never())
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())

    // A second task doesn't restart polling itself; its first timer does.
    timerManager.onHeadlessJsTaskStart(taskId = 2)
    verify(reactChoreographer, never())
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
    timerManager.createTimer(timerId = 1, delay = 0, repeat = false)
    shadowOf(Looper.getMainLooper()).idle()
    verify(reactChoreographer)
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))
    frameCallback.doFrame(Long.MAX_VALUE)
    verify(timerExecutor).callTimers(any())
  }

  @Test
  fun `with keepTimersRunningWhileHostPausedAndroid, an empty queue restarts polling while the host is paused, until the app is backgrounded`() {
    val timerManager =
        newTimerManager(
            keepTimersRunningWhileHostPaused = true,
            reactApplicationContext =
                mock { on { applicationContext } doReturn RuntimeEnvironment.getApplication() },
            enableIdleTimerStop = true,
        )
    val activity = Robolectric.buildActivity(Activity::class.java).create().start().resume()
    timerManager.onHostPause()
    val frameCallback = postedTimerCallback()
    frameCallback.doFrame(nanoTime())
    clearInvocations(reactChoreographer)

    // Host paused, but an activity of the app is resumed: the first timer restarts polling.
    timerManager.createTimer(timerId = 1, delay = 0, repeat = false)
    shadowOf(Looper.getMainLooper()).idle()
    verify(reactChoreographer)
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))
    frameCallback.doFrame(Long.MAX_VALUE)
    verify(timerExecutor).callTimers(any())

    // No activity resumed: a new timer waits until one resumes.
    activity.pause()
    clearInvocations(reactChoreographer, timerExecutor)
    timerManager.createTimer(timerId = 2, delay = 0, repeat = false)
    shadowOf(Looper.getMainLooper()).idle()
    verify(reactChoreographer, never())
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())

    activity.resume()
    verify(reactChoreographer)
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))
    frameCallback.doFrame(Long.MAX_VALUE)
    verify(timerExecutor).callTimers(any())
  }

  @Test
  fun `a distant timer keeps frame polling when timer sleep is disabled`() {
    val timerManager = newTimerManager(keepTimersRunningWhileHostPaused = false)
    timerManager.onHostResume()
    val frameCallback = postedTimerCallback()
    timerManager.createTimer(timerId = 1, delay = 5_000, repeat = false)
    shadowOf(Looper.getMainLooper()).idle()
    clearInvocations(reactChoreographer)

    frameCallback.doFrame(nanoTime())
    verify(reactChoreographer)
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))
    verify(timerExecutor, never()).callTimers(any())
  }

  @Test
  fun `a long repeat cannot be drained twice in one frame`() {
    mockStatic(SystemClock::class.java).use { clock ->
      val nowNanos = 1_000_000_000_000L
      clock.`when`<Long> { SystemClock.nanoTime() }.thenReturn(nowNanos)
      val manager = newTimerManager(false, enableTimerSleep = true)
      manager.onHostResume()
      val frame = postedTimerCallback()
      val delayMs = Int.MAX_VALUE.toLong() + 1L
      manager.createTimer(timerId = 7, delay = delayMs, repeat = true)

      // Fail on the second push instead of hanging the test if the interval wraps negative.
      val batch = mock<WritableArray>()
      var pushed = false
      doAnswer {
            check(!pushed) { "Repeat was still due after reinsertion" }
            pushed = true
            Unit
          }
          .whenever(batch)
          .pushInt(any())
      mockStatic(Arguments::class.java).use { arguments ->
        arguments.`when`<WritableArray> { Arguments.createArray() }.thenReturn(batch)
        check(Arguments.createArray() === batch)
        val deadline = nowNanos + TimeUnit.MILLISECONDS.toNanos(delayMs)
        frame.doFrame(deadline)
        verify(timerExecutor, never()).callTimers(any())
        frame.doFrame(deadline + 1_000_000L)
        verify(batch).pushInt(7)
        verify(timerExecutor).callTimers(batch)
      }
      manager.onInstanceDestroy()
    }
  }

  @Test
  fun `a sleeping repeat keeps its full interval after the first wake`() {
    mockStatic(SystemClock::class.java).use { clock ->
      var nowNanos = 1_000_000_000_000L
      clock.`when`<Long> { SystemClock.nanoTime() }.thenAnswer { nowNanos }
      val looper = shadowOf(Looper.getMainLooper())
      fun advance(ms: Long) {
        nowNanos += TimeUnit.MILLISECONDS.toNanos(ms)
        looper.idleFor(ms, TimeUnit.MILLISECONDS)
      }
      val manager = newTimerManager(false, enableTimerSleep = true)
      manager.onHostResume()
      val frame = postedTimerCallback()
      val delayMs = (1L shl 32) + 16L
      manager.createTimer(timerId = 7, delay = delayMs, repeat = true)
      frame.doFrame(nowNanos)
      advance(delayMs)
      verify(timerExecutor).callTimers(any())
      clearInvocations(timerExecutor)

      // Narrowing to Int would have rescheduled this timer after only 16 ms.
      advance(17L)
      frame.doFrame(nowNanos)
      verify(timerExecutor, never()).callTimers(any())
      advance(delayMs - 18L)
      verify(timerExecutor, never()).callTimers(any())
      advance(1L)
      val fired = argumentCaptor<WritableArray>()
      verify(timerExecutor).callTimers(fired.capture())
      assertEquals(1, fired.firstValue.size())
      assertEquals(7, fired.firstValue.getInt(0))
      manager.deleteTimer(7)
      manager.onInstanceDestroy()
    }
  }

  @Test
  fun `a new timer sleeps only when more than one second remains`() {
    mockStatic(SystemClock::class.java).use { clock ->
      var nowNanos = 1_000_000_000_000L
      clock.`when`<Long> { SystemClock.nanoTime() }.thenAnswer { nowNanos }
      val looper = shadowOf(Looper.getMainLooper())
      for (delayMs in listOf(999L, 1_000L, 1_001L)) {
        clearInvocations(reactChoreographer, timerExecutor)
        val manager = newTimerManager(false, enableTimerSleep = true)
        manager.onHostResume()
        val frameCallback = postedTimerCallback()
        manager.createTimer(timerId = 1, delay = delayMs, repeat = false)
        looper.idle()
        clearInvocations(reactChoreographer)

        frameCallback.doFrame(nowNanos)
        val shouldSleep = delayMs > 1_000L
        verify(reactChoreographer, times(if (shouldSleep) 0 else 1))
            .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))

        nowNanos += TimeUnit.MILLISECONDS.toNanos(delayMs - 1)
        looper.idleFor(delayMs - 1, TimeUnit.MILLISECONDS)
        verify(timerExecutor, never()).callTimers(any())

        nowNanos += 1_000_000L
        looper.idleFor(1L, TimeUnit.MILLISECONDS)
        if (!shouldSleep) {
          frameCallback.doFrame(nowNanos)
          verify(timerExecutor, never()).callTimers(any())
          nowNanos += 1_000_000L
          frameCallback.doFrame(nowNanos)
        }
        verify(timerExecutor).callTimers(any())
        manager.onInstanceDestroy()
      }
    }
  }

  @Test
  fun `timer sleep gates Handler delivery independently of empty queue stopping`() {
    for (enableIdleTimerStop in listOf(false, true)) {
      for (enableTimerSleep in listOf(false, true)) {
        reactChoreographer = mock()
        timerExecutor = mock()
        mockStatic(SystemClock::class.java).use { clock ->
          var nowNanos = 1_000_000_000_000L
          clock.`when`<Long> { SystemClock.nanoTime() }.thenAnswer { nowNanos }
          val manager =
              newTimerManager(
                  keepTimersRunningWhileHostPaused = false,
                  enableIdleTimerStop = enableIdleTimerStop,
                  enableTimerSleep = enableTimerSleep,
              )
          val looper = shadowOf(Looper.getMainLooper())
          manager.onHostResume()
          val frameCallback = postedTimerCallback()
          manager.createTimer(timerId = 1, delay = 5_000, repeat = false)
          looper.idle()
          clearInvocations(reactChoreographer)

          frameCallback.doFrame(nowNanos)
          verify(reactChoreographer, times(if (enableTimerSleep) 0 else 1))
              .postFrameCallback(
                  eq(ReactChoreographer.CallbackType.TIMERS_EVENTS),
                  eq(frameCallback),
              )

          nowNanos += 5_000_000_000L
          looper.idleFor(5_000L, TimeUnit.MILLISECONDS)
          verify(timerExecutor, times(if (enableTimerSleep) 1 else 0)).callTimers(any())
          if (!enableTimerSleep) {
            // A normal frame still uses a strict deadline even when the idle flag is on.
            frameCallback.doFrame(nowNanos)
            verify(timerExecutor, never()).callTimers(any())
            frameCallback.doFrame(nowNanos + 1_000_000L)
            verify(timerExecutor).callTimers(any())

            // Only the independent idle flag can stop an empty queue on the next quiet frame.
            clearInvocations(reactChoreographer)
            frameCallback.doFrame(nowNanos + 17_000_000L)
            verify(reactChoreographer, times(if (enableIdleTimerStop) 0 else 1))
                .postFrameCallback(
                    eq(ReactChoreographer.CallbackType.TIMERS_EVENTS),
                    eq(frameCallback),
                )
          }
          manager.onInstanceDestroy()
          looper.idle()
        }
      }
    }
  }

  @Test
  fun `a distant timer fires at its exact deadline without waiting for vsync`() {
    mockStatic(SystemClock::class.java).use { clock ->
      var nowNanos = 1_000_000_000_000L
      clock.`when`<Long> { SystemClock.nanoTime() }.thenAnswer { nowNanos }
      val timerManager = newTimerManager(false, enableTimerSleep = true)
      timerManager.onHostResume()
      val frameCallback = postedTimerCallback()
      timerManager.createTimer(timerId = 1, delay = 5_000, repeat = false)
      clearInvocations(reactChoreographer)

      frameCallback.doFrame(nowNanos)
      verify(reactChoreographer, never())
          .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
      verify(timerExecutor, never()).callTimers(any())

      nowNanos += 5_000_000_000L
      shadowOf(Looper.getMainLooper()).idleFor(5_000L, TimeUnit.MILLISECONDS)
      verify(timerExecutor, times(1)).callTimers(any())
      verify(reactChoreographer)
          .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))
    }
  }

  @Test
  fun `an earlier distant timer moves the wake and the original timer still fires`() {
    mockStatic(SystemClock::class.java).use { clock ->
      var nowNanos = 1_000_000_000_000L
      clock.`when`<Long> { SystemClock.nanoTime() }.thenAnswer { nowNanos }
      val timerManager = newTimerManager(false, enableTimerSleep = true)
      timerManager.onHostResume()
      val frameCallback = postedTimerCallback()
      timerManager.createTimer(timerId = 1, delay = 5_000, repeat = false)
      frameCallback.doFrame(nowNanos)
      timerManager.createTimer(timerId = 2, delay = 2_000, repeat = false)

      val looper = shadowOf(Looper.getMainLooper())
      nowNanos += 2_000_000_000L
      looper.idleFor(2_000L, TimeUnit.MILLISECONDS)
      val fired = argumentCaptor<WritableArray>()
      verify(timerExecutor).callTimers(fired.capture())
      assertEquals(1, fired.firstValue.size())
      assertEquals(2, fired.firstValue.getInt(0))

      // The quiet frame after dispatch parks the original 5-second timer again.
      frameCallback.doFrame(nowNanos)
      nowNanos += 3_000_000_000L
      looper.idleFor(3_000L, TimeUnit.MILLISECONDS)
      val allFired = argumentCaptor<WritableArray>()
      verify(timerExecutor, times(2)).callTimers(allFired.capture())
      assertEquals(1, allFired.lastValue.size())
      assertEquals(1, allFired.lastValue.getInt(0))
    }
  }

  @Test
  fun `deleting the last parked timer does not wake a later replacement early`() {
    mockStatic(SystemClock::class.java).use { clock ->
      var nowNanos = 1_000_000_000_000L
      clock.`when`<Long> { SystemClock.nanoTime() }.thenAnswer { nowNanos }
      val manager = newTimerManager(false, enableTimerSleep = true)
      manager.onHostResume()
      val frameCallback = postedTimerCallback()
      manager.createTimer(timerId = 1, delay = 5_000, repeat = false)
      frameCallback.doFrame(nowNanos)
      manager.deleteTimer(1)
      manager.createTimer(timerId = 2, delay = 5_500, repeat = false)
      clearInvocations(reactChoreographer)

      // The cancelled deadline is now within one second of the replacement. A stale wake
      // here would restart frame polling instead of sleeping until the new deadline.
      val looper = shadowOf(Looper.getMainLooper())
      nowNanos += 5_000_000_000L
      looper.idleFor(5_000L, TimeUnit.MILLISECONDS)
      verify(reactChoreographer, never())
          .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
      verify(timerExecutor, never()).callTimers(any())

      nowNanos += 500_000_000L
      looper.idleFor(500L, TimeUnit.MILLISECONDS)
      val fired = argumentCaptor<WritableArray>()
      verify(timerExecutor).callTimers(fired.capture())
      assertEquals(1, fired.firstValue.size())
      assertEquals(2, fired.firstValue.getInt(0))
    }
  }

  @Test
  fun `cancelling the earliest parked timer keeps the next timer asleep`() {
    mockStatic(SystemClock::class.java).use { clock ->
      var nowNanos = 1_000_000_000_000L
      clock.`when`<Long> { SystemClock.nanoTime() }.thenAnswer { nowNanos }
      val manager = newTimerManager(false, enableTimerSleep = true)
      manager.onHostResume()
      val frameCallback = postedTimerCallback()
      manager.createTimer(timerId = 1, delay = 5_000, repeat = false)
      manager.createTimer(timerId = 2, delay = 5_500, repeat = false)
      frameCallback.doFrame(nowNanos)
      clearInvocations(reactChoreographer)
      manager.deleteTimer(1)

      val looper = shadowOf(Looper.getMainLooper())
      nowNanos += 5_000_000_000L
      looper.idleFor(5_000L, TimeUnit.MILLISECONDS)
      verify(reactChoreographer, never())
          .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
      verify(timerExecutor, never()).callTimers(any())

      nowNanos += 500_000_000L
      looper.idleFor(500L, TimeUnit.MILLISECONDS)
      val fired = argumentCaptor<WritableArray>()
      verify(timerExecutor).callTimers(fired.capture())
      assertEquals(1, fired.firstValue.size())
      assertEquals(2, fired.firstValue.getInt(0))
    }
  }

  @Test
  fun `a near timer cancels an overdue wake and waits for a normal frame`() {
    mockStatic(SystemClock::class.java).use { clock ->
      var nowNanos = 1_000_000_000_000L
      clock.`when`<Long> { SystemClock.nanoTime() }.thenAnswer { nowNanos }
      val timerManager = newTimerManager(false, enableTimerSleep = true)
      timerManager.onHostResume()
      val frameCallback = postedTimerCallback()
      timerManager.createTimer(timerId = 1, delay = 5_000, repeat = false)
      frameCallback.doFrame(nowNanos)
      clearInvocations(reactChoreographer)

      // The monotonic deadline has passed, but the main looper has not run the wake yet.
      nowNanos += 5_010_000_000L
      timerManager.createTimer(timerId = 2, delay = 0, repeat = false)
      shadowOf(Looper.getMainLooper()).idleFor(5_010L, TimeUnit.MILLISECONDS)
      verify(timerExecutor, never()).callTimers(any())
      verify(reactChoreographer)
          .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))
      frameCallback.doFrame(nowNanos + 1_000_000L)
      val fired = argumentCaptor<WritableArray>()
      verify(timerExecutor).callTimers(fired.capture())
      assertEquals(2, fired.firstValue.size())
      assertEquals(2, fired.firstValue.getInt(1))
    }
  }

  @Test
  fun `a frame that fires a timer keeps polling instead of sleeping immediately`() {
    val timerManager = newTimerManager(false, enableTimerSleep = true)
    timerManager.onHostResume()
    val frameCallback = postedTimerCallback()
    timerManager.createTimer(timerId = 1, delay = 0, repeat = false)
    timerManager.createTimer(timerId = 2, delay = 5_000, repeat = false)
    clearInvocations(reactChoreographer)

    // Frame fires timer 1; keeps polling for one more frame before parking timer 2.
    frameCallback.doFrame(nanoTime() + 1_000_000L)
    verify(timerExecutor, times(1)).callTimers(any())
    verify(reactChoreographer, times(1))
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))

    // Next quiet frame parks timer 2.
    clearInvocations(reactChoreographer)
    frameCallback.doFrame(nanoTime() + 16_000_000L)
    verify(reactChoreographer, never())
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
  }

  @Test
  fun `pause and instance destroy cancel a pending sleep timer`() {
    mockStatic(SystemClock::class.java).use { clock ->
      var nowNanos = 1_000_000_000_000L
      clock.`when`<Long> { SystemClock.nanoTime() }.thenAnswer { nowNanos }
      val timerManager = newTimerManager(false, enableTimerSleep = true)
      timerManager.onHostResume()
      val frameCallback = postedTimerCallback()
      timerManager.createTimer(timerId = 1, delay = 5_000, repeat = false)
      frameCallback.doFrame(nowNanos)
      clearInvocations(reactChoreographer)

      timerManager.onHostPause()
      nowNanos += 5_001_000_000L
      shadowOf(Looper.getMainLooper()).idleFor(5_001L, TimeUnit.MILLISECONDS)
      verify(timerExecutor, never()).callTimers(any())
      verify(reactChoreographer, never())
          .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())

      // Re-arm on resume (timer 1 is now due and fires on the resumed frame), then park timer 2
      // and destroy the instance while sleeping.
      timerManager.onHostResume()
      timerManager.createTimer(timerId = 2, delay = 5_000, repeat = false)
      frameCallback.doFrame(nowNanos)
      verify(timerExecutor, times(1)).callTimers(any())
      // Quiet frame parks timer 2 into sleepTimer.
      frameCallback.doFrame(nowNanos)
      clearInvocations(reactChoreographer, timerExecutor)

      timerManager.onInstanceDestroy()
      // Creating a distant timer after teardown must not post a new sleep runnable either.
      timerManager.createTimer(timerId = 3, delay = 5_000, repeat = false)
      nowNanos += 5_001_000_000L
      shadowOf(Looper.getMainLooper()).idleFor(5_001L, TimeUnit.MILLISECONDS)
      verify(timerExecutor, never()).callTimers(any())
      verify(reactChoreographer, never())
          .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
    }
  }

  @Test
  fun `re-post skipped when stopped mid-frame clears frameCallbackPosted`() {
    mockStatic(SystemClock::class.java).use { clock ->
      var nowNanos = 1_000_000_000_000L
      clock.`when`<Long> { SystemClock.nanoTime() }.thenAnswer { nowNanos }
      val timerManager = newTimerManager(false, enableTimerSleep = true)
      timerManager.onHostResume()
      val frameCallback = postedTimerCallback()
      timerManager.createTimer(timerId = 1, delay = 10, repeat = false)

      // Simulate stop happening after timersToCall is collected, before the re-post check.
      doAnswer { timerManager.onHostPause() }.whenever(timerExecutor).callTimers(any())
      nowNanos += 20_000_000L
      clearInvocations(reactChoreographer)
      frameCallback.doFrame(nowNanos)
      verify(reactChoreographer, never())
          .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())

      // Resuming later must see frameCallbackPosted == false and re-arm the frame callback.
      timerManager.onHostResume()
      verify(reactChoreographer, times(1))
          .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), any())
    }
  }
}
