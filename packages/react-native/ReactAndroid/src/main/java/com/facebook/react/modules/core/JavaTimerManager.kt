/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.core

import android.app.Activity
import android.app.ActivityManager
import android.app.Application
import android.os.Bundle
import android.util.SparseArray
import android.view.Choreographer
import com.facebook.proguard.annotations.DoNotStrip
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.LifecycleEventListener
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.UiThreadUtil
import com.facebook.react.bridge.WritableArray
import com.facebook.react.common.LifecycleState
import com.facebook.react.common.SystemClock.currentTimeMillis
import com.facebook.react.common.SystemClock.nanoTime
import com.facebook.react.common.SystemClock.uptimeMillis
import com.facebook.react.common.annotations.internal.LegacyArchitecture
import com.facebook.react.devsupport.interfaces.DevSupportManager
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.jstasks.HeadlessJsTaskContext
import com.facebook.react.jstasks.HeadlessJsTaskEventListener
import java.util.Collections
import java.util.PriorityQueue
import java.util.WeakHashMap
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.concurrent.Volatile
import kotlin.math.abs
import kotlin.math.max
import kotlin.math.sign

/**
 * This class is the native implementation for JS timer execution on Android. By default it
 * schedules timers on frame boundaries using [ReactChoreographer]. With timer sleep enabled, it can
 * instead wake on the UI thread at a distant deadline and dispatch due timers without waiting for a
 * frame.
 */
public open class JavaTimerManager(
    private val reactApplicationContext: ReactApplicationContext,
    private val javaScriptTimerExecutor: JavaScriptTimerExecutor,
    private val reactChoreographer: ReactChoreographer,
    private val devSupportManager: DevSupportManager,
) : LifecycleEventListener, HeadlessJsTaskEventListener {
  private class Timer(
      val timerId: Int,
      var targetTime: Long,
      val interval: Long,
      val repeat: Boolean,
  )

  private val timerGuard = Any()
  private val idleCallbackGuard = Any()
  private val timerIdsToTimers: SparseArray<Timer> = SparseArray()
  private val isPaused = AtomicBoolean(true)
  private val isDestroyed = AtomicBoolean(false)
  private val isRunningTasks = AtomicBoolean(false)
  @Volatile private var appForegroundTracker: AppForegroundTracker? = null
  private val timerFrameCallback = TimerFrameCallback()
  private val idleFrameCallback = IdleFrameCallback()
  private var currentIdleCallbackRunnable: IdleCallbackRunnable? = null
  private var frameCallbackPosted = false
  // Guarded by timerGuard. Identity keeps an already dequeued wake-up from firing after
  // cancellation.
  private var pendingSleepTimer: SleepTimer? = null

  private inner class SleepTimer(val targetTimeMs: Long) : Runnable {
    override fun run() {
      timerFrameCallback.runTimerFrameWithSleep(nanoTime(), this)
    }
  }

  private var frameIdleCallbackPosted = false
  private var sendIdleEvents = false

  // We store timers sorted by finish time.
  private val timers: PriorityQueue<Timer> =
      PriorityQueue(TIMER_QUEUE_CAPACITY) { lhs, rhs -> (lhs.targetTime - rhs.targetTime).sign }

  init {
    reactApplicationContext.addLifecycleEventListener(this)
    HeadlessJsTaskContext.getInstance(reactApplicationContext).addTaskEventListener(this)
    if (ReactNativeFeatureFlags.keepTimersRunningWhileHostPausedAndroid()) {
      // The host may never resume (e.g. no React screen is shown), so start timers here.
      UiThreadUtil.runOnUiThread {
        if (!isDestroyed.get()) {
          (reactApplicationContext.applicationContext as? Application)?.let {
            appForegroundTracker = AppForegroundTracker(it)
          }
          if (appForegroundTracker?.isInForeground != false) {
            setChoreographerCallback()
            maybeSetChoreographerIdleCallback()
          }
        }
      }
    }
  }

  override fun onHostPause() {
    isPaused.set(true)
    clearFrameCallback()
    maybeIdleCallback()
  }

  override fun onHostDestroy() {
    clearFrameCallback()
    maybeIdleCallback()
  }

  override fun onHostResume() {
    isPaused.set(false)
    // TODO(5195192) Investigate possible problems related to restarting all tasks at the same
    // moment
    setChoreographerCallback()
    maybeSetChoreographerIdleCallback()
  }

  override fun onHeadlessJsTaskStart(taskId: Int) {
    if (!isRunningTasks.getAndSet(true)) {
      setChoreographerCallback()
      maybeSetChoreographerIdleCallback()
    }
  }

  override fun onHeadlessJsTaskFinish(taskId: Int) {
    val headlessJsTaskContext = HeadlessJsTaskContext.getInstance(reactApplicationContext)
    if (!headlessJsTaskContext.hasActiveTasks()) {
      isRunningTasks.set(false)
      clearFrameCallback()
      maybeIdleCallback()
    }
  }

  public open fun onInstanceDestroy() {
    HeadlessJsTaskContext.getInstance(reactApplicationContext).removeTaskEventListener(this)
    reactApplicationContext.removeLifecycleEventListener(this)
    isDestroyed.set(true)
    clearFrameCallback()
    clearChoreographerIdleCallback()
    // Registration happens on the UI thread, so unregister there to not race with it.
    UiThreadUtil.runOnUiThread {
      appForegroundTracker?.unregister()
      appForegroundTracker = null
    }
  }

  // Timers always stop once the instance is destroyed: its JS thread and runtime are gone, so
  // headless tasks left active on its context can no longer run JS. With the flag, timers keep
  // running while no React screen is resumed but another activity of the app is (e.g. a native
  // screen covers the React one), and stop while no activity of the app is resumed: in the
  // background, where iOS suspends the app but Android keeps the process running, and between one
  // screen pausing and the next resuming, as they do without the flag.
  private fun isStopped(): Boolean =
      isDestroyed.get() ||
          (!isRunningTasks.get() &&
              if (ReactNativeFeatureFlags.keepTimersRunningWhileHostPausedAndroid()) {
                appForegroundTracker?.isInForeground == false
              } else {
                isPaused.get()
              })

  @LegacyArchitecture
  private fun maybeSetChoreographerIdleCallback() {
    synchronized(idleCallbackGuard) {
      if (sendIdleEvents) {
        setChoreographerIdleCallback()
      }
    }
  }

  @LegacyArchitecture
  private fun maybeIdleCallback() {
    if (isStopped()) {
      clearFrameCallback()
    }
  }

  private fun setChoreographerCallback() {
    if (ReactNativeFeatureFlags.enableTimerSleepAndroid()) {
      synchronized(timerGuard) { cancelSleepTimerLocked() }
    }
    if (!frameCallbackPosted) {
      reactChoreographer.postFrameCallback(
          ReactChoreographer.CallbackType.TIMERS_EVENTS,
          timerFrameCallback,
      )
      frameCallbackPosted = true
    }
  }

  private fun clearFrameCallback() {
    if (!ReactNativeFeatureFlags.enableTimerSleepAndroid()) {
      if (frameCallbackPosted && isStopped()) {
        removeTimerFrameCallback()
      }
      return
    }
    if (isStopped()) {
      synchronized(timerGuard) { cancelSleepTimerLocked() }
      if (frameCallbackPosted) {
        removeTimerFrameCallback()
      }
    }
  }

  private fun removeTimerFrameCallback() {
    reactChoreographer.removeFrameCallback(
        ReactChoreographer.CallbackType.TIMERS_EVENTS,
        timerFrameCallback,
    )
    frameCallbackPosted = false
  }

  @LegacyArchitecture
  private fun setChoreographerIdleCallback() {
    if (!frameIdleCallbackPosted) {
      reactChoreographer.postFrameCallback(
          ReactChoreographer.CallbackType.IDLE_EVENT,
          idleFrameCallback,
      )
      frameIdleCallbackPosted = true
    }
  }

  @LegacyArchitecture
  private fun clearChoreographerIdleCallback() {
    if (frameIdleCallbackPosted) {
      reactChoreographer.removeFrameCallback(
          ReactChoreographer.CallbackType.IDLE_EVENT,
          idleFrameCallback,
      )
      frameIdleCallbackPosted = false
    }
  }

  /**
   * Registers a timer synchronously, without invoking it inline. Even a zero-delay timer waits for
   * a frame. With timer sleep enabled, a distant timer can fire on a scheduled deadline wake.
   *
   * @param timerId An identifier for the callback that can be passed to JS or C++ to invoke it.
   * @param delay The time in ms before the callback should be invoked.
   * @param repeat Whether the timer should be repeated (used for setInterval).
   */
  @DoNotStrip
  public open fun createTimer(timerId: Int, delay: Long, repeat: Boolean) {
    val now = nanoTime() / 1_000_000L
    val sleepEnabled = ReactNativeFeatureFlags.enableTimerSleepAndroid()
    val timer =
        if (sleepEnabled && repeat) {
          // A negative interval would make the same timer due again in the current frame.
          // Bound it to the range of the nanosecond clock so adding it in milliseconds is safe.
          val interval = delay.coerceIn(0L, Long.MAX_VALUE / 1_000_000L)
          Timer(timerId, now + interval, interval, repeat)
        } else {
          // Preserve the legacy interval and one-shot range checks.
          Timer(timerId, now + delay, delay.toInt().toLong(), repeat)
        }
    synchronized(timerGuard) {
      if (!sleepEnabled) {
        if (
            ReactNativeFeatureFlags.enableIdleTimerStopAndroid() && !isStopped() && timers.isEmpty()
        ) {
          requestTimerFrame()
        }
        timers.add(timer)
        timerIdsToTimers.put(timerId, timer)
        return
      }
      val sleepTarget = pendingSleepTimer?.targetTimeMs
      val queueWasEmpty = timers.isEmpty()
      timers.add(timer)
      timerIdsToTimers.put(timerId, timer)
      if (isStopped()) return
      if (!queueWasEmpty && sleepTarget == null) return

      // A near-term timer must use a normal frame even if a sleep wake-up is already overdue.
      if (!maybeScheduleSleepTimerLocked(timer.targetTime)) {
        cancelSleepTimerLocked()
        requestTimerFrame()
      }
    }
  }

  private fun requestTimerFrame() {
    UiThreadUtil.runOnUiThread { if (!isStopped()) setChoreographerCallback() }
  }

  // Caller holds timerGuard. A distant timer only moves an existing wake-up earlier.
  private fun maybeScheduleSleepTimerLocked(
      targetTimeMs: Long,
      wakeup: SleepTimer? = null,
  ): Boolean {
    val delayMs = targetTimeMs - nanoTime() / 1_000_000L
    // A cancelled head can leave a wake for an earlier deadline. Finish the existing sleep
    // rather than starting frame polling for the remaining fraction of a second.
    val continuingSleep = wakeup != null && targetTimeMs > wakeup.targetTimeMs
    if (delayMs <= 0 || (!continuingSleep && delayMs <= MINIMUM_SLEEP_INTERVAL_MS)) return false
    if (pendingSleepTimer?.let { it.targetTimeMs <= targetTimeMs } == true) return true

    cancelSleepTimerLocked()
    val timer = SleepTimer(targetTimeMs)
    pendingSleepTimer = timer
    if (UiThreadUtil.runOnUiThread(timer, delayMs)) return true
    pendingSleepTimer = null
    return false
  }

  private fun cancelSleepTimerLocked() {
    val timer = pendingSleepTimer ?: return
    pendingSleepTimer = null
    UiThreadUtil.removeOnUiThread(timer)
  }

  /**
   * A method to be used for asynchronously creating a timer. If the timer has already expired,
   * (based on the provided jsSchedulingTime) then it will be immediately invoked.
   *
   * @param timerId An identifier that can be passed back to JS to invoke the callback.
   * @param duration The time in ms before the callback should be invoked.
   * @param jsSchedulingTime The time (ms since epoch) when this timer was created in JS.
   * @param repeat Whether the timer should be repeated (used for setInterval)
   */
  public open fun createAndMaybeCallTimer(
      timerId: Int,
      duration: Int,
      jsSchedulingTime: Double,
      repeat: Boolean,
  ) {
    val deviceTime = currentTimeMillis()
    val remoteTime = jsSchedulingTime.toLong()

    // If the times on the server and device have drifted throw an exception to warn the developer
    // that things might not work or results may not be accurate. This is required only for
    // developer builds.
    if (devSupportManager.devSupportEnabled) {
      val driftTime = abs(remoteTime - deviceTime)
      if (driftTime > 60000) {
        javaScriptTimerExecutor.emitTimeDriftWarning(
            "Debugger and device times have drifted by more than 60s. Please correct this by " +
                "running adb shell \"date `date +%m%d%H%M%Y.%S`\" on your debugger machine.",
        )
      }
    }

    // Adjust for the amount of time it took for native to receive the timer registration call
    val adjustedDuration = max(0, remoteTime - deviceTime + duration)
    if (duration == 0 && !repeat) {
      val timerToCall = Arguments.createArray()
      timerToCall.pushInt(timerId)
      javaScriptTimerExecutor.callTimers(timerToCall)
      return
    }
    createTimer(timerId, adjustedDuration, repeat)
  }

  @DoNotStrip
  public open fun deleteTimer(timerId: Int) {
    synchronized(timerGuard) {
      val timer = timerIdsToTimers[timerId] ?: return
      timerIdsToTimers.remove(timerId)
      timers.remove(timer)
      if (ReactNativeFeatureFlags.enableTimerSleepAndroid() && timers.isEmpty()) {
        cancelSleepTimerLocked()
      }
    }
  }

  @DoNotStrip
  @LegacyArchitecture
  public open fun setSendIdleEvents(sendIdleEvents: Boolean) {
    synchronized(idleCallbackGuard) { this.sendIdleEvents = sendIdleEvents }
    UiThreadUtil.runOnUiThread {
      synchronized(idleCallbackGuard) {
        if (sendIdleEvents) {
          setChoreographerIdleCallback()
        } else {
          clearChoreographerIdleCallback()
        }
      }
    }
  }

  /**
   * Returns a bool representing whether there are any active timers that will be fired within a
   * certain period of time. Disregards repeating timers (setInterval). Used for testing to
   * determine if RN is idle.
   *
   * @param rangeMs The time range, in ms, to check
   * @return True if there are pending timers within the given range; false otherwise
   */
  internal fun hasActiveTimersInRange(rangeMs: Long): Boolean {
    synchronized(timerGuard) {
      val nextTimer =
          timers.peek()
              ?: // Timers queue is empty
              return false
      if (isTimerInRange(nextTimer, rangeMs)) {
        // First check the next timer, so we can avoid iterating over the entire queue if it's
        // already within range.
        return true
      }
      for (timer in timers) {
        if (isTimerInRange(timer, rangeMs)) {
          return true
        }
      }
    }
    return false
  }

  // Tracks whether any activity of the app is resumed, independently of the React host.
  private inner class AppForegroundTracker(private val application: Application) :
      Application.ActivityLifecycleCallbacks {
    // Tracked by identity: a pause of an activity resumed before registration must not cancel the
    // resume of another one.
    private val resumedActivities = Collections.newSetFromMap(WeakHashMap<Activity, Boolean>())

    // Activities resumed before registration aren't seen by these callbacks, so the process
    // importance decides the initial state.
    @Volatile
    var isInForeground: Boolean =
        ActivityManager.RunningAppProcessInfo()
            .also { ActivityManager.getMyMemoryState(it) }
            .importance == ActivityManager.RunningAppProcessInfo.IMPORTANCE_FOREGROUND
      private set

    init {
      // Unlike other activities resumed before registration, the React host's is known to be.
      if (reactApplicationContext.lifecycleState == LifecycleState.RESUMED) {
        reactApplicationContext.currentActivity?.let {
          resumedActivities.add(it)
          isInForeground = true
        }
      }
      application.registerActivityLifecycleCallbacks(this)
    }

    fun unregister() {
      application.unregisterActivityLifecycleCallbacks(this)
    }

    override fun onActivityResumed(activity: Activity) {
      resumedActivities.add(activity)
      if (!isInForeground) {
        isInForeground = true
        setChoreographerCallback()
        maybeSetChoreographerIdleCallback()
      }
    }

    override fun onActivityPaused(activity: Activity) {
      resumedActivities.remove(activity)
      if (resumedActivities.isEmpty() && isInForeground) {
        isInForeground = false
        clearFrameCallback()
        maybeIdleCallback()
      }
    }

    override fun onActivityCreated(activity: Activity, savedInstanceState: Bundle?) = Unit

    // Covered by onActivityResumed, which follows once the activity comes to the front. Starting
    // alone doesn't count: the next screen starts before the previous one stops, which would leave
    // no gap for timers to stop in, unlike without the flag.
    override fun onActivityStarted(activity: Activity) = Unit

    // Covered by onActivityPaused, which always comes before a resumed activity stops.
    override fun onActivityStopped(activity: Activity) = Unit

    override fun onActivitySaveInstanceState(activity: Activity, outState: Bundle) = Unit

    override fun onActivityDestroyed(activity: Activity) = Unit
  }

  private inner class TimerFrameCallback : Choreographer.FrameCallback {
    override fun doFrame(frameTimeNanos: Long) {
      if (ReactNativeFeatureFlags.enableTimerSleepAndroid()) {
        runTimerFrameWithSleep(frameTimeNanos)
      } else {
        runTimerFrameWithoutSleep(frameTimeNanos)
      }
    }

    // Temporary map for constructing the individual arrays of timers to call
    private var timersToCall: WritableArray? = null

    /** Calls all timers that have expired since the last time this frame callback was called. */
    private fun runTimerFrameWithoutSleep(frameTimeNanos: Long) {
      if (isStopped()) {
        return
      }
      val frameTimeMillis = frameTimeNanos / 1000000
      val shouldPostNextFrame: Boolean
      synchronized(timerGuard) {
        while (!timers.isEmpty() && timers.peek()!!.targetTime < frameTimeMillis) {
          val timer = timers.poll()
          if (timer == null) {
            break
          }
          if (timersToCall == null) {
            timersToCall = Arguments.createArray()
          }
          timersToCall?.pushInt(timer.timerId)
          if (timer.repeat) {
            timer.targetTime = frameTimeMillis + timer.interval
            timers.add(timer)
          } else {
            timerIdsToTimers.remove(timer.timerId)
          }
        }
        // Keep polling when disabled, when timers remain, or after firing timers (their callbacks
        // can enqueue more work such as rAF).
        shouldPostNextFrame =
            !ReactNativeFeatureFlags.enableIdleTimerStopAndroid() ||
                timers.isNotEmpty() ||
                timersToCall != null
      }
      timersToCall?.let { timers ->
        javaScriptTimerExecutor.callTimers(timers)
        timersToCall = null
      }
      if (
          !ReactNativeFeatureFlags.enableIdleTimerStopAndroid() ||
              (shouldPostNextFrame && !isStopped())
      ) {
        reactChoreographer.postFrameCallback(ReactChoreographer.CallbackType.TIMERS_EVENTS, this)
      } else {
        frameCallbackPosted = false
      }
    }

    fun runTimerFrameWithSleep(frameTimeNanos: Long, wakeup: SleepTimer? = null) {
      val frameTimeMillis = frameTimeNanos / 1_000_000L
      var timersToCall: WritableArray? = null
      val shouldPostNextFrame: Boolean
      synchronized(timerGuard) {
        // Teardown also takes this lock to cancel the pending sleep timer.
        if (isStopped()) return
        if (wakeup != null) {
          if (pendingSleepTimer !== wakeup) return
          pendingSleepTimer = null
          if (frameCallbackPosted) return
          frameCallbackPosted = true
        }

        // Only a deadline wake may fire at equality. Defer re-inserting its repeats so a
        // zero-interval timer cannot be consumed twice in the same wake.
        val deferredRepeats = if (wakeup != null) mutableListOf<Timer>() else null
        while (true) {
          val next = timers.peek() ?: break
          if (
              next.targetTime > frameTimeMillis ||
                  (next.targetTime == frameTimeMillis && wakeup == null)
          ) {
            break
          }
          val timer = timers.remove()
          val dueTimers = timersToCall ?: Arguments.createArray().also { timersToCall = it }
          dueTimers.pushInt(timer.timerId)
          if (timer.repeat) {
            timer.targetTime = frameTimeMillis + timer.interval
            if (deferredRepeats != null) deferredRepeats.add(timer) else timers.add(timer)
          } else {
            timerIdsToTimers.remove(timer.timerId)
          }
        }
        if (deferredRepeats != null) timers.addAll(deferredRepeats)

        val next = timers.peek()
        // A frame that fired timers stays armed; the callbacks may schedule more work (e.g. rAF).
        shouldPostNextFrame =
            timersToCall != null ||
                (next != null && !maybeScheduleSleepTimerLocked(next.targetTime, wakeup))
        if (!shouldPostNextFrame) frameCallbackPosted = false
      }
      timersToCall?.let { javaScriptTimerExecutor.callTimers(it) }
      if (shouldPostNextFrame && !isStopped()) {
        reactChoreographer.postFrameCallback(ReactChoreographer.CallbackType.TIMERS_EVENTS, this)
      } else {
        frameCallbackPosted = false
      }
    }
  }

  private inner class IdleFrameCallback : Choreographer.FrameCallback {
    override fun doFrame(frameTimeNanos: Long) {
      if (isStopped()) {
        return
      }

      // If the JS thread is busy for multiple frames we cancel any other pending runnable.
      // We also capture the idleCallbackRunnable to tentatively fix:
      // https://github.com/facebook/react-native/issues/44842
      // https://github.com/facebook/react-native/issues/54983
      currentIdleCallbackRunnable?.cancel()
      val idleCallbackRunnable = IdleCallbackRunnable(frameTimeNanos)
      currentIdleCallbackRunnable = idleCallbackRunnable
      reactApplicationContext.runOnJSQueueThread(idleCallbackRunnable)
      reactChoreographer.postFrameCallback(ReactChoreographer.CallbackType.IDLE_EVENT, this)
    }
  }

  @LegacyArchitecture
  private inner class IdleCallbackRunnable(private val frameStartTime: Long) : Runnable {
    @Volatile private var isCancelled = false

    override fun run() {
      if (isCancelled) {
        return
      }
      val frameTimeMillis = frameStartTime / 1000000
      val timeSinceBoot = uptimeMillis()
      val frameTimeElapsed = timeSinceBoot - frameTimeMillis
      val time = currentTimeMillis()
      val absoluteFrameStartTime = time - frameTimeElapsed
      if (FRAME_DURATION_MS - frameTimeElapsed.toFloat() < IDLE_CALLBACK_FRAME_DEADLINE_MS) {
        return
      }
      val sendIdleEvents: Boolean
      synchronized(idleCallbackGuard) { sendIdleEvents = this@JavaTimerManager.sendIdleEvents }
      if (sendIdleEvents) {
        javaScriptTimerExecutor.callIdleCallbacks(absoluteFrameStartTime.toDouble())
      }
      currentIdleCallbackRunnable = null
    }

    fun cancel() {
      isCancelled = true
    }
  }

  private companion object {
    // These timing constants should be kept in sync with the ones in `JSTimers.js`.
    // The minimum time in milliseconds left in the frame to call idle callbacks.
    private const val IDLE_CALLBACK_FRAME_DEADLINE_MS = 1f

    // The total duration of a frame in milliseconds, this assumes that devices run at 60 fps.
    // TODO: Lower frame duration on devices that are too slow to run consistently
    // at 60 fps.
    private const val FRAME_DURATION_MS = 1000f / 60f

    private const val TIMER_QUEUE_CAPACITY = 11

    // Same as iOS's kMinimumSleepInterval.
    private const val MINIMUM_SLEEP_INTERVAL_MS = 1000L

    private fun isTimerInRange(timer: Timer, rangeMs: Long): Boolean =
        !timer.repeat && timer.interval < rangeMs
  }
}
