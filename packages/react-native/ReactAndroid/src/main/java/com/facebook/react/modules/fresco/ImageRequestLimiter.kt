/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.fresco

import java.util.concurrent.atomic.AtomicBoolean

/**
 * Limits how many image downloads run at once per host.
 *
 * A host starts at [baseLimit]. Once it returns a small image (at most [smallImageBytes]), it gets
 * [maxLimit], so a screen of thumbnails downloads in parallel. A large image or one of unknown size
 * sets it back to [baseLimit], so the first large image doesn't share bandwidth with more
 * downloads. Failed and cancelled downloads don't change the limit. Requests over the limit wait in
 * a queue without holding a thread.
 */
internal class ImageRequestLimiter(
    private val baseLimit: Int,
    private val maxLimit: Int,
    private val smallImageBytes: Long = SMALL_IMAGE_BYTES,
) {
  private class HostState(var limit: Int) {
    var running = 0
    val queue = ArrayDeque<Ticket>()
  }

  /** A request admitted to, or waiting for, a slot of its host. */
  inner class Ticket internal constructor(val host: String, private val start: (Ticket) -> Unit) {
    private val finished = AtomicBoolean(false)

    /** Updates the host's limit from the size of the response, before its body is read. */
    fun onResponse(contentLength: Long) {
      synchronized(hosts) {
        val state = hosts[host] ?: return
        state.limit = if (contentLength in 1..smallImageBytes) maxLimit else baseLimit
      }
      drain(host)
    }

    /** Frees this request's slot. Safe to call more than once. */
    fun finish() {
      if (!finished.compareAndSet(false, true)) {
        return
      }
      synchronized(hosts) {
        val state = hosts[host] ?: return
        state.running--
        if (state.running == 0 && state.queue.isEmpty() && state.limit == baseLimit) {
          hosts.remove(host)
        }
      }
      drain(host)
    }

    /** Removes this request from the queue. Returns false if it has already started. */
    fun cancelIfQueued(): Boolean =
        synchronized(hosts) {
          val state = hosts[host] ?: return false
          val removed = state.queue.remove(this)
          if (removed && state.running == 0 && state.queue.isEmpty() && state.limit == baseLimit) {
            hosts.remove(host)
          }
          removed
        }

    internal fun run() {
      start(this)
    }
  }

  private val hosts = HashMap<String, HostState>()

  /**
   * Runs [start] now if [host] is below its limit, or once a slot frees up. [start] gets the
   * ticket, on which the caller reports [Ticket.onResponse] and [Ticket.finish].
   */
  fun submit(host: String, start: (Ticket) -> Unit): Ticket {
    val ticket = Ticket(host, start)
    val startNow =
        synchronized(hosts) {
          val state = hosts.getOrPut(host) { HostState(baseLimit) }
          if (state.running < state.limit) {
            state.running++
            true
          } else {
            state.queue.addLast(ticket)
            false
          }
        }
    if (startNow) {
      ticket.run()
    }
    return ticket
  }

  private fun drain(host: String) {
    while (true) {
      val next =
          synchronized(hosts) {
            val state = hosts[host] ?: return
            if (state.running < state.limit && state.queue.isNotEmpty()) {
              state.running++
              state.queue.removeFirst()
            } else {
              null
            }
          } ?: return
      next.run()
    }
  }

  internal companion object {
    /** OkHttp's default number of requests per host. */
    const val DEFAULT_REQUESTS_PER_HOST: Int = 5

    /** Images up to this size raise their host's limit. */
    const val SMALL_IMAGE_BYTES: Long = 256 * 1024
  }
}
