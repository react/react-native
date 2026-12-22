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
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.WritableArray
import com.facebook.react.common.LifecycleState
import com.facebook.react.common.SystemClock
import com.facebook.react.devsupport.interfaces.DevSupportManager
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.testutils.shadows.ShadowArguments
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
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
      fireExpiredTimersInCurrentFrame: Boolean = false,
  ): JavaTimerManager {
    ReactNativeFeatureFlags.dangerouslyReset()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun keepTimersRunningWhileHostPausedAndroid(): Boolean =
              keepTimersRunningWhileHostPaused

          override fun fireExpiredTimersInCurrentFrameAndroid(): Boolean =
              fireExpiredTimersInCurrentFrame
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

  /** Drives the timers of a resumed host frame by frame against a fake clock. */
  private inner class FrameDriver(fireExpiredTimersInCurrentFrame: Boolean) : AutoCloseable {
    var nowMillis = 0L
    val timerManager: JavaTimerManager
    private val clock = mockStatic(SystemClock::class.java)
    private val frameCallback: Choreographer.FrameCallback
    private var calledTimerIds = emptyList<Int>()

    init {
      clock.`when`<Long> { SystemClock.nanoTime() }.thenAnswer { nowMillis * 1_000_000 }
      reactChoreographer = mock()
      timerExecutor = mock {
        on { callTimers(any()) } doAnswer
            {
              calledTimerIds =
                  it.getArgument<WritableArray>(0).toArrayList().map { id ->
                    (id as Number).toInt()
                  }
            }
      }
      timerManager =
          newTimerManager(
              keepTimersRunningWhileHostPaused = false,
              fireExpiredTimersInCurrentFrame = fireExpiredTimersInCurrentFrame,
          )
      timerManager.onHostResume()
      frameCallback = postedTimerCallback()
    }

    /** Runs the frame callback at [callbackMillis] and returns the ids of the timers it called. */
    fun doFrame(frameMillis: Long, callbackMillis: Long): List<Int> {
      nowMillis = callbackMillis
      calledTimerIds = emptyList()
      frameCallback.doFrame(frameMillis * 1_000_000)
      return calledTimerIds
    }

    override fun close() = clock.close()
  }

  @Test
  fun `a timer that expires between the frame time and the frame callback fires on that frame only with the flag`() {
    for (fireExpiredTimersInCurrentFrame in listOf(true, false)) {
      FrameDriver(fireExpiredTimersInCurrentFrame).use { driver ->
        driver.nowMillis = 105
        driver.timerManager.createTimer(timerId = 1, delay = 0, repeat = false)

        assertThat(driver.doFrame(frameMillis = 100, callbackMillis = 108))
            .isEqualTo(if (fireExpiredTimersInCurrentFrame) listOf(1) else emptyList<Int>())
      }
    }
  }

  @Test
  fun `a requestAnimationFrame loop runs on every frame while frame times lag by a frame only with the flag`() {
    val frames = 10
    for ((fireExpiredTimersInCurrentFrame, expectedRuns) in
        listOf(true to frames, false to frames / 2)) {
      FrameDriver(fireExpiredTimersInCurrentFrame).use { driver ->
        driver.nowMillis = 2
        driver.timerManager.createTimer(timerId = 0, delay = 0, repeat = false)

        var runs = 0
        for (frame in 0 until frames) {
          val called = driver.doFrame(frameMillis = frame * 16L, callbackMillis = frame * 16L + 17)
          if (called.isNotEmpty()) {
            runs++
            driver.nowMillis++
            driver.timerManager.createTimer(timerId = runs, delay = 0, repeat = false)
          }
        }

        assertThat(runs).isEqualTo(expectedRuns)
      }
    }
  }

  @Test
  fun `with the flag, a timer does not fire before its delay has passed`() {
    FrameDriver(fireExpiredTimersInCurrentFrame = true).use { driver ->
      driver.nowMillis = 105
      driver.timerManager.createTimer(timerId = 1, delay = 10, repeat = false)

      assertThat(driver.doFrame(frameMillis = 100, callbackMillis = 115)).isEmpty()
      assertThat(driver.doFrame(frameMillis = 100, callbackMillis = 116)).containsExactly(1)
    }
  }

  @Test
  fun `with the flag, an interval shorter than the callback delay fires once per frame`() {
    FrameDriver(fireExpiredTimersInCurrentFrame = true).use { driver ->
      driver.timerManager.createTimer(timerId = 1, delay = 0, repeat = true)

      assertThat(driver.doFrame(frameMillis = 100, callbackMillis = 108)).containsExactly(1)
      assertThat(driver.doFrame(frameMillis = 116, callbackMillis = 124)).containsExactly(1)
    }
  }

  @Test
  fun `with the flag, a late frame callback does not delay the next run of an interval`() {
    FrameDriver(fireExpiredTimersInCurrentFrame = true).use { driver ->
      driver.nowMillis = 84
      driver.timerManager.createTimer(timerId = 1, delay = 16, repeat = true)

      assertThat(driver.doFrame(frameMillis = 100, callbackMillis = 108)).containsExactly(1)
      assertThat(driver.doFrame(frameMillis = 116, callbackMillis = 117)).containsExactly(1)
    }
  }
}
