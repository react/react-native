/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.bridge.queue

import android.content.Context
import android.os.Build
import android.os.MessageQueue
import android.os.PerformanceHintManager
import android.os.Process
import androidx.annotation.RequiresApi
import com.facebook.common.logging.FLog
import com.facebook.react.common.ReactConstants
import kotlin.concurrent.Volatile

/**
 * Reports the work of a [MessageQueueThreadImpl] to Android's performance hint API (ADPF), so that
 * the system can move the thread to a faster core, or raise its frequency, when its work takes
 * longer than the target.
 *
 * The JS thread works in short bursts, such as one React update, separated by idle time. The
 * scheduler sees a mostly idle thread and keeps it on slow cores. See
 * [MessageQueueThreadBurstTracker] for how bursts are reported. Each report is the duration of the
 * previous burst, sent when new work starts: Java has no public API to say that work is starting
 * (`Session.sendHint` is hidden, and `APerformanceHint_notifyWorkloadIncrease` is NDK-only on
 * Android 16+). Durations are wall time, so they also include time the thread spends blocked.
 */
@RequiresApi(Build.VERSION_CODES.S)
internal class MessageQueueThreadPerformanceHint
private constructor(private val session: PerformanceHintManager.Session, queue: MessageQueue) {
  @Volatile private var closed = false

  val burstTracker: MessageQueueThreadBurstTracker =
      MessageQueueThreadBurstTracker(
          longWorkNanos = TARGET_WORK_DURATION_NANOS,
          nanoTime = System::nanoTime,
          isQueueIdle = queue::isIdle,
          report = ::report,
      )

  private fun report(durationNanos: Long) {
    if (closed) {
      return
    }
    try {
      session.reportActualWorkDuration(durationNanos)
    } catch (e: RuntimeException) {
      FLog.w(ReactConstants.TAG, "Stopping performance hints after a failed report", e)
      close()
    }
  }

  fun close() {
    if (!closed) {
      closed = true
      session.close()
    }
  }

  companion object {
    /**
     * Half a 60 Hz frame. A burst that takes longer leaves too little of the frame to mount and
     * draw its result, so the system is asked to run the thread faster.
     */
    private const val TARGET_WORK_DURATION_NANOS = 8_000_000L

    /**
     * Creates a hint session for the calling thread, which must be the thread that runs [queue].
     * Returns null when the device does not support performance hints.
     */
    fun createForCurrentThread(
        context: Context,
        queue: MessageQueue,
    ): MessageQueueThreadPerformanceHint? {
      return try {
        val manager = context.getSystemService(PerformanceHintManager::class.java) ?: return null
        val session =
            manager.createHintSession(intArrayOf(Process.myTid()), TARGET_WORK_DURATION_NANOS)
                ?: return null
        MessageQueueThreadPerformanceHint(session, queue)
      } catch (e: RuntimeException) {
        FLog.w(ReactConstants.TAG, "Could not create a performance hint session", e)
        null
      }
    }
  }
}
