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
import com.facebook.react.bridge.queue.MessageQueueThreadImpl
import com.facebook.react.common.LifecycleState
import com.facebook.react.devsupport.interfaces.DevSupportManager
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.testutils.shadows.ShadowArguments
import java.time.Duration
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
      scheduleTimersInTimerManager: Boolean = false,
  ): JavaTimerManager {
    ReactNativeFeatureFlags.dangerouslyReset()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun keepTimersRunningWhileHostPausedAndroid(): Boolean =
              keepTimersRunningWhileHostPaused

          override fun scheduleTimersInTimerManager(): Boolean = scheduleTimersInTimerManager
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

  // With scheduleTimersInTimerManager, TimerManager (C++) keeps the queue; this class only delivers
  // its wake-up and animation frames. The JS thread is the main looper here.
  private fun schedulingTimerManager(
      keepTimersRunningWhileHostPaused: Boolean = false
  ): JavaTimerManager {
    val jsQueue = mock<MessageQueueThreadImpl> { on { looper } doReturn Looper.getMainLooper() }
    return newTimerManager(
        keepTimersRunningWhileHostPaused,
        reactApplicationContext = mock { on { jsMessageQueueThread } doReturn jsQueue },
        scheduleTimersInTimerManager = true,
    )
  }

  private fun idleFor(ms: Long) = shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(ms))

  @Test
  fun `in TimerManager mode, nothing polls on frames`() {
    val timerManager = schedulingTimerManager()
    timerManager.onHostResume()
    timerManager.onHeadlessJsTaskStart(1)
    idleFor(1000)
    verify(reactChoreographer, never()).postFrameCallback(any(), any())
  }

  @Test
  fun `in TimerManager mode, the wake-up comes after its delay, rounded up`() {
    val timerManager = schedulingTimerManager()
    timerManager.onHostResume()
    timerManager.scheduleTimerWakeUp(100.2)
    idleFor(100)
    verify(timerExecutor, never()).onTimerWakeUp()
    idleFor(1)
    verify(timerExecutor, times(1)).onTimerWakeUp()
    idleFor(1000)
    verify(timerExecutor, times(1)).onTimerWakeUp()
  }

  @Test
  fun `in TimerManager mode, a new wake-up replaces the pending one, and cancel removes it`() {
    val timerManager = schedulingTimerManager()
    timerManager.onHostResume()
    timerManager.scheduleTimerWakeUp(100.0)
    timerManager.scheduleTimerWakeUp(50.0)
    idleFor(50)
    verify(timerExecutor, times(1)).onTimerWakeUp()
    idleFor(100)
    verify(timerExecutor, times(1)).onTimerWakeUp()

    timerManager.scheduleTimerWakeUp(10.0)
    timerManager.cancelTimerWakeUp()
    idleFor(100)
    verify(timerExecutor, times(1)).onTimerWakeUp()
  }

  @Test
  fun `in TimerManager mode, a wake-up is held while timers are stopped`() {
    for (keepTimersRunningWhileHostPaused in listOf(false, true)) {
      timerExecutor = mock()
      val timerManager = schedulingTimerManager(keepTimersRunningWhileHostPaused)
      timerManager.onHostResume()
      timerManager.scheduleTimerWakeUp(100.0)
      timerManager.onHostPause()
      idleFor(200)
      // Without keepTimersRunningWhileHostPausedAndroid a paused host stops timers, as today.
      verify(timerExecutor, times(if (keepTimersRunningWhileHostPaused) 1 else 0)).onTimerWakeUp()

      timerManager.onHostResume()
      idleFor(0)
      verify(timerExecutor, times(1)).onTimerWakeUp()
      timerManager.onInstanceDestroy()
      idleFor(0)
    }
  }

  @Test
  fun `in TimerManager mode, a headless task runs the wake-up while the host is paused`() {
    val timerManager = schedulingTimerManager()
    timerManager.scheduleTimerWakeUp(10.0)
    idleFor(20)
    verify(timerExecutor, never()).onTimerWakeUp()
    timerManager.onHeadlessJsTaskStart(1)
    idleFor(0)
    verify(timerExecutor, times(1)).onTimerWakeUp()
  }

  @Test
  fun `in TimerManager mode, an animation frame is delivered once, on the next frame`() {
    val timerManager = schedulingTimerManager()
    timerManager.onHostResume()
    timerManager.requestAnimationFrame()
    timerManager.requestAnimationFrame()
    idleFor(0)
    val frameCallback = postedTimerCallback()
    verify(timerExecutor, never()).onAnimationFrame()

    frameCallback.doFrame(0)
    verify(timerExecutor, times(1)).onAnimationFrame()
    idleFor(100)
    // Not posted again until requested again.
    verify(reactChoreographer, times(1)).postFrameCallback(any(), any())

    timerManager.requestAnimationFrame()
    idleFor(0)
    verify(reactChoreographer, times(2)).postFrameCallback(any(), any())
  }

  @Test
  fun `in TimerManager mode, animation frames wait while timers are stopped`() {
    val timerManager = schedulingTimerManager()
    timerManager.onHostResume()
    timerManager.requestAnimationFrame()
    idleFor(0)
    val frameCallback = postedTimerCallback()
    timerManager.onHostPause()
    idleFor(0)
    verify(reactChoreographer)
        .removeFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))

    timerManager.onHostResume()
    idleFor(0)
    verify(reactChoreographer, times(2))
        .postFrameCallback(eq(ReactChoreographer.CallbackType.TIMERS_EVENTS), eq(frameCallback))
    frameCallback.doFrame(0)
    verify(timerExecutor, times(1)).onAnimationFrame()
  }

  @Test
  fun `in TimerManager mode, timers created in Java still run on frames`() {
    val timerManager = schedulingTimerManager()
    timerManager.onHostResume()
    timerManager.createTimer(timerId = 1, delay = 0, repeat = false)
    idleFor(0)
    postedTimerCallback().doFrame(Long.MAX_VALUE)
    verify(timerExecutor).callTimers(any())
  }
}
