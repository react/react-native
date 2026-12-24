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
import com.facebook.react.common.LifecycleState
import com.facebook.react.common.SystemClock.nanoTime
import com.facebook.react.devsupport.interfaces.DevSupportManager
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.testutils.shadows.ShadowArguments
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.any
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.atLeastOnce
import org.mockito.kotlin.clearInvocations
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
      enableIdleTimerStop: Boolean = false,
  ): JavaTimerManager {
    ReactNativeFeatureFlags.dangerouslyReset()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enableIdleTimerStopAndroid(): Boolean = enableIdleTimerStop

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
}
