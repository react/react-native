/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.packagerconnection

import com.facebook.react.packagerconnection.ReconnectingWebSocket.ConnectionCallback
import com.facebook.react.packagerconnection.ReconnectingWebSocket.MessageCallback
import okhttp3.Protocol
import okhttp3.Request
import okhttp3.Response
import okhttp3.WebSocket
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.any
import org.mockito.kotlin.eq
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.verify
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)
class ReconnectingWebSocketTest {
  private val messageCallback: MessageCallback = mock()
  private val connectionCallback: ConnectionCallback = mock()
  private val socket = ReconnectingWebSocket(URL, messageCallback, connectionCallback)

  @Test
  fun socketThatOpensAfterCloseIsClosedAndNotReported() {
    val webSocket: WebSocket = mock()
    socket.closeQuietly()

    socket.onOpen(webSocket, response())

    verify(webSocket).close(eq(1_000), any())
    verify(connectionCallback, never()).onConnected()
  }

  @Test
  fun messagesAfterCloseAreDropped() {
    val webSocket: WebSocket = mock()
    socket.onOpen(webSocket, response())
    socket.closeQuietly()

    socket.onMessage(webSocket, """{"version":2,"method":"reload"}""")

    verify(messageCallback, never()).onMessage(any<String>())
  }

  private fun response(): Response =
      Response.Builder()
          .request(Request.Builder().url(URL).build())
          .protocol(Protocol.HTTP_1_1)
          .code(101)
          .message("Switching Protocols")
          .build()

  private companion object {
    private const val URL = "ws://localhost:8081/message"
  }
}
