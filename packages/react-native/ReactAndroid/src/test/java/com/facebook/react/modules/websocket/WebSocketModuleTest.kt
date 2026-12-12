/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.websocket

import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReadableMap
import com.facebook.testutils.shadows.ShadowArguments
import java.net.URI
import java.util.concurrent.ExecutorService
import okhttp3.Dispatcher
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.Mockito.verifyNoInteractions
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.eq
import org.mockito.kotlin.mock
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@Config(shadows = [ShadowArguments::class])
@RunWith(RobolectricTestRunner::class)
class WebSocketModuleTest {

  private fun getCookieLookupUri(uri: String): URI {
    val method =
        WebSocketModule.Companion::class
            .java
            .getDeclaredMethod(
                "getCookieLookupUri",
                String::class.java,
            )
    method.isAccessible = true
    return method.invoke(WebSocketModule.Companion, uri) as URI
  }

  @Test
  fun getCookieLookupUri_keepsPathForCookieMatching() {
    val uri = getCookieLookupUri("wss://my.domain/signal-r/hubs/messages")

    assertThat(uri.toString()).isEqualTo("https://my.domain/signal-r/hubs/messages")
  }

  @Test
  fun getCookieLookupUri_keepsPortAndDropsQuery() {
    val uri = getCookieLookupUri("ws://my.domain:8080/path?token=abc")

    assertThat(uri.toString()).isEqualTo("http://my.domain:8080/path")
  }

  @Test
  fun connectAfterInvalidationEmitsFailure() {
    val context = mock<ReactApplicationContext>()
    whenever(context.hasActiveReactInstance()).thenReturn(true)
    val module = WebSocketModule(context)
    module.invalidate()

    val executor = mock<ExecutorService>()
    WebSocketModule.setCustomClientBuilder { it.dispatcher(Dispatcher(executor)) }
    try {
      module.connect("ws://localhost/", null, null, 6.0)
    } finally {
      WebSocketModule.setCustomClientBuilder(null)
    }
    verifyNoInteractions(executor)

    val event = argumentCaptor<ReadableMap>()
    verify(context).emitDeviceEvent(eq("websocketFailed"), event.capture())
    assertThat(event.firstValue.getInt("id")).isEqualTo(6)
    assertThat(event.firstValue.getString("message"))
        .isEqualTo("WebSocket module has been invalidated")
  }
}
