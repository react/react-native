/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION_ERROR") // Conflicting okhttp versions

package com.facebook.react.modules.network

import com.facebook.common.logging.FLog
import com.facebook.react.common.ReactConstants
import java.io.IOException
import java.net.CookieHandler
import okhttp3.Cookie
import okhttp3.CookieJar
import okhttp3.HttpUrl

/**
 * Stores OkHttp's cookies in a [CookieHandler], as `JavaNetCookieJar` from `okhttp-urlconnection`
 * does, through API that OkHttp 3, 4 and 5 share. Each `JavaNetCookieJar` release calls internals
 * of its own OkHttp major version: 4.9.2's throws `NoClassDefFoundError` on OkHttp 5.
 */
internal class CookieHandlerCookieJar(private val cookieHandler: CookieHandler) : CookieJar {

  override fun saveFromResponse(url: HttpUrl, cookies: List<Cookie>) {
    val headers = mapOf("Set-Cookie" to cookies.map { toSetCookieHeader(it) })
    try {
      cookieHandler.put(url.uri(), headers)
    } catch (e: IOException) {
      FLog.w(ReactConstants.TAG, "Saving cookies failed for ${url.redact()}", e)
    }
  }

  override fun loadForRequest(url: HttpUrl): List<Cookie> {
    val headers =
        try {
          cookieHandler.get(url.uri(), emptyMap())
        } catch (e: IOException) {
          FLog.w(ReactConstants.TAG, "Loading cookies failed for ${url.redact()}", e)
          return emptyList()
        }
    return headers
        .filterKeys {
          it.equals("Cookie", ignoreCase = true) || it.equals("Cookie2", ignoreCase = true)
        }
        .values
        .flatMap { values -> values.flatMap { decodeCookieHeader(url, it) } }
  }

  private companion object {
    private const val DOMAIN_ATTRIBUTE = "; domain="

    /**
     * [Cookie.toString], with a leading dot on the domain of a cookie that isn't host-only.
     * Handlers that follow RFC 2965, such as [java.net.CookieManager], need the dot to match
     * `www.example.com` to `example.com`.
     */
    fun toSetCookieHeader(cookie: Cookie): String {
      val header = cookie.toString()
      if (cookie.hostOnly()) {
        return header
      }
      // Search after "name=value", so a value can't be mistaken for the attribute.
      val attribute =
          header.indexOf(DOMAIN_ATTRIBUTE, cookie.name().length + 1 + cookie.value().length)
      if (attribute < 0) {
        return header
      }
      val domain = attribute + DOMAIN_ATTRIBUTE.length
      return header.substring(0, domain) + "." + header.substring(domain)
    }

    /**
     * Splits a `Cookie` request header into cookies. [Cookie.parse] can't: it reads one
     * `Set-Cookie` value.
     */
    fun decodeCookieHeader(url: HttpUrl, header: String): List<Cookie> {
      val result = mutableListOf<Cookie>()
      var pos = 0
      while (pos < header.length) {
        val pairEnd =
            header.indexOfAny(PAIR_DELIMITERS, pos).let { if (it < 0) header.length else it }
        val equalsSign =
            header.indexOf('=', pos).let { if (it < 0 || it > pairEnd) pairEnd else it }
        val name = header.substring(pos, equalsSign).trim(::isAsciiWhitespace)
        pos = pairEnd + 1
        if (name.startsWith("$")) {
          continue // An attribute such as $Path, not a cookie.
        }
        var value =
            if (equalsSign < pairEnd)
                header.substring(equalsSign + 1, pairEnd).trim(::isAsciiWhitespace)
            else ""
        if (value.length >= 2 && value.startsWith("\"") && value.endsWith("\"")) {
          value = value.substring(1, value.length - 1)
        }
        // Cookie.Builder rejects surrounding whitespace, which unquoting can leave, as in "abc ".
        value = value.trim()
        try {
          // Cookie.Builder accepts characters (such as non-ASCII, DEL, and control characters other
          // than tab) that OkHttp rejects when building the Cookie request header, and it rejects a
          // name or value that its own trim would change (which differs across OkHttp versions).
          // Uncaught, either IllegalArgumentException fails the request, and OkHttp rethrows it on
          // its dispatcher thread, which crashes the app.
          require(name.all(::isValidHeaderCharacter) && value.all(::isValidHeaderCharacter)) {
            "Invalid request header characters"
          }
          result.add(Cookie.Builder().name(name).value(value).domain(url.host()).build())
        } catch (_: IllegalArgumentException) {
          // Omit cookie contents, exception message, and stack trace: a stored cookie is rejected
          // again on every request to its host.
          FLog.w(ReactConstants.TAG, "Skipped a cookie OkHttp rejects for ${url.redact()}")
        }
      }
      return result
    }

    private val PAIR_DELIMITERS = charArrayOf(';', ',')

    private fun isAsciiWhitespace(c: Char): Boolean =
        c == ' ' || c == '\t' || c == '\n' || c == '\u000C' || c == '\r'

    private fun isValidHeaderCharacter(c: Char): Boolean = c == '\t' || c in ' '..'~'
  }
}
