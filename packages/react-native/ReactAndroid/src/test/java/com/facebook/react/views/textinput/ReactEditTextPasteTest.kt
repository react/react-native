/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.textinput

import android.content.ClipData
import android.content.ClipDescription
import android.content.ContentProvider
import android.content.ContentValues
import android.content.res.AssetFileDescriptor
import android.database.Cursor
import android.net.Uri
import android.os.Looper
import android.os.ParcelFileDescriptor
import androidx.core.content.res.ResourcesCompat.ID_NULL
import androidx.core.view.ContentInfoCompat
import androidx.core.view.ViewCompat
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.Promise
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.modules.blob.BlobModule
import com.facebook.react.modules.blob.FileReaderModule
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.events.Event
import com.facebook.react.uimanager.events.EventDispatcher
import com.facebook.soloader.SoLoader
import com.facebook.testutils.shadows.ShadowArguments
import com.facebook.testutils.shadows.ShadowSoLoader
import java.io.File
import java.io.FileNotFoundException
import java.util.concurrent.CountDownLatch
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.MockedStatic
import org.mockito.Mockito.mockStatic
import org.mockito.kotlin.any
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.doReturn
import org.mockito.kotlin.eq
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.spy
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config

/** Tests the files that `onPaste` receives, from the clipboard to `FileReader`. */
@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class, ShadowArguments::class])
class ReactEditTextPasteTest {

  /** The app that owns the copied files. The last part of a URI selects what happens. */
  class SourceAppProvider : ContentProvider() {
    override fun onCreate(): Boolean = true

    override fun getType(uri: Uri): String =
        if (uri.lastPathSegment == "pdf") "application/pdf" else "image/png"

    override fun openAssetFile(uri: Uri, mode: String): AssetFileDescriptor {
      val file = File.createTempFile("pasted", null).apply { deleteOnExit() }
      var length = AssetFileDescriptor.UNKNOWN_LENGTH
      when (uri.lastPathSegment) {
        "missing" -> throw FileNotFoundException()
        "no-permission" -> throw SecurityException()
        "10gb" -> length = TEN_GB
        "larger-than-heap" -> length = largerThanHeap
        // Endless, and its size is not known.
        "endless" -> return open(File("/dev/zero"), length)
        "read-error" -> return open(file, length).also { it.parcelFileDescriptor.close() }
        "empty" -> {}
        "slow" -> {
          slowRead.await()
          file.writeBytes(CONTENT)
        }
        else -> file.writeBytes(CONTENT)
      }
      return open(file, length)
    }

    private fun open(file: File, length: Long) =
        AssetFileDescriptor(
            ParcelFileDescriptor.open(file, ParcelFileDescriptor.MODE_READ_ONLY),
            0,
            length,
        )

    override fun query(
        uri: Uri,
        projection: Array<String>?,
        selection: String?,
        selectionArgs: Array<String>?,
        sortOrder: String?,
    ): Cursor? = null

    override fun insert(uri: Uri, values: ContentValues?): Uri? = null

    override fun delete(uri: Uri, selection: String?, selectionArgs: Array<String>?): Int = 0

    override fun update(
        uri: Uri,
        values: ContentValues?,
        selection: String?,
        selectionArgs: Array<String>?,
    ): Int = 0
  }

  private lateinit var context: ReactApplicationContext
  private lateinit var blobModule: BlobModule
  private lateinit var view: ReactEditText
  private lateinit var soLoader: MockedStatic<SoLoader>
  private val events = mutableListOf<Event<*>>()

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()
    soLoader = mockStatic(SoLoader::class.java)
    soLoader.`when`<Boolean> { SoLoader.loadLibrary("reactnativeblob") }.thenReturn(true)
    slowRead = CountDownLatch(1)
    Robolectric.setupContentProvider(SourceAppProvider::class.java, AUTHORITY)

    context = spy(createTestReactApplicationContext())
    doReturn(true).whenever(context).hasActiveReactInstance()
    blobModule = spy(BlobModule(context))
    doReturn(blobModule).whenever(context).getNativeModule(BlobModule::class.java)
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(context)

    view = ReactEditText(ThemedReactContext(context, context.baseContext, null, ID_NULL))
    val dispatcher = mock<EventDispatcher>()
    whenever(dispatcher.dispatchEvent(any())).thenAnswer {
      events.add(it.getArgument(0))
      Unit
    }
    view.setEventDispatcher(dispatcher)
    view.acceptPasteTypes = listOf("image/*")
  }

  @After
  fun tearDown() {
    slowRead.countDown()
    soLoader.close()
  }

  @Test
  fun testFileArrivesWithItsData() {
    paste("image")

    val file = pastedFiles().single()
    assertThat(file.getDouble("size")).isEqualTo(CONTENT.size.toDouble())
    assertThat(file.getString("type")).isEqualTo("image/png")
    assertCanBeRead(file)
    assertThat(view.text.toString()).isEmpty()
  }

  @Test
  fun testEmptyFileCanBeRead() {
    paste("empty")

    val file = pastedFiles().single()
    assertThat(file.getDouble("size")).isEqualTo(0.0)
    assertCanBeRead(file, "")
  }

  @Test
  fun testTooLargeFileArrivesWithItsSizeButCannotBeRead() {
    paste("10gb")

    val file = pastedFiles().single()
    assertThat(file.getDouble("size")).isEqualTo(TEN_GB.toDouble())
    assertThat(file.getString("type")).isEqualTo("image/png")
    assertCannotBeRead(file)
  }

  @Test
  fun testFileLargerThanTheHeapCannotBeRead() {
    paste("larger-than-heap")

    val file = pastedFiles().single()
    assertThat(file.getDouble("size")).isEqualTo(largerThanHeap.toDouble())
    assertCannotBeRead(file)
  }

  @Test
  fun testFilesThatFailToOpenOrLoadCannotBeRead() {
    for (name in listOf("missing", "no-permission", "read-error", "endless")) {
      events.clear()
      paste(name)

      val file = pastedFiles().single()
      assertThat(file.getDouble("size")).describedAs(name).isEqualTo(0.0)
      assertCannotBeRead(file)
    }
    verify(blobModule, never()).store(any<ByteArray>())
  }

  @Test
  fun testUnreadableFileDoesNotAffectOtherFilesOfThePaste() {
    paste("image", "missing", "image")

    val files = pastedFiles()
    assertThat(files).hasSize(3)
    assertCanBeRead(files[0])
    assertCannotBeRead(files[1])
    assertCanBeRead(files[2])
  }

  @Test
  fun testFileOfOtherTypeIsNotInTheEvent() {
    paste("pdf", mimeType = "application/pdf")

    assertThat(pastedFiles()).isEmpty()
    assertThat(view.text.toString()).isEmpty()
  }

  @Test
  fun testNoEventAndNoBlobWhenOnPasteIsRemovedDuringTheRead() {
    paste("slow", waitForEvent = false)
    view.acceptPasteTypes = null
    slowRead.countDown()

    // The next paste is sent only after the first one is handled.
    view.acceptPasteTypes = listOf("image/*")
    view.acceptPasteTypes = null
    waitUntil { pendingPastes().isEmpty() }
    assertThat(events).isEmpty()
    verify(blobModule, never()).store(any<ByteArray>())
  }

  @Test
  fun testPastesOfOneInputKeepTheirOrder() {
    paste("slow", waitForEvent = false)
    ViewCompat.performReceiveContent(view, contentOf(ClipData.newPlainText("text", "hello")))
    assertThat(events).isEmpty()

    slowRead.countDown()
    waitUntil { events.size == 2 }
    assertThat(pastedFiles(0)).hasSize(1)
    assertThat(pastedFiles(1)).isEmpty()
  }

  private fun paste(
      vararg names: String,
      mimeType: String = "image/png",
      waitForEvent: Boolean = true,
  ) {
    val items = names.map { ClipData.Item(Uri.parse("content://$AUTHORITY/$it")) }
    val clip = ClipData(ClipDescription("files", arrayOf(mimeType)), items.first())
    items.drop(1).forEach(clip::addItem)
    ViewCompat.performReceiveContent(view, contentOf(clip))
    if (waitForEvent) {
      waitUntil { events.isNotEmpty() }
    }
  }

  private fun contentOf(clip: ClipData) =
      ContentInfoCompat.Builder(clip, ContentInfoCompat.SOURCE_CLIPBOARD).build()

  private fun waitUntil(condition: () -> Boolean) {
    val deadline = System.nanoTime() + 10_000_000_000
    while (!condition()) {
      check(System.nanoTime() < deadline) { "Timed out" }
      Thread.sleep(1)
      shadowOf(Looper.getMainLooper()).idle()
    }
  }

  private fun pendingPastes(): Collection<*> =
      ReactEditText::class.java.getDeclaredField("pendingPastes").run {
        isAccessible = true
        get(view) as Collection<*>
      }

  private fun pastedFiles(eventIndex: Int = 0): List<ReadableMap> {
    val event = events[eventIndex]
    val data =
        event.javaClass.getDeclaredMethod("getEventData").run {
          isAccessible = true
          invoke(event) as ReadableMap
        }
    val files = checkNotNull(checkNotNull(data.getMap("clipboardData")).getArray("files"))
    return (0 until files.size()).map { checkNotNull(files.getMap(it)) }
  }

  /** The arguments of `FileReader.readAsText(file)`. */
  private fun blobData(file: ReadableMap) =
      JavaOnlyMap().apply {
        putString("blobId", file.getString("blobId"))
        putInt("offset", 0)
        putInt("size", file.getDouble("size").toInt())
      }

  private fun assertCanBeRead(file: ReadableMap, content: String = String(CONTENT)) {
    val promise = mock<Promise>()
    FileReaderModule(context).readAsText(blobData(file), "UTF-8", promise)
    verify(promise).resolve(content)
  }

  /** `FileReader` gives a `NotReadableError` when the native module rejects. */
  private fun assertCannotBeRead(file: ReadableMap) {
    val promise = mock<Promise>()
    FileReaderModule(context).readAsText(blobData(file), "UTF-8", promise)
    val message = argumentCaptor<String>()
    verify(promise).reject(eq("ERROR_INVALID_BLOB"), message.capture())
    verify(promise, never()).resolve(any())
  }

  private companion object {
    const val AUTHORITY = "source.app"
    const val TEN_GB = 10L * 1024 * 1024 * 1024
    val CONTENT = "file content".toByteArray()
    val largerThanHeap = Runtime.getRuntime().maxMemory() + 1
    lateinit var slowRead: CountDownLatch
  }
}
