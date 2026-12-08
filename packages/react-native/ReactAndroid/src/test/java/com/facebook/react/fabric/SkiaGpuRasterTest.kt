/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
@file:OptIn(com.facebook.react.common.annotations.FrameworkAPI::class)

package com.facebook.react.fabric

import android.content.ComponentCallbacks2
import android.graphics.Bitmap
import android.graphics.ColorSpace
import android.graphics.Rect
import android.hardware.HardwareBuffer
import android.os.Looper
import android.os.SystemClock
import android.view.View
import java.util.concurrent.FutureTask
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.mock
import org.mockito.kotlin.verify
import org.mockito.kotlin.whenever
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.Implementation
import org.robolectric.annotation.Implements

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29], shadows = [SkiaGpuRasterTest.ShadowRaster::class])
internal class SkiaGpuRasterTest {
  @Implements(SkiaRaster::class, isInAndroidSdk = false)
  class ShadowRaster {
    companion object {
      var retryQueries = 0

      @JvmStatic @Implementation
      fun cpuTileRetryRoom(surface: Int, room: Long, prepared: Int, needed: Int, collect: Boolean): Long {
        retryQueries++
        return minOf(room - inFlightTileBytes(surface, room, needed), availableBytes.toLong() + prepared)
      }

      var retainedBytes = 0L

      @JvmStatic @Implementation
      fun inFlightTileBytes(surface: Int, room: Long, needed: Int): Long =
          if (surface == 1) retainedBytes else 0L

      var availableBytes = Int.MAX_VALUE
      val releasedBytes = mutableListOf<Int>()
      var stagedBytes = 0

      @JvmStatic @Implementation
      fun tryReserveGpuTileBytes(bytes: Int): Boolean {
        if (bytes > availableBytes) return false
        availableBytes -= bytes
        return true
      }

      @JvmStatic @Implementation
      fun releaseGpuTileBytes(bytes: Int) {
        availableBytes += bytes
        releasedBytes.add(bytes)
      }

      @JvmStatic @Implementation
      fun stageReservedGpuTile(bytes: Int) {
        stagedBytes += bytes
      }

      @JvmStatic @Implementation
      fun watchGpuTiles(buffers: Array<Any>) = watchToken

      var scheduled: Runnable? = null

      @JvmStatic @Implementation
      fun scheduleImagePreparation(task: Runnable) {
        check(scheduled == null)
        scheduled = task
      }

      var failedCpuTag = 0

      @JvmStatic @Implementation
      fun rasterHardwareFrame(
          surface: Int, tag: Int, revision: Int, buffer: Any, density: Float,
          left: Int, top: Int, frame: SkiaRaster.RenderFrame,
      ) = tag != failedCpuTag

      var watchToken = 1L

      @JvmStatic @Implementation
      fun gpuFrames(
          raster: Long, surface: Int, host: Int, density: Float,
          buffers: Array<Any>, geometry: IntArray, frame: SkiaRaster.RenderFrame,
      ) = true

      var trims = 0
      @JvmStatic
      @Implementation
      fun trimGpuRasterCache() {
        trims++
      }

      var creates = 0
      var contextReady = true
      var contextChecks = 0

      @JvmStatic
      @Implementation
      fun ensureGpuContext(raster: Long): Boolean {
        contextChecks++
        return contextReady
      }

      var failedCreates = 0
      val releases = mutableListOf<Pair<Long, Thread>>()

      @JvmStatic
      @Implementation
      fun createGpu(): Long {
        creates++
        return if (creates <= failedCreates) 0 else creates.toLong()
      }

      @JvmStatic
      @Implementation
      fun releaseGpu(handle: Long) {
        releases.add(handle to Thread.currentThread())
      }
    }
  }

  @Implements(HardwareBuffer::class)
  class ShadowBuffer {
    companion object {
      var failAt = 0
      var allocations = 0
      var buffer: HardwareBuffer? = null

      @JvmStatic @Implementation
      fun isSupported(width: Int, height: Int, format: Int, layers: Int, usage: Long) = true

      @JvmStatic @Implementation
      fun create(width: Int, height: Int, format: Int, layers: Int, usage: Long): HardwareBuffer {
        allocations++
        if (allocations == failAt) throw IllegalArgumentException("Allocation failed")
        return buffer ?: throw IllegalArgumentException("Allocation failed")
      }
    }
  }

  @Implements(Bitmap::class)
  class ShadowPaddedBitmap {
    companion object {
      @JvmStatic @Implementation
      fun wrapHardwareBuffer(buffer: HardwareBuffer, colorSpace: ColorSpace?): Bitmap {
        val bitmap = mock<Bitmap>()
        whenever(bitmap.allocationByteCount).thenReturn(24)
        return bitmap
      }
    }
  }

  @Before
  fun reset() {
    ShadowRaster.scheduled = null
    ShadowRaster.retryQueries = 0
    ShadowRaster.retainedBytes = 0L
    ShadowRaster.watchToken = 1L
    ShadowRaster.failedCpuTag = 0
    ShadowRaster.stagedBytes = 0
    ShadowRaster.availableBytes = Int.MAX_VALUE
    ShadowRaster.releasedBytes.clear()
    ShadowRaster.trims = 0
    ShadowRaster.creates = 0
    ShadowRaster.failedCreates = 0
    ShadowRaster.releases.clear()
    ShadowBuffer.failAt = 0
    ShadowBuffer.allocations = 0
    ShadowBuffer.buffer = null
    ShadowRaster.contextReady = true
    ShadowRaster.contextChecks = 0
  }

  @Test
  fun incompleteDisplayReleasesOnlyTheUnpublishedReplacement() {
    val cache = SkiaTileCache(1, 1, SkiaTileCache.DEFAULT_BUDGET)
    fun emittedTile(revision: Int): SkiaTileCache.Tile {
      val bitmap = Bitmap.createBitmap(2, 2, Bitmap.Config.ARGB_8888)
      return SkiaTileCache.Tile(Rect(0, 0, 2, 2), revision, bitmap, false, 16L, 0).also {
        it.watchToken = revision.toLong()
        it.emitted = true
      }
    }

    val previous = emittedTile(1)
    cache.recordDisplay(10, previous)
    cache.publishDisplay()
    val replacement = emittedTile(2)
    cache.recordDisplay(10, replacement)
    cache.discardNextDisplay()
    assertTrue(replacement.pixels.isRecycled)
    assertFalse(previous.pixels.isRecycled)
    assertEquals(previous, cache.displayedTile(10))

    cache.recordDisplay(10, previous)
    cache.publishDisplay()
    assertFalse(previous.pixels.isRecycled)
    cache.onLowMemory()
    assertTrue(previous.pixels.isRecycled)
    assertNull(cache.displayedTile(10))
  }

  @Test
  fun budgetRecoverySharesOneHeadroomEstimateAmongTheTilesInADraw() {
    val cache = SkiaTileCache(1, 1, SkiaTileCache.DEFAULT_BUDGET)
    cache.beginFrame()
    assertTrue(cache.canRetryCpuBuffer(0))
    assertFalse(cache.canRetryCpuBuffer(-1))
    assertEquals(0, ShadowRaster.retryQueries)
    ShadowRaster.availableBytes = 47
    assertTrue(cache.canRetryCpuBuffer(24))
    assertFalse(cache.canRetryCpuBuffer(24))
    assertTrue(cache.canRetryCpuBuffer(23))
    assertEquals(1, ShadowRaster.retryQueries)
    ShadowRaster.availableBytes = 48
    cache.beginFrame()
    repeat(2) { assertTrue(cache.canRetryCpuBuffer(24)) }
    assertEquals(2, ShadowRaster.retryQueries)
  }

  @Test
  @Config(shadows = [ShadowBuffer::class, ShadowPaddedBitmap::class])
  fun cpuBatchPublishesOnlyAfterAllWritesSucceedAndDoesNotCreateAGpuContext() {
    ShadowBuffer.buffer = mock()
    ShadowRaster.availableBytes = 48
    val frame = mock<SkiaRaster.RenderFrame>()
    val watches = SkiaFrame.TileWatches()
    val requests = (1..2).map { SkiaFrame.TileRequest(it, it, 1, Rect(0, 0, 2, 2)) }
    val tokens = mutableListOf<Long>()
    fun draw() = SkiaGpuRaster.drawBatch(
        null, null, RuntimeEnvironment.getApplication(), 1, 1, 1f, frame, requests, watches) {
        request, bitmap ->
      request.takeStagingCharge()
      tokens.add(request.watchToken)
      bitmap.recycle()
    }

    ShadowRaster.availableBytes = 31
    assertFalse(draw())
    assertTrue(watches.budgetDenied)
    assertEquals(listOf(16, 16), requests.map { it.requiredBufferBytes })
    ShadowRaster.availableBytes = 32
    assertFalse(draw())
    assertTrue(watches.budgetDenied)
    assertEquals(listOf(24, 16), requests.map { it.requiredBufferBytes })
    ShadowRaster.availableBytes = 48
    ShadowRaster.failedCpuTag = 2
    assertFalse(draw())
    assertFalse(watches.budgetDenied)
    assertTrue(tokens.isEmpty())
    assertEquals(48, ShadowRaster.availableBytes)
    assertEquals(0, ShadowRaster.stagedBytes)
    ShadowRaster.failedCpuTag = 0
    assertTrue(draw())
    assertEquals(listOf(1L, 2L), tokens)
    assertEquals(48, ShadowRaster.stagedBytes)
    assertEquals(0, ShadowRaster.availableBytes)
    assertEquals(0, ShadowRaster.creates)
  }

  @Test
  @Config(shadows = [ShadowBuffer::class, ShadowPaddedBitmap::class])
  fun retryCountsOnlyReadyBuffersAndRespectsTheDrawingSurfaceLimit() {
    val budget = SkiaTileCache.DEFAULT_BUDGET
    val view = View(RuntimeEnvironment.getApplication())
    val owner = SkiaTileCache(2, 2, budget)
    val other = SkiaTileCache(1, 1, budget)
    val requests = listOf(SkiaFrame.TileRequest(1, 2, 3, Rect(0, 0, 2, 2)))
    owner.onViewAttachedToWindow(view)
    try {
      ShadowBuffer.buffer = mock()
      ShadowRaster.availableBytes = 24
      repeat(2) {
        owner.beginFrame()
        owner.recordCpuBatch(requests, intArrayOf(24))
        owner.offerNextCpuBuffers()
      }
      owner.beginFrame()
      assertFalse(owner.canRetryCpuBuffer(24))
      checkNotNull(ShadowRaster.scheduled).run()
      shadowOf(Looper.getMainLooper()).idle()
      owner.beginFrame()
      assertTrue(owner.canRetryCpuBuffer(24))
      assertFalse(owner.canRetryCpuBuffer(1))
      ShadowRaster.retainedBytes = budget.surfaceBytes - 23L
      other.beginFrame()
      assertFalse(other.canRetryCpuBuffer(24))
      assertTrue(other.canRetryCpuBuffer(23))
      assertEquals(0, ShadowRaster.availableBytes)
      assertEquals(24, owner.preparedCpuBytes)
    } finally {
      owner.onViewDetachedFromWindow(view)
    }
  }

  @Test
  @Config(shadows = [ShadowBuffer::class, ShadowPaddedBitmap::class])
  fun trimKeepsPreparingBuffersChargedUntilTheWorkerFinishes() {
    val cache = SkiaTileCache(1, 1, SkiaTileCache.DEFAULT_BUDGET)
    val view = View(RuntimeEnvironment.getApplication())
    val requests = listOf(SkiaFrame.TileRequest(1, 2, 3, Rect(0, 0, 2, 2)))
    val buffer = mock<HardwareBuffer>()
    ShadowBuffer.buffer = buffer
    ShadowRaster.availableBytes = 24
    cache.onViewAttachedToWindow(view)
    try {
      cache.beginFrame()
      repeat(3) { cache.recordCpuBatch(requests, intArrayOf(24)) }
      cache.offerNextCpuBuffers()
      assertNull(ShadowRaster.scheduled)
      cache.beginFrame()
      cache.recordCpuBatch(requests, intArrayOf(24))
      assertEquals(24, ShadowRaster.availableBytes)
      assertNull(ShadowRaster.scheduled)
      cache.offerNextCpuBuffers()
      assertEquals(24, cache.preparedCpuBytes)
      cache.onLowMemory()
      assertNull(SkiaCpuTileBuffers.take(cache, requests))
      assertEquals(0, ShadowRaster.availableBytes)
      checkNotNull(ShadowRaster.scheduled).run()
      shadowOf(Looper.getMainLooper()).idle()
      assertEquals(0, ShadowBuffer.allocations)
      assertEquals(0, cache.preparedCpuBytes)
      assertEquals(24, ShadowRaster.availableBytes)
    } finally {
      cache.onViewDetachedFromWindow(view)
    }
  }

  @Test
  @Config(shadows = [ShadowBuffer::class])
  fun chargesOnlyAdmittedGpuAllocationsAndReleasesOnFailure() {
    ShadowRaster.availableBytes = 15
    val raster = SkiaGpuRaster()
    val bounds = Rect(0, 0, 2, 2)
    assertNull(raster.draw(1, 2, 3, 1f, bounds))
    assertEquals(0, ShadowBuffer.allocations)
    assertEquals(15, ShadowRaster.availableBytes)
    ShadowRaster.availableBytes = 16
    assertNull(raster.draw(1, 2, 3, 1f, bounds))
    assertEquals(1, ShadowBuffer.allocations)
    assertEquals(16, ShadowRaster.availableBytes)
    assertEquals(listOf(16), ShadowRaster.releasedBytes)
    raster.close()
  }

  @Test
  @Config(shadows = [ShadowBuffer::class, ShadowPaddedBitmap::class])
  fun batchReservesAllTilesAndClosesPartialAllocations() {
    val first = mock<HardwareBuffer>()
    ShadowBuffer.buffer = first
    ShadowBuffer.failAt = 2
    val requests = (1..2).map { SkiaFrame.TileRequest(it, it, 1, Rect(0, 0, 2, 2)) }
    val frame = mock<SkiaRaster.RenderFrame>()
    SkiaGpuRaster().use { raster ->
      fun draw() = SkiaGpuRaster.drawBatch(raster, null, RuntimeEnvironment.getApplication(), 1, 1, 1f, frame, requests, SkiaFrame.TileWatches()) {
          _, _ -> error("An incomplete batch must not publish any tile")
      }
      ShadowRaster.availableBytes = 31
      assertFalse(draw())
      assertEquals(0, ShadowBuffer.allocations)
      ShadowRaster.availableBytes = 40
      assertFalse(draw())
      assertEquals(2, ShadowBuffer.allocations)
      verify(first).close()
      assertEquals(listOf(40), ShadowRaster.releasedBytes)
      assertEquals(40, ShadowRaster.availableBytes)
    }
  }

  @Test
  @Config(shadows = [ShadowBuffer::class, ShadowPaddedBitmap::class])
  fun rejectedWatchesSkipFurtherGpuAllocationsWithinTheDraw() {
    ShadowBuffer.buffer = mock()
    ShadowRaster.watchToken = 0
    val requests = (1..2).map { SkiaFrame.TileRequest(it, it, 1, Rect(0, 0, 2, 2)) }
    val frame = mock<SkiaRaster.RenderFrame>()
    val app = RuntimeEnvironment.getApplication()
    SkiaGpuRaster().use { raster ->
      val watches = SkiaFrame.TileWatches()
      fun batch() = SkiaGpuRaster.drawBatch(raster, null, app, 1, 1, 1f, frame, requests, watches) {
        _, bitmap -> bitmap.recycle()
      }
      assertFalse(batch())
      assertEquals(2, ShadowBuffer.allocations)
      ShadowRaster.watchToken = 1
      assertNull(raster.draw(app, 1, 1, 1, 1f, requests[0].bounds, frame, watches))
      assertFalse(batch())
      assertEquals(2, ShadowBuffer.allocations)
      assertEquals(Int.MAX_VALUE, ShadowRaster.availableBytes)
      watches.rejected = false
      assertTrue(batch())
      assertEquals(4, ShadowBuffer.allocations)
    }
  }

  @Test
  @Config(shadows = [ShadowBuffer::class, ShadowPaddedBitmap::class])
  fun surfaceLimitCoversPendingBatchAndPadding() {
    ShadowBuffer.buffer = mock()
    val requests = (1..2).map { SkiaFrame.TileRequest(it, it, 1, Rect(0, 0, 2, 2)) }
    val frame = mock<SkiaRaster.RenderFrame>()
    val limit = SkiaTileCache.DEFAULT_BUDGET.surfaceBytes.toLong()
    SkiaGpuRaster().use { raster ->
      fun draw(surface: Int) =
          SkiaGpuRaster.drawBatch(raster, null, RuntimeEnvironment.getApplication(), surface, 1, 1f, frame, requests,
              SkiaFrame.TileWatches()) { _, bitmap -> bitmap.recycle() }

      ShadowRaster.retainedBytes = limit - 15
      assertNull(raster.draw(1, 2, 3, 1f, requests[0].bounds))
      assertFalse(draw(1))
      assertEquals(0, ShadowBuffer.allocations)

      ShadowRaster.retainedBytes = limit - 47
      assertFalse(draw(1))
      assertEquals(2, ShadowBuffer.allocations)
      assertEquals(Int.MAX_VALUE, ShadowRaster.availableBytes)
      assertTrue(draw(2))
    }
  }

  @Test
  @Config(shadows = [ShadowBuffer::class, ShadowPaddedBitmap::class])
  fun batchReservesBitmapPaddingBeforePublishingAnyTile() {
    ShadowBuffer.buffer = mock()
    val requests = (1..2).map { SkiaFrame.TileRequest(it, it, 1, Rect(0, 0, 2, 2)) }
    val frame = mock<SkiaRaster.RenderFrame>()
    SkiaGpuRaster().use { raster ->
      val availableAtHandoff = mutableListOf<Int>()
      fun draw() = SkiaGpuRaster.drawBatch(raster, null, RuntimeEnvironment.getApplication(), 1, 1, 1f, frame, requests, SkiaFrame.TileWatches()) {
          request, bitmap ->
        request.takeStagingCharge()
        availableAtHandoff.add(ShadowRaster.availableBytes)
        bitmap.recycle()
        assertEquals(24, ShadowRaster.stagedBytes)
        ShadowRaster.stagedBytes -= 24
        ShadowRaster.availableBytes += 24
      }

      ShadowRaster.availableBytes = 32
      assertFalse(draw())
      assertEquals(1, ShadowBuffer.allocations)
      assertEquals(32, ShadowRaster.availableBytes)
      assertTrue(availableAtHandoff.isEmpty())

      ShadowRaster.availableBytes = 47
      assertFalse(draw())
      assertTrue(availableAtHandoff.isEmpty())
      assertEquals(47, ShadowRaster.availableBytes)

      ShadowRaster.availableBytes = 48
      org.junit.Assert.assertThrows(IllegalStateException::class.java) {
        SkiaGpuRaster.drawBatch(raster, null, RuntimeEnvironment.getApplication(), 1, 1, 1f, frame, requests, SkiaFrame.TileWatches()) {
            _, bitmap ->
          bitmap.recycle()
          error("Receiver stopped before staging")
        }
      }
      assertEquals(48, ShadowRaster.availableBytes)
      assertEquals(0, ShadowRaster.stagedBytes)

      ShadowRaster.availableBytes = 48
      assertTrue(draw())
      assertEquals(listOf(0, 24), availableAtHandoff)
      assertEquals(48, ShadowRaster.availableBytes)
    }
  }

  @Test
  @Config(shadows = [ShadowBuffer::class, ShadowPaddedBitmap::class])
  fun failedDrawChecksContextBeforeAllocatingAnotherBuffer() {
    val raster = SkiaGpuRaster()
    ShadowBuffer.buffer = mock()
    val bounds = Rect(0, 0, 2, 2)
    ShadowRaster.availableBytes = 23
    assertNull(raster.draw(1, 2, 3, 1f, bounds))
    assertEquals(23, ShadowRaster.availableBytes)
    ShadowRaster.availableBytes = 24
    // The full reservation reaches the failing native draw without a context recovery attempt.
    assertNull(raster.draw(1, 2, 3, 1f, bounds))
    assertEquals(0, ShadowRaster.contextChecks)
    assertEquals(24, ShadowRaster.availableBytes)
    assertEquals(2, ShadowBuffer.allocations)
    ShadowRaster.contextReady = false
    repeat(3) { assertNull(raster.draw(1, 2, 3, 1f, bounds)) }
    assertEquals(3, ShadowRaster.contextChecks)
    assertEquals(2, ShadowBuffer.allocations)
    ShadowRaster.contextReady = true
    assertNull(raster.draw(1, 2, 3, 1f, bounds))
    assertEquals(3, ShadowBuffer.allocations)
    raster.close()
  }

  @Test
  fun retriesFailedInitializationOnDemandWithBoundedBackoff() {
    ShadowRaster.failedCreates = 8
    val raster = SkiaGpuRaster()
    val delays = listOf(1000L, 2000L, 4000L, 8000L, 16000L, 32000L, 60000L, 60000L)
    for ((attempt, delay) in delays.withIndex()) {
      raster.draw(1, 2, 3, 1f, Rect())
      assertEquals(attempt + 1, ShadowRaster.creates)
      SystemClock.sleep(delay - 1)
      raster.draw(1, 2, 3, 1f, Rect())
      assertEquals(attempt + 1, ShadowRaster.creates)
      SystemClock.sleep(1)
    }
    raster.draw(1, 2, 3, 1f, Rect())
    raster.draw(1, 2, 3, 1f, Rect())
    assertEquals(9, ShadowRaster.creates)
    raster.close()
    assertEquals(9L, ShadowRaster.releases.single().first)
  }

  @Test
  fun sharesPressureNotificationsUntilLastGpuOwnerCloses() {
    val app = RuntimeEnvironment.getApplication()
    val raster = SkiaGpuRaster()
    val peer = SkiaGpuRaster()
    val frame = mock<SkiaRaster.RenderFrame>()
    repeat(2) { raster.draw(app, 1, 2, 3, 1f, Rect(), frame, SkiaFrame.TileWatches()) }
    peer.draw(app, 4, 5, 6, 1f, Rect(), frame, SkiaFrame.TileWatches())
    app.onTrimMemory(ComponentCallbacks2.TRIM_MEMORY_RUNNING_MODERATE)
    assertEquals(0, ShadowRaster.trims)
    app.onTrimMemory(ComponentCallbacks2.TRIM_MEMORY_UI_HIDDEN)
    assertEquals(1, ShadowRaster.trims)
    peer.close()
    app.onLowMemory()
    assertEquals(2, ShadowRaster.trims)
    raster.close()
    app.onLowMemory()
    assertEquals(2, ShadowRaster.trims)
  }

  @Test
  fun workerCloseRetiresImmediatelyAndReleasesOnceOnUiThread() {
    val raster = SkiaGpuRaster()
    val bounds = Rect(0, 0, 1, 1)
    val workerDraw = FutureTask { raster.draw(1, 2, 3, 1f, bounds) }
    Thread(workerDraw).start()
    assertNull(workerDraw.get())
    assertEquals(0, ShadowRaster.creates)
    raster.draw(1, 2, 3, 1f, bounds)
    assertEquals(1, ShadowRaster.creates)

    val close = Thread {
      raster.close()
      raster.close()
    }
    close.start()
    close.join()
    assertEquals(0, ShadowRaster.releases.size)
    assertNull(raster.draw(1, 2, 3, 1f, bounds))
    shadowOf(Looper.getMainLooper()).idle()
    raster.close()
    assertEquals(listOf(1L to Looper.getMainLooper().thread), ShadowRaster.releases)
  }
}
