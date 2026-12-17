/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.blob

import android.net.Uri
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.soloader.SoLoader
import com.facebook.testutils.shadows.ShadowArguments
import com.facebook.testutils.shadows.ShadowSoLoader
import java.io.ByteArrayInputStream
import java.nio.ByteBuffer
import java.util.UUID
import kotlin.random.Random
import org.assertj.core.api.Assertions.assertThat
import org.assertj.core.api.Assertions.assertThatThrownBy
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.MockedStatic
import org.mockito.Mockito.mockStatic
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(manifest = Config.NONE, shadows = [ShadowArguments::class, ShadowSoLoader::class])
class BlobModuleTest {
  private lateinit var bytes: ByteArray
  private lateinit var blobId: String
  private lateinit var context: ReactApplicationContext
  private lateinit var blobModule: BlobModule
  private lateinit var mockedStaticSoLoader: MockedStatic<SoLoader>

  @Before
  fun prepareModules() {
    ReactNativeFeatureFlagsForTests.setUp()
    mockedStaticSoLoader = mockStatic(SoLoader::class.java)
    mockedStaticSoLoader
        .`when`<Boolean> { SoLoader.loadLibrary("reactnativeblob") }
        .thenReturn(true)

    bytes = ByteArray(120)
    Random.Default.nextBytes(bytes)

    context = ReactTestHelper.createTestReactApplicationContext()
    blobModule = BlobModule(context)
    blobId = blobModule.store(bytes)
  }

  @After
  fun cleanUp() {
    blobModule.remove(blobId)
    mockedStaticSoLoader.close()
  }

  @Test
  fun testResolve() {
    assertThat(blobModule.resolve(blobId, 0, bytes.size)).isEqualTo(bytes)
    val expectedRange = bytes.copyOfRange(30, bytes.size)
    assertThat(blobModule.resolve(blobId, 30, bytes.size - 30)).isEqualTo(expectedRange)
  }

  @Test
  fun testResolveUri() {
    val uri =
        Uri.Builder()
            .appendPath(blobId)
            .appendQueryParameter("offset", "0")
            .appendQueryParameter("size", bytes.size.toString())
            .build()

    assertThat(blobModule.resolve(uri)).isEqualTo(bytes)
  }

  @Test
  fun testResolveMap() {
    val blob =
        JavaOnlyMap().apply {
          putString("blobId", blobId)
          putInt("offset", 0)
          putInt("size", bytes.size)
        }

    assertThat(blobModule.resolve(blob)).isEqualTo(bytes)
  }

  @Test
  fun testRemove() {
    assertThat(blobModule.resolve(blobId, 0, bytes.size)).isNotNull()

    blobModule.remove(blobId)

    assertThat(blobModule.resolve(blobId, 0, bytes.size)).isNull()
  }

  @Test
  fun testCreateFromParts() {
    val id = UUID.randomUUID().toString()

    val blobData =
        JavaOnlyMap().apply {
          putString("blobId", blobId)
          putInt("offset", 0)
          putInt("size", bytes.size)
        }
    val blob =
        JavaOnlyMap().apply {
          putMap("data", blobData)
          putString("type", "blob")
        }

    val stringData = "i \u2665 dogs"
    val stringBytes = stringData.encodeToByteArray()
    val string =
        JavaOnlyMap().apply {
          putString("data", stringData)
          putString("type", "string")
        }

    val parts =
        JavaOnlyArray().apply {
          pushMap(blob)
          pushMap(string)
        }

    blobModule.createFromParts(parts, id)

    val resultSize = bytes.size + stringBytes.size

    val result = blobModule.resolve(id, 0, resultSize)

    val buffer =
        ByteBuffer.allocate(resultSize).apply {
          put(bytes)
          put(stringBytes)
        }

    assertThat(result).isEqualTo(buffer.array())
  }

  private fun bufferPart(offset: Double, size: Double) =
      JavaOnlyMap().apply {
        putString("type", "buffer")
        putDouble("offset", offset)
        putDouble("size", size)
      }

  private fun blobPart(blobId: String, offset: Double, size: Double) =
      JavaOnlyMap().apply {
        putString("type", "blob")
        putMap(
            "data",
            JavaOnlyMap().apply {
              putString("blobId", blobId)
              putDouble("offset", offset)
              putDouble("size", size)
            },
        )
      }

  private fun stringPart(data: String) =
      JavaOnlyMap().apply {
        putString("type", "string")
        putString("data", data)
      }

  @Test
  fun testCreateFromPartsWithBuffer() {
    val id = UUID.randomUUID().toString()
    val buffer = ByteBuffer.allocateDirect(5).apply { put(byteArrayOf(10, 20, 30, 40, 50)) }
    val stringData = "caf\u00e9 \uD83D\uDE3A"
    val parts =
        JavaOnlyArray().apply {
          pushMap(bufferPart(3.0, 2.0))
          pushMap(stringPart(stringData))
          pushMap(blobPart(blobId, 4.0, 8.0))
          pushMap(bufferPart(0.0, 1.0))
          pushMap(bufferPart(5.0, 0.0))
        }

    val size = blobModule.createFromPartsWithBuffer(parts, buffer, id)

    val expected =
        byteArrayOf(40, 50) +
            stringData.encodeToByteArray() +
            bytes.copyOfRange(4, 12) +
            byteArrayOf(10)
    assertThat(size).isEqualTo(expected.size)
    assertThat(blobModule.resolve(id, 0, expected.size)).isEqualTo(expected)
    assertThat(buffer.position()).isEqualTo(5)
  }

  @Test
  fun testCreateFromPartsWithBufferStoresSinglePartAsCopy() {
    val buffer = ByteBuffer.allocateDirect(3).apply { put(byteArrayOf(1, 2, 3)) }
    val wholeBlob = UUID.randomUUID().toString()
    val wholeBuffer = UUID.randomUUID().toString()
    val string = UUID.randomUUID().toString()

    val blobSize =
        blobModule.createFromPartsWithBuffer(
            JavaOnlyArray().apply { pushMap(blobPart(blobId, 0.0, bytes.size.toDouble())) },
            buffer,
            wholeBlob,
        )
    val bufferSize =
        blobModule.createFromPartsWithBuffer(
            JavaOnlyArray().apply { pushMap(bufferPart(0.0, 3.0)) },
            buffer,
            wholeBuffer,
        )
    val stringSize =
        blobModule.createFromPartsWithBuffer(
            JavaOnlyArray().apply { pushMap(stringPart("\u00e9")) },
            buffer,
            string,
        )

    assertThat(blobSize).isEqualTo(bytes.size)
    assertThat(blobModule.resolve(wholeBlob, 0, bytes.size))
        .isEqualTo(bytes)
        .isNotSameAs(blobModule.resolve(blobId, 0, bytes.size))
    assertThat(bufferSize).isEqualTo(3)
    buffer.put(0, 99)
    assertThat(blobModule.resolve(wholeBuffer, 0, 3)).isEqualTo(byteArrayOf(1, 2, 3))
    assertThat(stringSize).isEqualTo(2)
    assertThat(blobModule.resolve(string, 0, 2)).isEqualTo("\u00e9".encodeToByteArray())
  }

  @Test
  fun testCreateFromPartsWithBufferStoresEmptyBlob() {
    val empty = ByteBuffer.allocateDirect(0)
    val noParts = UUID.randomUUID().toString()
    val emptyParts = UUID.randomUUID().toString()

    assertThat(blobModule.createFromPartsWithBuffer(JavaOnlyArray(), empty, noParts)).isEqualTo(0)
    assertThat(blobModule.resolve(noParts, 0, 0)).isEmpty()

    val parts =
        JavaOnlyArray().apply {
          pushMap(bufferPart(0.0, 0.0))
          pushMap(stringPart(""))
          pushMap(blobPart(blobId, bytes.size.toDouble(), 0.0))
        }
    assertThat(blobModule.createFromPartsWithBuffer(parts, empty, emptyParts)).isEqualTo(0)
    assertThat(blobModule.resolve(emptyParts, 0, 0)).isEmpty()
  }

  @Test
  fun testCreateFromPartsWithBufferRejectsInvalidParts() {
    val buffer = ByteBuffer.allocateDirect(4)
    val size = bytes.size.toDouble()
    val invalidParts =
        listOf(
            bufferPart(2.0, 3.0) to "Invalid buffer part",
            bufferPart(5.0, 0.0) to "Invalid buffer part",
            bufferPart(-1.0, 1.0) to "Invalid buffer part",
            bufferPart(0.0, -1.0) to "Invalid buffer part",
            bufferPart(0.5, 1.0) to "Invalid buffer part",
            bufferPart(0.0, 1.5) to "Invalid buffer part",
            bufferPart(Double.NaN, 1.0) to "Invalid buffer part",
            bufferPart(0.0, Double.POSITIVE_INFINITY) to "Invalid buffer part",
            bufferPart(4294967296.0, 1.0) to "Invalid buffer part",
            blobPart("missing", 0.0, 1.0) to "Invalid blob part",
            blobPart(blobId, 1.0, size) to "Invalid blob part",
            blobPart(blobId, 0.0, -1.0) to "Invalid blob part",
            blobPart(blobId, 0.5, 1.0) to "Invalid blob part",
            blobPart(blobId, Double.NaN, 1.0) to "Invalid blob part",
            blobPart(blobId, 0.0, 1e300) to "Invalid blob part",
            JavaOnlyMap().apply { putString("type", "unknown") } to
                "Invalid type for blob: unknown",
        )

    for ((part, message) in invalidParts) {
      val id = UUID.randomUUID().toString()
      val parts =
          JavaOnlyArray().apply {
            pushMap(stringPart("a"))
            pushMap(part)
          }

      assertThatThrownBy { blobModule.createFromPartsWithBuffer(parts, buffer, id) }
          .isInstanceOf(IllegalArgumentException::class.java)
          .hasMessage(message)
      assertThat(blobModule.resolve(id, 0, 0)).isNull()
    }
  }

  @Test
  fun testCreateFromPartsRejectsBufferParts() {
    val parts = JavaOnlyArray().apply { pushMap(bufferPart(0.0, 0.0)) }

    assertThatThrownBy { blobModule.createFromParts(parts, UUID.randomUUID().toString()) }
        .isInstanceOf(IllegalArgumentException::class.java)
  }

  @Test
  fun testResolveRange() {
    val size = bytes.size.toDouble()

    val whole = checkNotNull(blobModule.resolveRange(blobId, 0.0, size))
    assertThat(ByteArray(whole.remaining()).also { whole.get(it) }).isEqualTo(bytes)

    val range = checkNotNull(blobModule.resolveRange(blobId, 30.0, 50.0))
    assertThat(ByteArray(range.remaining()).also { range.get(it) })
        .isEqualTo(bytes.copyOfRange(30, 80))

    assertThat(blobModule.resolveRange(blobId, size, 0.0)?.remaining()).isEqualTo(0)

    assertThat(blobModule.resolveRange("missing", 0.0, 1.0)).isNull()
    assertThat(blobModule.resolveRange(blobId, 1.0, size)).isNull()
    assertThat(blobModule.resolveRange(blobId, size + 1, 0.0)).isNull()
    assertThat(blobModule.resolveRange(blobId, -1.0, 1.0)).isNull()
    assertThat(blobModule.resolveRange(blobId, 0.0, -1.0)).isNull()
    assertThat(blobModule.resolveRange(blobId, Double.NaN, 1.0)).isNull()
    assertThat(blobModule.resolveRange(blobId, 0.5, 1.0)).isNull()
    assertThat(blobModule.resolveRange(blobId, 0.0, 1.5)).isNull()
    assertThat(blobModule.resolveRange(blobId, Double.POSITIVE_INFINITY, 0.0)).isNull()
    assertThat(blobModule.resolveRange(blobId, 0.0, 4294967296.0)).isNull()
  }

  @Test
  fun testRelease() {
    assertThat(blobModule.resolve(blobId, 0, bytes.size)).isNotNull()

    blobModule.release(blobId)

    assertThat(blobModule.resolve(blobId, 0, bytes.size)).isNull()
  }

  @Test
  fun testUriHandlerSupportsContentUri() {
    val handler = blobModule.networkingUriHandler
    val uri = Uri.parse("content://com.example.provider/blob/123")
    assertThat(handler.supports(uri, "blob")).isTrue()
  }

  @Test
  fun testUriHandlerDoesNotSupportContentUriWithNonBlobResponseType() {
    val handler = blobModule.networkingUriHandler
    val uri = Uri.parse("content://com.example.provider/blob/123")
    assertThat(handler.supports(uri, "text")).isFalse()
  }

  @Test
  fun testUriHandlerDoesNotSupportHttpUri() {
    val handler = blobModule.networkingUriHandler
    val uri = Uri.parse("http://example.com/blob/123")
    assertThat(handler.supports(uri, "blob")).isFalse()
  }

  @Test
  fun testUriHandlerDoesNotSupportHttpsUri() {
    val handler = blobModule.networkingUriHandler
    val uri = Uri.parse("https://example.com/blob/123")
    assertThat(handler.supports(uri, "blob")).isFalse()
  }

  @Test
  fun testUriHandlerSupportsFileUriWithBlobResponseType() {
    val handler = blobModule.networkingUriHandler
    val uri = Uri.parse("file:///storage/emulated/0/Download/test.pdf")
    assertThat(handler.supports(uri, "blob")).isTrue()
  }

  @Test
  fun testUriHandlerFetchesContentUri() {
    val testData = "Hello from content provider!".toByteArray()
    val contentUri = Uri.parse("content://com.example.provider/files/test.txt")

    val shadowResolver = shadowOf(context.contentResolver)
    shadowResolver.registerInputStream(contentUri, ByteArrayInputStream(testData))

    val handler = blobModule.networkingUriHandler
    assertThat(handler.supports(contentUri, "blob")).isTrue()

    val (blob, data) = handler.fetch(contentUri)
    assertThat(data).isEqualTo(testData)
    assertThat(blob.getInt("offset")).isEqualTo(0)
    assertThat(blob.getInt("size")).isEqualTo(testData.size)
    assertThat(blob.getString("blobId")).isNotEmpty()
  }

  @Test
  fun testUriHandlerFetchesFileUri() {
    val testData = "Hello from a local file!".toByteArray()
    val fileUri = Uri.parse("file:///storage/emulated/0/Download/test.txt")

    val shadowResolver = shadowOf(context.contentResolver)
    shadowResolver.registerInputStream(fileUri, ByteArrayInputStream(testData))

    val handler = blobModule.networkingUriHandler

    assertThat(handler.supports(fileUri, "blob")).isTrue()

    val (blob, data) = handler.fetch(fileUri)
    assertThat(data).isEqualTo(testData)
    assertThat(blob.getInt("offset")).isEqualTo(0)
    assertThat(blob.getInt("size")).isEqualTo(testData.size)
    assertThat(blob.getString("blobId")).isNotEmpty()
  }
}
