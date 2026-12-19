/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.devsupport

import android.net.Uri
import com.facebook.react.devsupport.DevServerHelper.PackagerCommandListener
import com.facebook.react.devsupport.interfaces.DevBundleDownloadListener
import com.facebook.react.packagerconnection.PackagerConnectionSettings
import com.facebook.react.packagerconnection.ReconnectingWebSocket
import java.io.File
import java.util.ArrayDeque
import java.util.concurrent.CompletableFuture
import java.util.concurrent.Executor
import java.util.concurrent.FutureTask
import java.util.concurrent.ThreadPoolExecutor
import java.util.concurrent.TimeUnit
import okhttp3.OkHttpClient
import okhttp3.Protocol
import okhttp3.Response
import okhttp3.ResponseBody
import org.assertj.core.api.Assertions.assertThat
import org.assertj.core.api.Assertions.assertThatThrownBy
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.MockedConstruction
import org.mockito.Mockito.mockConstruction
import org.mockito.kotlin.doAnswer
import org.mockito.kotlin.mock
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment

@RunWith(RobolectricTestRunner::class)
class DevServerHelperTest {
  private lateinit var helper: DevServerHelper
  private lateinit var sockets: MockedConstruction<ReconnectingWebSocket>
  private val settings: PackagerConnectionSettings = mock()
  private val peers = mutableListOf<Peer>()
  private val listener: PackagerCommandListener = mock()
  private val pending = ArrayDeque<Runnable>()
  private var onConnect: () -> Unit = {}
  private val inspectors = mutableListOf<FakeInspector>()

  @Before
  fun setUp() {
    whenever(settings.debugServerHost).thenReturn("localhost:8083")
    whenever(settings.packageName).thenReturn("com.example.test")
    sockets = mockSockets()
    helper = DevServerHelper(mock(), RuntimeEnvironment.getApplication(), settings)
    helper.packagerConnectionExecutor = Executor { pending.add(it) }
    helper.inspectorConnectionFactory = {
      FakeInspector(settings.debugServerHost).also { inspectors.add(it) }
    }
  }

  @After
  fun tearDown() {
    try {
      helper.closePackagerConnection()
      helper.closeInspectorConnection()
      runPending()
    } finally {
      sockets.close()
    }
  }

  @Test
  fun defaultExecutorRunsTasksOnOneNamedThread() {
    val executor =
        DevServerHelper(mock(), RuntimeEnvironment.getApplication(), settings)
            .packagerConnectionExecutor as ThreadPoolExecutor
    assertThat(executor.maximumPoolSize).isEqualTo(1)

    val threadName = FutureTask { Thread.currentThread().name }
    executor.execute(threadName)
    assertThat(threadName.get(10, TimeUnit.SECONDS)).isEqualTo("ReactPackagerConnection")
  }

  @Test
  fun repeatedOpenCreatesOnlyOneConnection() {
    helper.openPackagerConnection("test", listener)
    helper.openPackagerConnection("test", listener)
    runPending()

    assertThat(peers).hasSize(1)
    assertThat(connectedPeers()).hasSize(1)
  }

  @Test
  fun closeQueuedAfterOpenRetiresTheClient() {
    helper.openPackagerConnection("test", listener)
    helper.closePackagerConnection()
    runPending()

    assertThat(peers).hasSize(1)
    assertThat(connectedPeers()).isEmpty()
  }

  @Test
  fun failedStartupThrowsAndAllowsRetry() {
    val failure = IllegalStateException("WebSocket startup failed")
    onConnect = { throw failure }
    helper.openPackagerConnection("test", listener)
    assertThatThrownBy { runPending() }.isSameAs(failure)
    assertThat(peers).hasSize(1)
    assertThat(connectedPeers()).isEmpty()

    onConnect = {}
    helper.openPackagerConnection("test", listener)
    runPending()
    assertThat(peers).hasSize(2)
    assertThat(connectedPeers()).containsExactly(peers.last())
  }

  @Test
  fun openAfterHostChangeWithoutCloseUsesOnlyTheNewServer() {
    helper.openPackagerConnection("test", listener)
    runPending()
    whenever(settings.debugServerHost).thenReturn("localhost:8082")
    helper.openPackagerConnection("test", listener)
    runPending()

    assertThat(peers).hasSize(2)
    assertThat(connectedPeers().map { it.port }).containsExactly(8082)
    connectedPeers().single().receiveReload()
    verify(listener).onPackagerReloadCommand()
  }

  @Test
  fun repeatedInspectorOpenCreatesOnlyOneConnection() {
    helper.openInspectorConnection()
    helper.openInspectorConnection()
    runPending()

    assertThat(inspectors).hasSize(1)
    assertThat(inspectors.single().connected).isTrue()
  }

  @Test
  fun inspectorCloseQueuedAfterOpenRetiresTheConnection() {
    helper.openInspectorConnection()
    helper.closeInspectorConnection()
    runPending()

    assertThat(inspectors).hasSize(1)
    assertThat(inspectors.single().connected).isFalse()
  }

  @Test
  fun inspectorOpenAfterHostChangeUsesOnlyTheNewServer() {
    helper.openInspectorConnection()
    runPending()
    whenever(settings.debugServerHost).thenReturn("localhost:8082")
    helper.openInspectorConnection()
    runPending()

    assertThat(inspectors.map { it.host }).containsExactly("localhost:8083", "localhost:8082")
    assertThat(inspectors.filter { it.connected }.map { it.host }).containsExactly("localhost:8082")
  }

  private fun runPending() {
    while (true) {
      val task = pending.poll() ?: return
      task.run()
    }
  }

  private fun mockSockets(): MockedConstruction<ReconnectingWebSocket> =
      mockConstruction(ReconnectingWebSocket::class.java) { socket, construction ->
        val peer =
            Peer(
                construction.arguments()[0] as String,
                construction.arguments()[1] as ReconnectingWebSocket.MessageCallback,
            )
        val connectionCallback =
            construction.arguments()[2] as ReconnectingWebSocket.ConnectionCallback
        peers.add(peer)
        doAnswer {
              onConnect()
              peer.connected = true
            }
            .whenever(socket)
            .connect()
        doAnswer {
              peer.connected = false
              connectionCallback.onDisconnected()
            }
            .whenever(socket)
            .closeQuietly()
      }

  private fun connectedPeers(): List<Peer> = peers.filter { it.connected }

  private class FakeInspector(val host: String) : IInspectorPackagerConnection {
    var connected = false

    override fun connect() {
      connected = true
    }

    override fun closeQuietly() {
      connected = false
    }

    override fun sendEventToAllConnections(event: String?) = Unit
  }

  private class Peer(val url: String, val callback: ReconnectingWebSocket.MessageCallback) {
    @Volatile var connected = false
    val port: Int
      get() = Uri.parse(url).port

    fun receiveReload() {
      callback.onMessage("""{"version":2,"method":"reload"}""")
    }

    override fun toString(): String = url
  }
}

class BundleContentLocationTest {
  private val url = "http://localhost:8081/app/index.bundle?platform=android"

  @Test
  fun readsLocationFromPlainResponseAndFinalMultipartChunk() {
    val canonical = "$url&revision=abc"
    val plain = download("application/javascript", "bundle", canonical)
    val multipart =
        download(
            "multipart/mixed; boundary=\"part\"",
            "\r\n--part\r\nContent-Type: application/javascript\r\nContent-Location: $canonical\r\n\r\nbundle\r\n--part--\r\n",
            null,
        )
    for (info in listOf(plain, multipart)) {
      assertThat(info.url).isEqualTo(url)
      assertThat(info.contentLocation).isEqualTo(canonical)
    }
  }

  @Test
  fun acceptsSameOriginAbsoluteAndRelativeLocations() {
    val canonical = "$url&revision=abc"
    assertThat(BundleDownloader.resolveContentLocation(url, canonical)).isEqualTo(canonical)
    assertThat(
            BundleDownloader.resolveContentLocation(
                url,
                "index.bundle?platform=android&revision=abc",
            )
        )
        .isEqualTo(canonical)
    assertThat(BundleDownloader.resolveContentLocation(url, "?platform=android&revision=abc"))
        .isEqualTo(canonical)
  }

  @Test
  fun preservesJscSafeUrls() {
    val canonical = "http://localhost:8081/app/index.bundle//&platform=android&revision=abc"
    assertThat(BundleDownloader.resolveContentLocation(url, canonical)).isEqualTo(canonical)
  }

  @Test
  fun ignoresMissingInvalidAndCrossOriginLocations() {
    for (location in
        listOf(null, "", "bad url", "file:///bundle", "//other/app", "http://localhost:1234/app")) {
      assertThat(BundleDownloader.resolveContentLocation(url, location)).isNull()
    }
  }

  @Suppress("DEPRECATION", "DEPRECATION_ERROR")
  private fun download(type: String, data: String, location: String?): BundleDownloader.BundleInfo {
    val client =
        OkHttpClient.Builder()
            .addInterceptor { chain ->
              Response.Builder()
                  .request(chain.request())
                  .protocol(Protocol.HTTP_1_1)
                  .code(200)
                  .message("OK")
                  .header("Content-Type", type)
                  .apply { if (location != null) header("Content-Location", location) }
                  .body(ResponseBody.create(null, data))
                  .build()
            }
            .build()
    val file = File.createTempFile("download", ".bundle")
    val info = BundleDownloader.BundleInfo()
    val result = CompletableFuture<Unit>()
    try {
      BundleDownloader(client)
          .downloadBundleFromURL(
              object : DevBundleDownloadListener {
                override fun onSuccess() {
                  result.complete(Unit)
                }

                override fun onFailure(cause: Exception) {
                  result.completeExceptionally(cause)
                }

                override fun onProgress(status: String?, done: Int?, total: Int?, percent: Int?) =
                    Unit
              },
              file,
              url,
              info,
          )
      result.get(10, TimeUnit.SECONDS)
      assertThat(file.readText()).isEqualTo("bundle")
      return info
    } finally {
      file.delete()
    }
  }
}
