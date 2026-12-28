/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION_ERROR") // Conflicting okhttp versions

package com.facebook.react.modules.network

import android.util.Log
import com.facebook.react.common.ReactConstants
import java.io.IOException
import java.net.CookieHandler
import java.net.URI
import okhttp3.Cookie
import okhttp3.HttpUrl
import okhttp3.JavaNetCookieJar
import okhttp3.Request
import org.assertj.core.api.Assertions.assertThat
import org.assertj.core.api.Assertions.assertThatThrownBy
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
  fun testSkipsCookiesWhoseNameStartsWithAVerticalTab() {
    // The name is trimmed of ASCII whitespace only, so the vertical tab stays and fails the
    // header-character check.
    val handler = FakeCookieHandler(mapOf("Cookie" to listOf("\u000Bx=1; a=1")))

    val cookies = CookieHandlerCookieJar(handler).loadForRequest(url)

    assertThat(cookies.map { "${it.name()}=${it.value()}" }).containsExactly("a=1")
    assertThat(warnings())
        .containsExactly("Skipped a cookie OkHttp rejects for https://www.example.com/...")
  }

  @Test
  fun testSkipsCookiesWithInvalidRequestHeaderCharacters() {
    // Cookie.Builder accepts Unicode, but OkHttp rejects it when constructing the Cookie header.
    val unicodeCookie =
        Cookie.Builder().name("unicode").value("caf\u00e9").domain(url.host()).build()
    assertThatThrownBy {
          Request.Builder()
              .url(url)
              .header("Cookie", "${unicodeCookie.name()}=${unicodeCookie.value()}")
              .build()
        }
        .isInstanceOf(IllegalArgumentException::class.java)

    val handler =
        FakeCookieHandler(
            mapOf(
                "Cookie" to
                    listOf(
                        "ctrl\u0007name=1; ctrlval=a\u001Fb; " +
                            "del\u007Fname=1; delval=a\u007Fb; " +
                            "uni\u00e9name=1; unival=caf\u00e9; " +
                            "ok=1",
                    ),
            ),
        )

    val cookies = CookieHandlerCookieJar(handler).loadForRequest(url)

    assertThat(cookies.map { "${it.name()}=${it.value()}" }).containsExactly("ok=1")
    assertThat(warnings()).hasSize(6).allMatch {
      it == "Skipped a cookie OkHttp rejects for https://www.example.com/..."
    }
  }

  @Test
  fun testAllowsValidRequestHeaderCharacters() {
    val handler =
        FakeCookieHandler(
            mapOf("Cookie" to listOf("a b=c d; tab\tname=x\ty; tilde=~!@#")),
        )

    val cookies = CookieHandlerCookieJar(handler).loadForRequest(url)

    assertThat(cookies.map { "${it.name()}=${it.value()}" })
        .containsExactly("a b=c d", "tab\tname=x\ty", "tilde=~!@#")
    val header = cookies.joinToString("; ") { "${it.name()}=${it.value()}" }
    val request = Request.Builder().url(url).header("Cookie", header).build()
    assertThat(request.header("Cookie")).isEqualTo(header)
  }

  @Test
  fun testRedactsUrlCredentialsAndCookieContentsInWarnings() {
    val urlWithCredentials =
        checkNotNull(
            HttpUrl.parse("https://user:secret-pass@www.example.com/private/path?token=abc"),
        )
    val badCookieJar =
        CookieHandlerCookieJar(
            FakeCookieHandler(mapOf("Cookie" to listOf("bad\u00e9=secret-cookie-value"))),
        )
    assertThat(badCookieJar.loadForRequest(urlWithCredentials)).isEmpty()

    val failingJar = CookieHandlerCookieJar(FakeCookieHandler(fail = true))
    failingJar.saveFromResponse(
        urlWithCredentials,
        listOf(checkNotNull(Cookie.parse(urlWithCredentials, "a=1"))),
    )
    assertThat(failingJar.loadForRequest(urlWithCredentials)).isEmpty()

    val allWarnings = warnings()
    assertThat(allWarnings).hasSize(3)
    assertThat(allWarnings[0])
        .isEqualTo("Skipped a cookie OkHttp rejects for https://www.example.com/...")
    assertThat(allWarnings[1]).startsWith("Saving cookies failed for https://www.example.com/...")
    assertThat(allWarnings[2]).startsWith("Loading cookies failed for https://www.example.com/...")
    assertThat(allWarnings).noneMatch {
      it.contains("user") ||
          it.contains("secret-pass") ||
          it.contains("/private") ||
          it.contains("token=abc") ||
          it.contains("bad\u00e9") ||
          it.contains("secret-cookie-value")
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
      ShadowLog.getLogs()
          .filter { it.type == Log.WARN && it.tag.substringAfterLast(':') == ReactConstants.TAG }
          .map { it.msg }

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
