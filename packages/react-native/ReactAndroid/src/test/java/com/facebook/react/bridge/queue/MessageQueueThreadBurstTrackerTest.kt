/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.bridge.queue

import org.assertj.core.api.Assertions.assertThat
import org.junit.Test

class MessageQueueThreadBurstTrackerTest {
  private var now = 0L
  private var idle = true
  private val reports = mutableListOf<Long>()
  private val tracker =
      MessageQueueThreadBurstTracker(
          longWorkNanos = 8_000_000L,
          nanoTime = { now },
          isQueueIdle = { idle },
          report = { reports.add(it) },
      )

  private fun message(durationNanos: Long, idleAfter: Boolean = true) {
    tracker.onMessageStart()
    now += durationNanos
    idle = idleAfter
    tracker.onMessageEnd()
  }

  @Test
  fun firstBurst_isNotReportedUntilTheNextOneStarts() {
    message(5_000_000L)
    assertThat(reports).isEmpty()

    now += 100_000_000L
    message(1_000_000L)
    assertThat(reports).containsExactly(5_000_000L)
  }

  @Test
  fun burstDuration_isReportedOnce() {
    message(5_000_000L)
    now += 100_000_000L
    message(1_000_000L)
    now += 100_000_000L
    message(2_000_000L)

    assertThat(reports).containsExactly(5_000_000L, 1_000_000L)
  }

  @Test
  fun messagesHandledBackToBack_formOneBurst() {
    message(2_000_000L, idleAfter = false)
    now += 500_000L
    message(3_000_000L, idleAfter = true)
    now += 100_000_000L
    message(1_000_000L)

    assertThat(reports).containsExactly(5_500_000L)
  }

  @Test
  fun emptyBurst_isNotReported() {
    message(0L)
    now += 100_000_000L
    message(1_000_000L)

    assertThat(reports).isEmpty()
  }

  @Test
  fun longWorkThatKeepsTheQueueBusy_isReportedWhileItRuns() {
    message(3_000_000L, idleAfter = false)
    assertThat(reports).isEmpty()

    message(6_000_000L, idleAfter = false)
    assertThat(reports).containsExactly(9_000_000L)

    message(4_000_000L, idleAfter = true)
    now += 100_000_000L
    message(1_000_000L)
    assertThat(reports).containsExactly(9_000_000L, 4_000_000L)
  }

  @Test
  fun reportedDuration_isCappedAtOneSecond() {
    message(5_000_000_000L)
    now += 100_000_000L
    message(1_000_000L)

    assertThat(reports).containsExactly(1_000_000_000L)
  }
}
