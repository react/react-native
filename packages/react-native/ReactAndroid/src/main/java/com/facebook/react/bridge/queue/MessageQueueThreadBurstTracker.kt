/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.bridge.queue

/**
 * Splits the messages of a [MessageQueueThreadHandler] into bursts and reports how long each burst
 * took. A burst is the run of messages handled back to back until the queue has nothing left that
 * is due.
 *
 * A burst's duration is reported when the next burst starts, not when it ends. The performance hint
 * service drops a session's boost when no reports arrive for a while, so a report sent at the end
 * of a burst has usually expired by the time the next burst starts. Sent when work resumes, it
 * applies to the work that is starting. Work that keeps the queue busy for longer than
 * [longWorkNanos] is also reported while it runs.
 */
internal class MessageQueueThreadBurstTracker(
    private val longWorkNanos: Long,
    private val nanoTime: () -> Long,
    private val isQueueIdle: () -> Boolean,
    private val report: (durationNanos: Long) -> Unit,
) : MessageQueueThreadHandler.DispatchListener {
  private var inBurst = false
  private var burstStartNanos = 0L
  private var unreportedNanos = 0L

  override fun onMessageStart() {
    if (inBurst) {
      return
    }
    inBurst = true
    burstStartNanos = nanoTime()
    if (unreportedNanos > 0) {
      report(minOf(unreportedNanos, MAX_REPORTED_NANOS))
      unreportedNanos = 0L
    }
  }

  override fun onMessageEnd() {
    if (!inBurst) {
      return
    }
    val now = nanoTime()
    val elapsed = now - burstStartNanos
    if (isQueueIdle()) {
      inBurst = false
      unreportedNanos = elapsed
    } else if (elapsed >= longWorkNanos) {
      report(minOf(elapsed, MAX_REPORTED_NANOS))
      burstStartNanos = now
    }
  }

  private companion object {
    /** Caps a single report, in case a burst stays open across an idle period. */
    const val MAX_REPORTED_NANOS = 1_000_000_000L
  }
}
