/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.fresco

import java.util.concurrent.CountDownLatch
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicInteger
import org.assertj.core.api.Assertions.assertThat
import org.junit.Before
import org.junit.Test

class ImageRequestLimiterTest {
  private lateinit var limiter: ImageRequestLimiter
  private val started = mutableListOf<ImageRequestLimiter.Ticket>()

  @Before
  fun setUp() {
    limiter = ImageRequestLimiter(baseLimit = 5, maxLimit = 10)
    started.clear()
  }

  private fun submit(count: Int, host: String = "a.example"): List<ImageRequestLimiter.Ticket> =
      List(count) { limiter.submit(host) { started.add(it) } }

  private fun running(host: String = "a.example"): Int =
      started.count { it.host == host } - finishedCount[host].orZero()

  private val finishedCount = HashMap<String, Int>()

  private fun Int?.orZero(): Int = this ?: 0

  private fun complete(ticket: ImageRequestLimiter.Ticket, contentLength: Long) {
    ticket.onResponse(contentLength)
    ticket.finish()
    finishedCount[ticket.host] = finishedCount[ticket.host].orZero() + 1
  }

  @Test
  fun startsAtBaseLimit() {
    submit(12)

    assertThat(running()).isEqualTo(5)
  }

  @Test
  fun smallImageRaisesHostToMaxLimit() {
    submit(20)

    complete(started[0], contentLength = 50 * 1024)

    assertThat(running()).isEqualTo(10)
  }

  @Test
  fun largeImageLowersHostToBaseLimit() {
    submit(20)
    complete(started[0], contentLength = 50 * 1024)
    val startedBefore = started.size

    complete(started[1], contentLength = 4L * 1024 * 1024)

    // 9 are still running, above the base limit, so nothing new starts.
    assertThat(started.size).isEqualTo(startedBefore)
    assertThat(running()).isEqualTo(9)
  }

  @Test
  fun unknownSizeKeepsBaseLimit() {
    submit(12)

    complete(started[0], contentLength = 0)

    assertThat(running()).isEqualTo(5)
  }

  @Test
  fun failureDoesNotChangeLimit() {
    submit(20)
    complete(started[0], contentLength = 50 * 1024)

    started[1].finish()
    finishedCount["a.example"] = finishedCount["a.example"].orZero() + 1

    assertThat(running()).isEqualTo(10)
  }

  @Test
  fun hostsHaveSeparateLimits() {
    submit(8, host = "a.example")
    submit(2, host = "b.example")

    assertThat(running("a.example")).isEqualTo(5)
    assertThat(running("b.example")).isEqualTo(2)
  }

  @Test
  fun queuedRequestCanBeCancelled() {
    val tickets = submit(6)

    assertThat(tickets[5].cancelIfQueued()).isTrue()
    assertThat(tickets[0].cancelIfQueued()).isFalse()
    complete(started[0], contentLength = 0)

    // The cancelled request never starts.
    assertThat(started).doesNotContain(tickets[5])
  }

  @Test
  fun finishIsIdempotent() {
    submit(7)
    started[0].finish()
    started[0].finish()

    // One slot was freed, so only one queued request started.
    assertThat(started.size).isEqualTo(6)
  }

  @Test
  fun smallImageLimitIsInclusive() {
    submit(20)

    complete(started[0], contentLength = ImageRequestLimiter.SMALL_IMAGE_BYTES)
    assertThat(running()).isEqualTo(10)

    complete(started[1], contentLength = ImageRequestLimiter.SMALL_IMAGE_BYTES + 1)
    // Lowered back to 5: 9 still run and nothing new starts.
    assertThat(running()).isEqualTo(9)
  }

  @Test
  fun raisedHostKeepsItsLimitWhenIdle() {
    submit(1, host = "a.example")
    complete(started[0], contentLength = 50 * 1024)

    submit(12, host = "a.example")

    assertThat(running()).isEqualTo(10)
  }

  @Test
  fun idleHostStartsAgainAtBaseLimit() {
    submit(1, host = "a.example")
    complete(started[0], contentLength = 4L * 1024 * 1024)

    submit(12, host = "a.example")

    assertThat(running()).isEqualTo(5)
  }

  @Test
  fun concurrentRequestsNeverExceedLimit() {
    val stressLimiter = ImageRequestLimiter(baseLimit = 5, maxLimit = 10)
    val running = AtomicInteger()
    val peak = AtomicInteger()
    val total = 400
    val done = CountDownLatch(total)
    val pool = Executors.newFixedThreadPool(16)
    repeat(total) { i ->
      pool.execute {
        stressLimiter.submit("a.example") { ticket ->
          val now = running.incrementAndGet()
          peak.accumulateAndGet(now) { a, b -> maxOf(a, b) }
          pool.execute {
            running.decrementAndGet()
            ticket.onResponse(if (i % 3 == 0) 4L * 1024 * 1024 else 50L * 1024)
            ticket.finish()
            done.countDown()
          }
        }
      }
    }

    assertThat(done.await(10, TimeUnit.SECONDS)).isTrue()
    pool.shutdownNow()
    assertThat(peak.get()).isLessThanOrEqualTo(10)
  }
}
