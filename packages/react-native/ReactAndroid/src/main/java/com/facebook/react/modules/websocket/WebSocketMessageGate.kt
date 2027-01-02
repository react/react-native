/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.websocket

import java.util.concurrent.locks.ReentrantLock
import kotlin.concurrent.withLock

/**
 * Limits how many received messages of one connection can wait for the JS thread.
 *
 * OkHttp reads a socket on a dedicated thread and calls the listener from it. Blocking that thread
 * in [acquire] stops it from reading, so the receive window fills up and TCP slows the sender down.
 */
internal class WebSocketMessageGate(
    private val maxMessages: Int = MAX_PENDING_MESSAGES,
    private val maxSize: Long = MAX_PENDING_SIZE,
) {
  private val lock = ReentrantLock()
  private val changed = lock.newCondition()
  private var pendingMessages = 0
  private var pendingSize = 0L
  private var shut = false

  /**
   * Waits until there is room for another message. A message larger than the limit is let through
   * once nothing else is pending.
   *
   * @return false if the connection stopped delivering messages, in which case the message must be
   *   dropped and [release] must not be called.
   */
  fun acquire(size: Long): Boolean =
      lock.withLock {
        while (!shut && isFull(size)) {
          // shut() ends the wait, so an interrupt must not lose the message.
          changed.awaitUninterruptibly()
        }
        if (shut) {
          false
        } else {
          pendingMessages++
          pendingSize += size
          true
        }
      }

  /** Makes room again after JS has handled a message of the given size. */
  fun release(size: Long): Unit =
      lock.withLock {
        pendingMessages--
        pendingSize -= size
        changed.signalAll()
      }

  /** Unblocks the reader for good, so that it can see the end of the connection. */
  fun shut(): Unit =
      lock.withLock {
        shut = true
        changed.signalAll()
      }

  private fun isFull(size: Long): Boolean =
      pendingMessages >= maxMessages || (pendingMessages > 0 && pendingSize + size > maxSize)

  internal companion object {
    const val MAX_PENDING_MESSAGES: Int = 256

    /** Characters of text messages, bytes of binary messages. */
    const val MAX_PENDING_SIZE: Long = 1024 * 1024
  }
}
