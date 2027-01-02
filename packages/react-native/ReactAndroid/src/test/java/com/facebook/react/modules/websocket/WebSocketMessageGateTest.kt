/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.websocket

import java.util.concurrent.FutureTask
import java.util.concurrent.TimeUnit
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Test

class WebSocketMessageGateTest {
  @Test
  fun waitsForJSWhenTooManyMessagesArePending() {
    val gate = WebSocketMessageGate(maxMessages = 2, maxSize = 100)
    assertTrue(gate.acquire(1))
    assertTrue(gate.acquire(1))
    val reader = acquireInBackground(gate, 1)
    gate.release(1)
    assertTrue(reader.get(5, TimeUnit.SECONDS))
  }

  @Test
  fun waitsForJSWhenPendingMessagesAreTooLarge() {
    val gate = WebSocketMessageGate(maxMessages = 10, maxSize = 100)
    assertTrue(gate.acquire(60))
    assertTrue(gate.acquire(40))
    val reader = acquireInBackground(gate, 50)
    gate.release(60)
    assertTrue(reader.get(5, TimeUnit.SECONDS))
  }

  @Test(timeout = 5000)
  fun letsAnOversizedMessageThroughOnItsOwn() {
    val gate = WebSocketMessageGate(maxMessages = 10, maxSize = 100)
    assertTrue(gate.acquire(1000))
    val reader = acquireInBackground(gate, 0)
    gate.release(1000)
    assertTrue(reader.get(5, TimeUnit.SECONDS))
  }

  @Test
  fun dropsTheWaitingMessageAndLaterOnesOnceShut() {
    val gate = WebSocketMessageGate(maxMessages = 1, maxSize = 100)
    assertTrue(gate.acquire(1))
    val reader = acquireInBackground(gate, 1)
    gate.shut()
    assertFalse(reader.get(5, TimeUnit.SECONDS))
    // JS can still finish the message it had before the connection ended.
    gate.release(1)
    assertFalse(gate.acquire(1))
  }

  @Test
  fun interruptDoesNotLoseTheMessage() {
    val gate = WebSocketMessageGate(maxMessages = 1, maxSize = 100)
    assertTrue(gate.acquire(1))
    val reader = FutureTask { gate.acquire(1) }
    val thread = Thread(reader).apply { start() }
    awaitBlocked(thread)
    thread.interrupt()
    awaitBlocked(thread)
    assertFalse(reader.isDone)
    gate.release(1)
    assertTrue(reader.get(5, TimeUnit.SECONDS))
  }

  private fun acquireInBackground(gate: WebSocketMessageGate, size: Long): FutureTask<Boolean> {
    val reader = FutureTask { gate.acquire(size) }
    awaitBlocked(Thread(reader).apply { start() })
    return reader
  }
}

/** Waits until [thread] is parked, so that a test doesn't pass before the reader got to wait. */
internal fun awaitBlocked(thread: Thread) {
  val deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(5)
  while (thread.state != Thread.State.WAITING) {
    if (System.nanoTime() > deadline) fail("The reader didn't wait, it is ${thread.state}")
    Thread.sleep(1)
  }
}
