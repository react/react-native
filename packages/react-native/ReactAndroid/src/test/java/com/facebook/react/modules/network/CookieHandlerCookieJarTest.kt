/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION_ERROR") // Conflicting okhttp versions

package com.facebook.react.modules.network

import android.util.Log
import java.io.IOException
import java.net.CookieHandler
import java.net.URI
import okhttp3.Cookie
import okhttp3.HttpUrl
import okhttp3.JavaNetCookieJar
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.shadows.ShadowLog

/** Compares [CookieHandlerCookieJar] with `JavaNetCookieJar` from the same OkHttp version. */
@RunWith(RobolectricTestRunner::class) // Records what FLog writes to android.util.Log
class CookieHandlerCookieJarTest {

  private val url = checkNotNull(HttpUrl.parse("https://www.example.com/path"))

  @Test
  fun testSavesCookiesAsJavaNetCookieJarDoes() {
    val cookies =
        listOf(
                "host=1",
                "persistent=3; Max-Age=3600",
                "expired=4; Max-Age=0",
            )
            .map { checkNotNull(Cookie.parse(url, it)) } +
            listOf(
                // Built, not parsed: parsing a Domain attribute needs OkHttp 5's public suffix
                // list, an Android asset that these tests don't load.
                Cookie.Builder()
                    .name("shared")
                    .value("2")
                    .domain("example.com")
                    .path("/")
                    .secure()
                    .httpOnly()
                    .build(),
                // A built value can hold the domain attribute's text.
                Cookie.Builder().name("built").value("a; domain=b").domain("example.com").build(),
            )

    val ours = FakeCookieHandler()
    val theirs = FakeCookieHandler()
    CookieHandlerCookieJar(ours).saveFromResponse(url, cookies)
    JavaNetCookieJar(theirs).saveFromResponse(url, cookies)

    assertThat(ours.saved).isEqualTo(theirs.saved)
    assertThat(ours.saved.getValue("Set-Cookie")[3]).contains("; domain=.example.com")
    assertThat(ours.saved.getValue("Set-Cookie")[4])
        .startsWith("built=a; domain=b; domain=.example.com")
  }

  @Test
  fun testLoadsCookiesAsJavaNetCookieJarDoes() {
    val handler =
        FakeCookieHandler(
            mapOf(
                "Cookie" to listOf("a=1; b=\"2\"; \$Version=1, c ; d= 4 "),
                "cookie2" to listOf("e=5"),
                "Set-Cookie" to listOf("ignored=6"),
            ),
        )

    val ours = CookieHandlerCookieJar(handler).loadForRequest(url)

    assertThat(ours).isEqualTo(JavaNetCookieJar(handler).loadForRequest(url))
    assertThat(ours.map { "${it.name()}=${it.value()}" })
        .containsExactly("a=1", "b=2", "c=", "d=4", "e=5")
    assertThat(ours).allMatch { it.domain() == "www.example.com" }
  }

  @Test
  fun testLoadsValuesThatJavaNetCookieJarRejectsBeforeOkHttp5() {
    // Before OkHttp 5, JavaNetCookieJar throws on these, so this test checks the values directly.
    val handler = FakeCookieHandler(mapOf("Cookie" to listOf("lone=\"; spaced=\"abc \"")))

    val cookies = CookieHandlerCookieJar(handler).loadForRequest(url)

    assertThat(cookies.map { "${it.name()}=${it.value()}" })
        .containsExactly("lone=\"", "spaced=abc")
  }

  @Test
  fun testSkipsCookiesThatCookieBuilderRejects() {
    // Every OkHttp version's Cookie.Builder rejects a name that starts with a vertical tab.
    val handler = FakeCookieHandler(mapOf("Cookie" to listOf("\u000Bx=1; a=1")))

    val cookies = CookieHandlerCookieJar(handler).loadForRequest(url)

    assertThat(cookies.map { "${it.name()}=${it.value()}" }).containsExactly("a=1")
    assertThat(warnings()).anyMatch {
      it.startsWith("Skipped a cookie OkHttp rejects for https://www.example.com/...")
    }
  }

  @Test
  fun testHandlerFailuresAreNotThrown() {
    val jar = CookieHandlerCookieJar(FakeCookieHandler(fail = true))

    jar.saveFromResponse(url, listOf(checkNotNull(Cookie.parse(url, "a=1"))))

    assertThat(jar.loadForRequest(url)).isEmpty()
    assertThat(warnings())
        .anyMatch { it.startsWith("Saving cookies failed for https://www.example.com/...") }
        .anyMatch { it.startsWith("Loading cookies failed for https://www.example.com/...") }
    assertThat(CookieHandlerCookieJar(FakeCookieHandler()).loadForRequest(url)).isEmpty()
  }

  private fun warnings(): List<String> =
      ShadowLog.getLogs().filter { it.type == Log.WARN }.map { it.msg }

  private class FakeCookieHandler(
      private val stored: Map<String, List<String>> = emptyMap(),
      private val fail: Boolean = false,
  ) : CookieHandler() {
    var saved: Map<String, List<String>> = emptyMap()

    override fun get(uri: URI, headers: Map<String, List<String>>): Map<String, List<String>> {
      if (fail) throw IOException("get failed")
      return stored
    }

    override fun put(uri: URI, headers: Map<String, List<String>>) {
      if (fail) throw IOException("put failed")
      saved = headers
    }
  }
}
