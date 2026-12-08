/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION_ERROR") // Conflicting okhttp versions

package com.facebook.react.modules.fresco

import com.facebook.react.modules.network.OkHttpClientFactory
import com.facebook.react.modules.network.OkHttpClientProvider
import com.facebook.react.modules.network.ReactCookieJarContainer
import okhttp3.OkHttpClient
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.mockito.kotlin.mock
import org.mockito.kotlin.whenever

class FrescoModuleImageClientTest {

  @Before
  fun setUp() {
    OkHttpClientProvider.setOkHttpClientFactory(null)
    OkHttpClientProvider.client = null
  }

  @After
  fun tearDown() {
    OkHttpClientProvider.setOkHttpClientFactory(null)
    OkHttpClientProvider.client = null
  }

  @Test
  fun keepsOkHttpDefaultLimit() {
    val client = FrescoModule.createImageClient(5)

    assertThat(client.dispatcher().maxRequestsPerHost).isEqualTo(5)
  }

  @Test
  fun raisesLimitPerHost() {
    val client = FrescoModule.createImageClient(10)

    assertThat(client.dispatcher().maxRequestsPerHost).isEqualTo(10)
    // The image pipeline forwards cookies through this cookie jar.
    assertThat(client.cookieJar()).isInstanceOf(ReactCookieJarContainer::class.java)
  }

  @Test
  fun doesNotShareDispatcherWithNetworkingClient() {
    val networkingClient = OkHttpClientProvider.getOkHttpClient()

    val imageClient = FrescoModule.createImageClient(10)

    assertThat(imageClient.dispatcher()).isNotSameAs(networkingClient.dispatcher())
    assertThat(imageClient.connectionPool()).isNotSameAs(networkingClient.connectionPool())
    assertThat(networkingClient.dispatcher().maxRequestsPerHost).isEqualTo(5)
  }

  @Test
  fun capsLimitAtOkHttpOverallLimit() {
    val client = FrescoModule.createImageClient(1000)

    assertThat(client.dispatcher().maxRequestsPerHost).isEqualTo(64)
    assertThat(client.dispatcher().maxRequests).isEqualTo(64)
  }

  @Test
  fun ignoresInvalidLimit() {
    assertThat(FrescoModule.createImageClient(0).dispatcher().maxRequestsPerHost).isEqualTo(5)
    assertThat(FrescoModule.createImageClient(-3).dispatcher().maxRequestsPerHost).isEqualTo(5)
  }

  @Test
  fun usesAppProvidedClientAsIs() {
    val appClient = OkHttpClient()
    val factory = mock<OkHttpClientFactory>()
    whenever(factory.createNewNetworkModuleClient()).thenReturn(appClient)
    OkHttpClientProvider.setOkHttpClientFactory(factory)

    val client = FrescoModule.createImageClient(10)

    assertThat(client).isSameAs(appClient)
    assertThat(appClient.dispatcher().maxRequestsPerHost).isEqualTo(5)
  }
}
