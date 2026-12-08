/*
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
@file:OptIn(com.facebook.react.common.annotations.FrameworkAPI::class)

package com.facebook.react.fabric

import android.app.Activity
import android.content.ComponentCallbacks2
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.Path
import android.graphics.Rect
import android.graphics.RectF
import android.graphics.RenderNode
import android.view.MotionEvent
import android.widget.FrameLayout
import com.facebook.react.fabric.mounting.SurfaceMountingManager
import com.facebook.testutils.shadows.ShadowNativeLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import java.util.function.LongConsumer
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.Mockito
import org.mockito.kotlin.any
import org.mockito.kotlin.mock
import org.mockito.kotlin.whenever
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import org.robolectric.annotation.Implementation
import org.robolectric.annotation.Implements

/**
 * Mock-Canvas protocol tests plus explicit native-graphics software Canvas oracles; no GPU/JNI
 * coverage.
 */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [28], shadows = [ShadowSoLoader::class, ShadowNativeLoader::class])
class SkiaFrameStagingTest {
  @org.junit.Before
  fun setUpFeatureFlags() {
    com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests.setUp()
  }

  private class FakeBackend : SkiaFrame.Backend {
    var imagesReady = true
    var imageChecks = 0

    override fun prepareFrameImages(
        surface: Int,
        tag: Int,
        revision: Int,
        frame: SkiaRaster.RenderFrame,
    ): Boolean {
      imageChecks++
      return imagesReady
    }

    var entries = entries(1, 1)
    var isCurrent = true
    var sameScene = true
    var failAt = 0
    var rasterCalls = 0
    var gpuCalls = 0
    var chargeGpu: (Long) -> Unit = {}
    var gpuBitmap: Bitmap? = null
    var onRaster: () -> Unit = {}
    var fillRaster: (Int, Bitmap) -> Unit = { _, _ -> }
    val hit: SkiaRaster.HitFrame = mock()
    val token: SkiaRaster.RenderFrame = mock()

    override fun capture(
        surface: Int,
        host: Int,
        density: Float,
        hit: Array<SkiaRaster.HitFrame>,
        render: Array<SkiaRaster.RenderFrame>,
    ): IntArray {
      hit[0] = this.hit
      render[0] = token
      return entries
    }

    override fun current(surface: Int, host: Int, frame: SkiaRaster.RenderFrame) = isCurrent

    override fun sameScene(first: SkiaRaster.RenderFrame?, second: SkiaRaster.RenderFrame?) =
        first != null && sameScene

    override fun gpu(
        manager: SurfaceMountingManager,
        surface: Int,
        tag: Int,
        revision: Int,
        density: Float,
        bounds: Rect,
        frame: SkiaRaster.RenderFrame,
        watches: SkiaFrame.TileWatches,
    ): Bitmap? {
      gpuCalls++
      return gpuBitmap?.also { chargeGpu(it.allocationByteCount.toLong()) }
    }

    override fun raster(
        surface: Int,
        tag: Int,
        revision: Int,
        bitmap: Bitmap,
        density: Float,
        bounds: Rect,
        frame: SkiaRaster.RenderFrame,
    ): Boolean {
      rasterCalls++
      onRaster()
      fillRaster(tag, bitmap)
      return rasterCalls != failAt
    }
  }

  private class CustomCanvas : Canvas()

  private class Fixture(
      surface: Int = 1,
      host: Int = surface,
      budget: SkiaTileCache.Budget = tileBudget(),
  ) {
    val backend = FakeBackend().apply { chargeGpu = budget.changeStagedBytes::accept }
    val manager: SurfaceMountingManager = mock()
    val root = FrameLayout(RuntimeEnvironment.getApplication())
    val frame = SkiaFrame(root, surface, host, manager, null, backend, budget)
    val canvas: Canvas = mock<CustomCanvas>()
    var onBitmapDraw: () -> Unit = {}
    var bitmapDraws = 0
    var solidDraws = 0
    var saves = 0
    var restores = 0

    init {
      whenever(canvas.save()).thenAnswer {
        saves++
        7
      }
      Mockito.doAnswer {
            restores++
            null
          }
          .whenever(canvas)
          .restoreToCount(7)
      whenever(canvas.getClipBounds(any<Rect>())).thenAnswer {
        it.getArgument<Rect>(0).set(0, 0, 4, 4)
        true
      }
      Mockito.doAnswer {
            onBitmapDraw()
            bitmapDraws++
            null
          }
          .whenever(canvas)
          .drawBitmap(any<Bitmap>(), org.mockito.kotlin.isNull<Rect>(), any<RectF>(), any<Paint>())
      Mockito.doAnswer {
            solidDraws++
            null
          }
          .whenever(canvas)
          .drawRect(any<Float>(), any<Float>(), any<Float>(), any<Float>(), any<Paint>())
    }

    fun drawnFrame(): Any? {
      val field = SkiaFrame::class.java.getDeclaredField("drawnFrame")
      field.isAccessible = true
      return field.get(frame)
    }

    fun stagedOnlyBytes() = field(field(frame, "tiles")!!, "stagedOnlyBytes") as Long

    fun evictTiles() {
      val field = SkiaFrame::class.java.getDeclaredField("tiles")
      field.isAccessible = true
      (field.get(frame) as android.util.LruCache<*, *>).evictAll()
    }
  }

  @Test
  fun pendingImageReplaysOnlyThePublishedRevisionAndQuarantinesInput() {
    val f = Fixture()
    f.backend.entries = entries(1, 3)
    f.frame.draw(f.canvas)
    f.backend.entries = f.backend.entries.clone().also { it[4]++ }
    f.backend.imagesReady = false
    repeat(2) { f.frame.draw(f.canvas) }
    assertEquals(1, f.backend.rasterCalls)
    assertEquals(3, f.bitmapDraws)
    assertEquals(3, f.solidDraws)
    assertEquals(SkiaFrame.PreparationResult.WAITING_FOR_IMAGE, field(f.frame, "lastPreparation"))
    assertEquals(false, (field(f.frame, "inputGate") as SkiaFrameInputGate).pendingAllowed())
    f.backend.imagesReady = true
    f.frame.draw(f.canvas)
    assertEquals(2, f.backend.rasterCalls)
    assertEquals(SkiaFrame.PreparationResult.COMPLETE, field(f.frame, "lastPreparation"))
  }

  @Test
  fun staleCandidateCannotReplayOrAuthorizeOldInput() {
    val f = Fixture()
    f.frame.draw(f.canvas)
    f.backend.entries = f.backend.entries.clone().also { it[4]++ }
    f.backend.imagesReady = false
    f.backend.isCurrent = false
    f.frame.draw(f.canvas)
    assertEquals(1, f.backend.imageChecks)
    assertEquals(2, f.bitmapDraws)
    assertEquals(SkiaFrame.PreparationResult.STALE_OR_RETIRED, field(f.frame, "lastPreparation"))
    assertEquals(false, (field(f.frame, "inputGate") as SkiaFrameInputGate).pendingAllowed())
    f.backend.isCurrent = true
    f.frame.draw(f.canvas)
    assertEquals(1, f.backend.imageChecks)
    assertEquals(3, f.backend.rasterCalls)
  }

  @Test
  fun anotherChangedEntryOrMissingTileRequiresCurrentPixels() {
    val f = Fixture()
    f.frame.draw(f.canvas)
    f.backend.imagesReady = false
    f.backend.entries = f.backend.entries.clone().also {
      it[4]++
      it[it[1] + 3]++
    }
    f.frame.draw(f.canvas)
    assertEquals(0, f.backend.imageChecks)
    assertEquals(4, f.backend.rasterCalls)
    f.evictTiles()
    f.backend.entries = f.backend.entries.clone().also { it[4]++ }
    f.frame.draw(f.canvas)
    assertEquals(0, f.backend.imageChecks)
    assertEquals(6, f.backend.rasterCalls)
  }

  @Test
  fun secondTileFailureEmitsNothingAndDoesNotPublishOrApplyNativeGeometry() {
    val f = Fixture()
    // A solid before the failing tiles must not escape preparation either.
    val draws = entries(3, 1, 1)
    val end = draws.last()
    f.backend.entries =
        draws.copyOf(draws.size + 8).also {
          it[end] = 987 // Native geometry would call manager.getViewForSkia.
          it[end + 7] = 0
          it[it.lastIndex] = end
        }
    f.backend.failAt = 2
    assertTrue(f.frame.drawSurface(f.canvas))
    assertEquals(0, f.bitmapDraws)
    assertEquals(0, f.solidDraws)
    assertEquals(null, f.drawnFrame())
    Mockito.verifyNoInteractions(f.manager)
    assertEquals(f.saves, f.restores)
  }

  @Test
  fun hidingOneWindowReleasesOnlyItsTilesWithoutAMemoryTrim() {
    val hidden = Fixture()
    val visible = Fixture()
    hidden.frame.draw(hidden.canvas)
    visible.frame.draw(visible.canvas)

    hidden.frame.onWindowHidden()
    hidden.frame.onWindowHidden()
    assertEquals(0, (field(hidden.frame, "tiles") as android.util.LruCache<*, *>).size())
    assertEquals(hidden.backend.hit, hidden.drawnFrame())

    visible.frame.draw(visible.canvas)
    hidden.frame.draw(hidden.canvas)
    assertEquals(2, visible.backend.rasterCalls)
    assertEquals(4, hidden.backend.rasterCalls)
  }

  @Test
  fun hiddenHostDropsTilesAndRebuildsOnlyOnTheNextDraw() {
    val f = Fixture()
    Robolectric.buildActivity(Activity::class.java).setup().use { controller ->
      controller.get().setContentView(f.root)
      f.frame.draw(f.canvas)
      val application = controller.get().application
      application.onTrimMemory(ComponentCallbacks2.TRIM_MEMORY_RUNNING_MODERATE)
      f.frame.draw(f.canvas)
      assertEquals(2, f.backend.rasterCalls)

      application.onTrimMemory(ComponentCallbacks2.TRIM_MEMORY_UI_HIDDEN)
      assertEquals(f.backend.hit, f.drawnFrame())
      f.frame.draw(f.canvas)
      f.frame.draw(f.canvas)
      assertEquals(4, f.backend.rasterCalls)
      assertEquals(8, f.bitmapDraws)
    }
  }

  @Test
  @Config(qualifiers = "mdpi")
  fun oversizedTileStillDrawsWithoutEvictingItsCacheableNeighbor() {
    val f = Fixture()
    val cache = field(f.frame, "tiles") as android.util.LruCache<*, *>
    cache.resize(4 * 4 * 4)
    val second = f.backend.entries[1]
    f.backend.entries[second + 5] = 8f.toRawBits()
    val painted = mutableListOf<Int>()
    f.backend.fillRaster = { tag, _ -> painted.add(tag) }

    repeat(2) { assertTrue(f.frame.draw(f.canvas)) }

    assertEquals(listOf(42, 43, 43), painted)
    assertEquals(4, f.bitmapDraws)
    assertEquals(f.backend.hit, f.drawnFrame())
  }

  @Test
  @Config(qualifiers = "mdpi")
  fun rasterBudgetIsSharedByPortalsAndSurfacesAndReleasedOnEviction() {
    val tileBytes = 4 * 4 * 4
    val budget = tileBudget(tileBytes, 4 * tileBytes)
    fun fullCache(surface: Int, host: Int = surface) =
        Fixture(surface, host, budget).apply { backend.entries = entries(1) }

    val roots = (1..4).map { fullCache(it) }
    val portal = fullCache(1, 11)
    val fifth = fullCache(5)
    roots.forEach { root ->
      repeat(2) { assertTrue(root.frame.draw(root.canvas)) }
      assertEquals(1, root.backend.rasterCalls)
    }
    // Process budget is full. Both candidates still emit on each draw.
    for (candidate in listOf(portal, fifth)) {
      repeat(2) { assertTrue(candidate.frame.draw(candidate.canvas)) }
      assertEquals(2, candidate.backend.rasterCalls)
      assertEquals(2, candidate.bitmapDraws)
    }
    roots.last().evictTiles()
    // Process has room, but surface 1 already uses its allowance.
    repeat(2) { assertTrue(portal.frame.draw(portal.canvas)) }
    assertEquals(4, portal.backend.rasterCalls)
    repeat(2) { assertTrue(fifth.frame.draw(fifth.canvas)) }
    assertEquals(3, fifth.backend.rasterCalls)
    roots.first().evictTiles()
    repeat(2) { assertTrue(portal.frame.draw(portal.canvas)) }
    assertEquals(5, portal.backend.rasterCalls)
  }

  @Test
  @Config(qualifiers = "mdpi")
  fun deletingTagReleasesRootAndPortalCachesWhilePreservingStagedPixels() {
    val budget = tileBudget()
    val root = Fixture(1, 1, budget)
    val portal = Fixture(1, 2, budget)
    val peer = Fixture(3, 3, budget)
    for (f in listOf(root, portal, peer)) {
      f.backend.entries = entries(1)
      assertTrue(f.frame.draw(f.canvas))
    }
    // A late callback must leave already cached replacements alone in both hosts.
    budget.removeDeletedTags(1, intArrayOf(42)) { surface, tag, revision ->
      surface == 1 && tag == 42 && revision == 1
    }
    for (f in listOf(root, portal)) {
      assertTrue(f.frame.draw(f.canvas))
      assertEquals(1, f.backend.rasterCalls)
    }
    root.onBitmapDraw = {
      budget.removeDeletedTags(1, intArrayOf(42)) { _, _, _ -> false }
      assertEquals(64L, root.stagedOnlyBytes())
    }
    assertTrue(root.frame.draw(root.canvas))
    assertEquals(0L, root.stagedOnlyBytes())
    root.onBitmapDraw = {}
    for (f in listOf(root, portal, peer)) assertTrue(f.frame.draw(f.canvas))
    assertEquals(2, root.backend.rasterCalls)
    assertEquals(2, portal.backend.rasterCalls)
    assertEquals(1, peer.backend.rasterCalls)
  }

  @Test
  @Config(qualifiers = "mdpi")
  fun portalAdmissionCountsStagedTilesUntilTheRootFinishesDrawing() {
    val budget = tileBudget(128, 256)
    val root = Fixture(1, 1, budget)
    val portal = Fixture(1, 2, budget)
    val peer = Fixture(3, 3, budget)
    for (f in listOf(root, portal, peer)) f.backend.entries = entries(1)
    // The root's 8-by-4 tile alone occupies the surface allowance after eviction.
    root.backend.entries[6] = 8f.toRawBits()
    root.onBitmapDraw = {
      root.evictTiles()
      assertEquals(128L, root.stagedOnlyBytes())
      repeat(2) {
        assertTrue(portal.frame.draw(portal.canvas))
        assertTrue(peer.frame.draw(peer.canvas))
      }
    }
    assertTrue(root.frame.draw(root.canvas))
    assertEquals(2, portal.bitmapDraws)
    assertEquals(2, portal.backend.rasterCalls)
    assertEquals(1, peer.backend.rasterCalls)
    repeat(2) { assertTrue(portal.frame.draw(portal.canvas)) }
    assertEquals(3, portal.backend.rasterCalls)
  }

  @Test
  @Config(qualifiers = "mdpi")
  fun portalReusesItsStagedTileWithinRemainingSurfaceBudget() {
    val budget = tileBudget(128, 256)
    val root = Fixture(1, 1, budget)
    root.backend.entries = entries(1)
    val portal = Fixture(1, 2, budget)
    assertTrue(root.frame.draw(root.canvas))
    assertTrue(portal.frame.draw(portal.canvas))
    assertEquals(2, portal.bitmapDraws)
    // The first tile is still staged when the second is prepared.
    repeat(2) { assertTrue(portal.frame.draw(portal.canvas)) }
    assertEquals(4, portal.backend.rasterCalls)
    assertEquals(6, portal.bitmapDraws)
    assertTrue(root.frame.draw(root.canvas))
    assertEquals(1, root.backend.rasterCalls)
  }

  @Test
  @Config(qualifiers = "mdpi")
  fun cacheEvictsTheOldestUnstagedTileWhenDrawingNeedsTheOldestEntry() {
    val f = Fixture(budget = tileBudget(192, 192))
    f.backend.entries = entries(1, 1, 1)
    assertTrue(f.frame.draw(f.canvas))
    @Suppress("UNCHECKED_CAST")
    val cache = field(f.frame, "tiles") as android.util.LruCache<Int, *>
    f.backend.entries = entries(1, 1).also { it[it[1] + 1] = 45 }
    f.backend.onRaster = {
      cache.get(43)
      cache.get(44)
    }
    assertTrue(f.frame.draw(f.canvas))
    assertEquals(setOf(42, 44, 45), cache.snapshot().keys)
    assertTrue(f.frame.draw(f.canvas))
    assertEquals(4, f.backend.rasterCalls)
  }

  @Test
  @Config(qualifiers = "mdpi")
  fun sharedReservationTracksRetainedBytesAndAllowsReplacementAtCapacity() {
    var limit = 63
    var reserved = 0
    val budget =
        SkiaTileCache.Budget(256, 256, {}) {
          object : SkiaTileCache.Reservation {
            override fun limitForStagedTile(bytes: Int) = maxOf(reserved, limit)
            override fun restageCachedTile(bytes: Int) {
              reserved -= bytes
            }
            override fun finishAdmission(cacheBytes: Int, tileBytes: Int) {
              reserved = cacheBytes
            }
          }
        }
    val f = Fixture(budget = budget)
    f.backend.entries = entries(1)
    repeat(2) { assertTrue(f.frame.draw(f.canvas)) }
    assertEquals(2, f.backend.rasterCalls)
    assertEquals(0, reserved)

    limit = 64
    repeat(2) { assertTrue(f.frame.draw(f.canvas)) }
    assertEquals(3, f.backend.rasterCalls)
    assertEquals(64, reserved)
    // A full process can reuse the same cache's reservation for a new tag.
    f.backend.entries = entries(1).also { it[2] = 43 }
    repeat(2) { assertTrue(f.frame.draw(f.canvas)) }
    assertEquals(4, f.backend.rasterCalls)
    assertEquals(64, reserved)
    f.frame.removePortal()
    assertEquals(0, reserved)
  }

  @Test
  fun retryCountsAnUncachedTileOnceWhenItsLastStagedReferenceIsReleased() {
    val cache = SkiaTileCache(1, 1, tileBudget(64, 256))
    val tile = SkiaTileCache.Tile(Rect(0, 0, 4, 8), 1, mock<Bitmap>(), false, 128, 0)
    cache.stage(1, tile)
    cache.stage(2, tile)
    cache.noteDeniedAllocation(32)
    cache.clearStaged()

    assertEquals(128L, field(cache, "discardedRetryBytes"))
    assertEquals(160L, field(cache, "retrySurfaceAllowance"))
    cache.beginFrame()
    assertEquals(0L, field(cache, "discardedRetryBytes"))
    assertEquals(0L, field(cache, "retrySurfaceAllowance"))
  }

  @Test
  fun surfaceAllowanceCountsDistinctTilesAcrossAnAtomicReplacement() {
    val cache = SkiaTileCache(1, 1, tileBudget(64, 256))
    val reused = SkiaTileCache.Tile(Rect(0, 0, 2, 5), 1, mock<Bitmap>(), false, 40, 0)
    reused.watchToken = 1
    cache.recordDisplay(42, reused)
    cache.publishDisplay()
    cache.noteDeniedAllocation(32)
    assertEquals(72L, field(cache, "retrySurfaceAllowance"))

    cache.stage(1, reused)
    cache.noteDeniedAllocation(24)
    assertEquals(0L, field(cache, "retrySurfaceAllowance"))
    cache.noteDeniedAllocation(25)
    assertEquals(65L, field(cache, "retrySurfaceAllowance"))
  }

  @Test
  fun currentDisplayedTileCanCoverAnOlderCachedRevision() {
    val f = Fixture()
    val cache = field(f.frame, "tiles") as SkiaTileCache
    f.backend.entries = entries(1)
    assertTrue(f.frame.draw(f.canvas))
    val previous = checkNotNull(cache.get(42))
    val current = SkiaTileCache.Tile(previous.bounds, 2, mock<Bitmap>(), true, 64, 0)
    current.watchToken = 1
    cache.recordDisplay(42, current)
    cache.publishDisplay()
    whenever(f.canvas.isHardwareAccelerated).thenReturn(true)
    f.backend.entries = entries(1).also { it[4] = 2 }

    assertTrue(f.frame.draw(f.canvas))
    assertEquals(1, f.backend.rasterCalls)
    assertEquals(2, f.bitmapDraws)
    assertEquals(current, cache.displayedTile(42))
  }

  @Test
  fun pressureDuringRasterKeepsTheFrameDrawableWithoutRepopulatingTheCache() {
    val f = Fixture()
    val cache = field(f.frame, "tiles") as SkiaTileCache
    f.backend.onRaster = { if (f.backend.rasterCalls == 2) cache.onLowMemory() }

    assertTrue(f.frame.draw(f.canvas))
    assertEquals(2, f.bitmapDraws)
    assertEquals(0, cache.size())
    assertEquals(0L, f.stagedOnlyBytes())

    repeat(2) { assertTrue(f.frame.draw(f.canvas)) }
    assertEquals(4, f.backend.rasterCalls)
    assertEquals(6, f.bitmapDraws)
  }

  @Test
  fun hidingTheWindowBeforeTheFirstTileIsCachedSkipsAdmissionForThatFrame() {
    val f = Fixture()
    f.backend.onRaster = { if (f.backend.rasterCalls == 1) f.frame.onWindowHidden() }
    assertTrue(f.frame.draw(f.canvas))
    assertEquals(0, (field(f.frame, "tiles") as SkiaTileCache).size())
    assertEquals(2, f.bitmapDraws)
  }

  @Test
  fun evictionDuringPreparationCannotRemoveAlreadyStagedTile() {
    val f = Fixture()
    f.backend.onRaster = { if (f.backend.rasterCalls == 2) f.evictTiles() }
    assertTrue(f.frame.draw(f.canvas))
    assertEquals(2, f.bitmapDraws)
    assertEquals(f.backend.hit, f.drawnFrame())
    assertEquals(f.saves, f.restores)
  }

  @Test
  @Config(qualifiers = "mdpi")
  fun evictedStagedTileIsChargedOnceUntilItsLastEmission() {
    var staged = 0L
    var cached = 0
    var peak = 0L
    val budget =
        SkiaTileCache.Budget(64, 64, { delta ->
          staged += delta
          peak = maxOf(peak, staged + cached)
        }) {
          object : SkiaTileCache.Reservation {
            override fun limitForStagedTile(bytes: Int) = 64
            override fun restageCachedTile(bytes: Int) {
              staged += bytes
              cached -= bytes
              peak = maxOf(peak, staged + cached)
            }
            override fun finishAdmission(cacheBytes: Int, tileBytes: Int) {
              cached = cacheBytes
              staged -= tileBytes
              peak = maxOf(peak, staged + cached)
            }
          }
        }
    val f = Fixture(budget = budget)
    f.backend.entries = entries(1, 1, 1).also { it[it[1] + 1] = 42 }
    f.backend.onRaster = {
      if (f.backend.rasterCalls == 2) {
        assertEquals(64L, f.stagedOnlyBytes()) // Current raster destination.
        f.evictTiles()
        assertEquals(128L, f.stagedOnlyBytes()) // The first tile is still staged.
      }
    }
    val charges = mutableListOf<Long>()
    f.onBitmapDraw = { charges.add(f.stagedOnlyBytes()) }
    assertTrue(f.frame.draw(f.canvas))
    // The evicted tile fills the allowance, so the new tile also stays staged until drawn.
    assertEquals(listOf(128L, 128L, 64L), charges)
    assertEquals(128L, peak)
    assertEquals(0L, staged + cached)
    assertEquals(0L, f.stagedOnlyBytes())
  }

  @Implements(Bitmap::class)
  class ShadowTileBitmap {
    companion object {
      lateinit var allocate: () -> Bitmap

      @JvmStatic @Implementation
      fun createBitmap(width: Int, height: Int, config: Bitmap.Config): Bitmap = allocate()
    }
  }

  @Test
  @Config(qualifiers = "mdpi", shadows = [ShadowTileBitmap::class])
  fun cpuTileCountsPayloadDuringAllocationAndReconcilesActualSize() {
    var staged = 0L
    val f = Fixture(budget = tileBudget(1, 1) { staged += it })
    f.backend.entries = entries(1)
    ShadowTileBitmap.allocate = {
      assertEquals(64L, staged)
      throw OutOfMemoryError("allocation failed")
    }
    org.junit.Assert.assertThrows(OutOfMemoryError::class.java) { f.frame.draw(f.canvas) }
    assertEquals(0L, staged)
    val padded = mock<Bitmap>()
    whenever(padded.allocationByteCount).thenReturn(80)
    ShadowTileBitmap.allocate = {
      assertEquals(64L, staged)
      padded
    }
    f.backend.onRaster = { assertEquals(80L, staged) }
    f.onBitmapDraw = { assertEquals(80L, staged) }
    assertTrue(f.frame.draw(f.canvas))
    assertEquals(1, f.bitmapDraws)
    assertEquals(0L, staged)
  }

  @Test
  @Config(qualifiers = "mdpi")
  fun uncachedStagedBytesAreReleasedOnPreparationAndEmissionFailure() {
    var sharedBytes = 0L
    val f = Fixture(budget = tileBudget(1, 1) { sharedBytes += it })
    lateinit var destination: Bitmap
    f.backend.fillRaster = { _, bitmap -> destination = bitmap }
    f.backend.failAt = 2
    f.backend.onRaster = { assertEquals(64L * f.backend.rasterCalls, sharedBytes) }
    assertTrue(f.frame.draw(f.canvas))
    assertTrue(destination.isRecycled)
    assertEquals(0L, f.stagedOnlyBytes())

    assertEquals(0L, sharedBytes)
    f.backend.onRaster = {}
    f.onBitmapDraw = {
      assertEquals(128L, sharedBytes)
      throw IllegalStateException("draw failed")
    }
    org.junit.Assert.assertThrows(IllegalStateException::class.java) { f.frame.draw(f.canvas) }
    assertEquals(0L, sharedBytes)

    f.backend.fillRaster = { _, bitmap ->
      destination = bitmap
      assertEquals(64L, sharedBytes)
      throw IllegalStateException("raster failed")
    }
    org.junit.Assert.assertThrows(IllegalStateException::class.java) { f.frame.draw(f.canvas) }
    assertTrue(destination.isRecycled)
    assertEquals(0L, sharedBytes)
  }

  @Test
  @Config(qualifiers = "mdpi")
  fun failedStagingInsertionReleasesNewTileAndLeavesCachedTileUnpinned() {
    for (cached in listOf(false, true)) {
      var staged = 0L
      val f = Fixture(budget = tileBudget { staged += it })
      val cache = field(f.frame, "tiles") as SkiaTileCache
      if (cached) assertTrue(f.frame.draw(f.canvas))
      val table =
          object : android.util.SparseArray<SkiaTileCache.Tile>() {
            override fun put(key: Int, value: SkiaTileCache.Tile) {
              if (size() == 1) throw OutOfMemoryError("staging table growth failed")
              super.put(key, value)
            }
          }
      setField(cache, "stagedTiles", table)
      org.junit.Assert.assertThrows(OutOfMemoryError::class.java) { f.frame.draw(f.canvas) }
      cache.evictAll()
      assertEquals(0, table.size())
      assertEquals(0L, f.stagedOnlyBytes())
      assertEquals(0L, staged)
    }
  }

  @Test
  fun staleTokenRejectsPreparedBatch() {
    val f = Fixture()
    f.backend.isCurrent = false
    assertTrue(f.frame.draw(f.canvas))
    assertEquals(2, f.backend.rasterCalls)
    assertEquals(0, f.bitmapDraws)
    assertEquals(null, f.drawnFrame())
  }

  @Test
  @Config(qualifiers = "mdpi")
  fun cpuTilesDrawnToACustomCanvasStayUsableAfterTheirLastOwnerReleasesThem() {
    for (admit in listOf(false, true)) {
      for (publish in listOf(false, true)) {
        val f = Fixture(budget = tileBudget(process = if (admit) 128 else 0))
        val pixels = mutableListOf<Bitmap>()
        f.backend.fillRaster = { _, bitmap -> pixels.add(bitmap) }
        f.backend.isCurrent = publish
        assertTrue(f.frame.draw(f.canvas))
        assertEquals(2, pixels.size)
        assertEquals(if (publish) 2 else 0, f.bitmapDraws)
        assertTrue(pixels.all { it.isRecycled == (!admit && !publish) })
        (field(f.frame, "tiles") as SkiaTileCache).evictAll()
        assertTrue(pixels.all { it.isRecycled == !publish })
      }
    }
  }

  @Test
  @Config(qualifiers = "mdpi")
  @GraphicsMode(GraphicsMode.Mode.NATIVE)
  fun bitmapCanvasPreservesDestinationWhenEvictedTileWrappersAreRecycled() {
    val f = Fixture()
    val source = mutableListOf<Bitmap>()
    f.backend.fillRaster = { _, bitmap ->
      bitmap.eraseColor(Color.RED)
      source.add(bitmap)
    }
    val target = Bitmap.createBitmap(4, 4, Bitmap.Config.ARGB_8888)
    assertTrue(f.frame.draw(Canvas(target)))
    val drawn = pixels(target)
    assertTrue(drawn.any { it == Color.RED })
    assertEquals(2, source.size)
    f.evictTiles()
    assertTrue(source.all { it.isRecycled })
    assertArrayEquals(drawn, pixels(target))
  }

  @Test
  @Config(sdk = [29], qualifiers = "mdpi")
  @GraphicsMode(GraphicsMode.Mode.NATIVE)
  fun recordingCanvasReleasesTileWrappersUnlessAnotherCanvasReceivedThem() {
    for (hardware in listOf(false, true)) {
      for (custom in listOf(false, true)) {
        val f = Fixture()
        val pixels = mutableListOf<Bitmap>()
        if (hardware) {
          f.backend.entries = entries(1)
          val bitmap = Bitmap.createBitmap(4, 4, Bitmap.Config.ARGB_8888)
          f.backend.gpuBitmap = bitmap
          pixels.add(bitmap)
          whenever(f.canvas.isHardwareAccelerated).thenReturn(true)
        } else {
          f.backend.fillRaster = { _, bitmap -> pixels.add(bitmap) }
        }
        val node = RenderNode("tiles").apply { setPosition(0, 0, 4, 4) }
        try {
          assertTrue(f.frame.draw(node.beginRecording()))
        } finally {
          node.endRecording()
        }
        if (custom) assertTrue(f.frame.draw(f.canvas))
        assertEquals(if (hardware) 1 else 2, pixels.size)
        assertTrue(pixels.none { it.isRecycled })
        f.evictTiles()
        assertTrue(pixels.all { it.isRecycled == !custom })
        node.discardDisplayList()
      }
    }
  }

  @Test
  fun sameSceneGeometryChangeReusesTilesButReplacementSceneDoesNot() {
    val f = Fixture()
    f.frame.draw(f.canvas)
    f.backend.entries[17] = java.lang.Float.floatToRawIntBits(2f) // entry matrix translation
    f.frame.draw(f.canvas)
    assertEquals(2, f.backend.rasterCalls)
    f.backend.sameScene = false
    f.frame.draw(f.canvas)
    assertEquals(4, f.backend.rasterCalls)
  }

  @Test
  fun attachedEmptyFramePublishesWithoutRasterizing() {
    val f = Fixture()
    f.backend.entries = entries()
    assertTrue(f.frame.draw(f.canvas))
    assertEquals(f.backend.hit, f.drawnFrame())
    assertEquals(0, f.backend.rasterCalls)
    assertEquals(0, f.bitmapDraws)
  }

  @Test
  fun clipEmptyIsSuccessfulSkip() {
    val f = Fixture()
    whenever(f.canvas.getClipBounds(any<Rect>())).thenReturn(false)
    assertTrue(f.frame.draw(f.canvas))
    assertEquals(0, f.backend.rasterCalls)
    assertEquals(0, f.bitmapDraws)
    assertEquals(f.backend.hit, f.drawnFrame())
    assertEquals(f.saves, f.restores)
  }

  @Test
  @Config(sdk = [29], qualifiers = "mdpi")
  @GraphicsMode(GraphicsMode.Mode.NATIVE)
  fun paddedHardwareTileUsesReportedAllocationForStagingAndCacheAdmission() {
    var staged = 0L
    val f = Fixture(budget = tileBudget(64, 64) { staged += it })
    f.backend.entries = entries(1)
    whenever(f.canvas.isHardwareAccelerated).thenReturn(true)
    val pixels = Bitmap.createBitmap(4, 6, Bitmap.Config.ARGB_8888)
    pixels.reconfigure(4, 4, Bitmap.Config.ARGB_8888)
    assertEquals(96, pixels.allocationByteCount)
    f.backend.gpuBitmap = pixels
    f.onBitmapDraw = { assertEquals(96L, staged) }

    repeat(2) { assertTrue(f.frame.draw(f.canvas)) }
    assertEquals(2, f.backend.gpuCalls)
    assertEquals(2, f.bitmapDraws)
    assertEquals(0L, staged)
  }

  @Test
  @Config(sdk = [29])
  fun gpuFailureFallsBackToCpuBeforeEmission() {
    val f = Fixture()
    whenever(f.canvas.isHardwareAccelerated).thenReturn(true)
    f.frame.draw(f.canvas)
    assertEquals(2, f.backend.gpuCalls)
    assertEquals(2, f.backend.rasterCalls)
    assertEquals(2, f.bitmapDraws)
  }

  @Test
  @Config(sdk = [29])
  fun gpuAndCpuFailureNeverEmit() {
    val f = Fixture()
    whenever(f.canvas.isHardwareAccelerated).thenReturn(true)
    f.backend.failAt = 1
    f.frame.draw(f.canvas)
    assertEquals(1, f.backend.gpuCalls)
    assertEquals(1, f.backend.rasterCalls)
    assertEquals(0, f.bitmapDraws)
    assertEquals(f.saves, f.restores)
  }

  @Test
  fun firstFailureConsumesDownWithoutNativeFallback() {
    val f = Fixture()
    f.backend.failAt = 1
    f.frame.draw(f.canvas)
    val native: SkiaFrame.NativeTouchDispatcher = mock()
    val down =
        android.view.MotionEvent.obtain(0, 0, android.view.MotionEvent.ACTION_DOWN, 1f, 1f, 0)
    try {
      assertTrue(f.frame.dispatchTouch(down, native))
      Mockito.verifyNoInteractions(native)
    } finally {
      down.recycle()
    }
  }

  @Test
  fun capturedStreamDoesNotFollowAReplacementWithTheSameTag() {
    val context = RuntimeEnvironment.getApplication()
    val first = android.view.View(context)
    val replacement = android.view.View(context)
    first.id = 42
    replacement.id = first.id
    var current = first
    val capture = SkiaEmbeddedTouchCapture { tag -> current.takeIf { it.id == tag } }
    val actions = mutableListOf<Int>()
    first.setOnTouchListener { _, event ->
      actions.add(event.actionMasked)
      true
    }
    replacement.setOnTouchListener { _, _ -> throw AssertionError("Received the old stream") }
    val record = intArrayOf(42, 4, 4, 1f.toBits(), 0, 0, 0, 1f.toBits(), 0, 0, 0, 1f.toBits())
    capture.start(SkiaGestureTarget(record, 0))
    for (action in listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_MOVE, MotionEvent.ACTION_UP)) {
      val event = MotionEvent.obtain(0, 1, action, 1f, 1f, 0)
      try {
        assertTrue(capture.dispatch(event))
      } finally {
        event.recycle()
      }
      current = replacement
    }
    assertEquals(listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_CANCEL), actions)
  }

  @Test
  fun recoveryBeforeNextInputCancelsNativeCaptureExactlyOnce() {
    val f = Fixture()
    val gateField = SkiaFrame::class.java.getDeclaredField("inputGate")
    gateField.isAccessible = true
    val gate = gateField.get(f.frame) as SkiaFrameInputGate
    gate.succeeded()
    gate.event(android.view.MotionEvent.ACTION_DOWN)
    val captured = android.view.View(f.root.context)
    captured.id = 42
    f.root.addView(captured)
    whenever(f.manager.getViewForSkia(42)).thenReturn(captured)
    val actions = mutableListOf<Int>()
    captured.setOnTouchListener { _, event ->
      actions.add(event.actionMasked)
      true
    }
    val capture = field(f.frame, "capture") as SkiaEmbeddedTouchCapture
    val record = intArrayOf(42, 4, 4, 1f.toBits(), 0, 0, 0, 1f.toBits(), 0, 0, 0, 1f.toBits())
    capture.start(SkiaGestureTarget(record, 0))
    val down = android.view.MotionEvent.obtain(0, 0, android.view.MotionEvent.ACTION_DOWN, 1f, 1f, 0)
    try {
      capture.dispatch(down)
    } finally {
      down.recycle()
    }
    f.backend.isCurrent = false
    f.frame.draw(f.canvas)
    f.backend.isCurrent = true
    f.frame.draw(f.canvas)
    val native: SkiaFrame.NativeTouchDispatcher = mock()
    for (action in
        intArrayOf(android.view.MotionEvent.ACTION_MOVE, android.view.MotionEvent.ACTION_UP)) {
      val event = android.view.MotionEvent.obtain(0, 1, action, 1f, 1f, 0)
      try {
        assertTrue(f.frame.dispatchTouch(event, native))
      } finally {
        event.recycle()
      }
    }
    assertEquals(listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_CANCEL), actions)
    Mockito.verifyNoInteractions(native)
  }

  @Test
  @GraphicsMode(GraphicsMode.Mode.NATIVE)
  fun softwareCanvasFailedSecondTilePreservesPixelsMatrixAndClip() {
    val f = Fixture()
    // Include both solid and native entries before either fallible tile.
    f.backend.entries = entries(3, 2, 1, 1)
    f.backend.failAt = 2
    f.backend.fillRaster = { _, bitmap -> bitmap.eraseColor(Color.RED) }
    val target = Bitmap.createBitmap(64, 64, Bitmap.Config.ARGB_8888)
    target.eraseColor(Color.rgb(17, 39, 71))
    val canvas = Canvas(target)
    inheritedCanvasState(canvas)
    val beforePixels = pixels(target)
    val beforeMatrix = matrixValues(canvas)
    val beforeClip = Rect().also { canvas.getClipBounds(it) }
    val beforeSaveCount = canvas.saveCount

    assertTrue(f.frame.drawSurface(canvas))

    assertEquals(2, f.backend.rasterCalls)
    assertArrayEquals(beforePixels, pixels(target))
    assertArrayEquals(beforeMatrix, matrixValues(canvas), 0f)
    assertEquals(beforeClip, Rect().also { canvas.getClipBounds(it) })
    assertEquals(beforeSaveCount, canvas.saveCount)
    assertEquals(null, f.drawnFrame())
    // The native entry would resolve its View through this manager if emitted.
    Mockito.verifyNoInteractions(f.manager)
  }

  @Test
  @GraphicsMode(GraphicsMode.Mode.NATIVE)
  fun softwareCanvasStagingMatchesIndependentNestedClipScrollOpacityOracle() {
    val f = Fixture()
    val e = entries(0, 0, 1, 1)
    val end = e.last()
    // Two nested groups, then two sibling raster leaves within the inner group.
    e[1] = end
    e[24] = end
    fun value(index: Int, number: Float) {
      e[index] = java.lang.Float.floatToRawIntBits(number)
    }
    fun group(
        i: Int,
        width: Float,
        height: Float,
        radius: Float,
        x: Float,
        y: Float,
        scrollX: Float,
        scrollY: Float,
    ) {
      e[i + 4] = 1
      value(i + 5, width)
      value(i + 6, height)
      for (j in 0..3) value(i + 10 + j, radius)
      value(i + 16, x)
      value(i + 19, y)
      value(i + 8, scrollX)
      value(i + 9, scrollY)
    }
    group(1, 20f, 16f, 3f, 2f, 3f, 1f, 2f)
    value(1 + 7, 0.5f)
    group(24, 12f, 12f, 2f, 2f, 1f, 1f, 0f)
    value(47 + 5, 8f)
    value(47 + 6, 7f)
    value(47 + 16, 1f)
    value(47 + 19, 2f)
    value(70 + 5, 6f)
    value(70 + 6, 6f)
    value(70 + 16, 6f)
    value(70 + 19, 4f)
    f.backend.entries = e
    val firstColor = Color.rgb(220, 40, 30)
    val secondColor = Color.rgb(30, 90, 220)
    f.backend.fillRaster = { tag, bitmap ->
      bitmap.eraseColor(if (tag == 44) firstColor else secondColor)
    }
    val actual = Bitmap.createBitmap(64, 64, Bitmap.Config.ARGB_8888)
    val expected = Bitmap.createBitmap(64, 64, Bitmap.Config.ARGB_8888)
    val background = Color.rgb(17, 39, 71)
    actual.eraseColor(background)
    expected.eraseColor(background)
    val actualCanvas = Canvas(actual)
    val expectedCanvas = Canvas(expected)
    inheritedCanvasState(actualCanvas)
    inheritedCanvasState(expectedCanvas)
    val beforeMatrix = matrixValues(actualCanvas)
    val beforeClip = Rect().also { actualCanvas.getClipBounds(it) }
    val beforeSaveCount = actualCanvas.saveCount
    assertTrue(f.frame.draw(actualCanvas))

    // Independent explicit scene: do not call the packed-entry walker to build the oracle.
    val density = f.root.resources.displayMetrics.density
    val save = expectedCanvas.save()
    expectedCanvas.scale(density, density)
    expectedCanvas.translate(2f, 3f)
    expectedCanvas.clipRect(0f, 0f, 20f, 16f)
    val outerClip = Path().apply { addRoundRect(0f, 0f, 20f, 16f, 3f, 3f, Path.Direction.CW) }
    expectedCanvas.clipPath(outerClip)
    expectedCanvas.saveLayerAlpha(null, 128)
    expectedCanvas.translate(-1f, -2f)
    expectedCanvas.translate(2f, 1f)
    expectedCanvas.clipRect(0f, 0f, 12f, 12f)
    val innerClip = Path().apply { addRoundRect(0f, 0f, 12f, 12f, 2f, 2f, Path.Direction.CW) }
    expectedCanvas.clipPath(innerClip)
    expectedCanvas.translate(-1f, 0f)
    val bitmapPaint = Paint(Paint.FILTER_BITMAP_FLAG)
    fun drawLeaf(x: Float, y: Float, width: Float, height: Float, color: Int) {
      val leafSave = expectedCanvas.save()
      expectedCanvas.translate(x, y)
      val pixelWidth = Math.ceil((width * density).toDouble()).toInt()
      val pixelHeight = Math.ceil((height * density).toDouble()).toInt()
      val source = Bitmap.createBitmap(pixelWidth, pixelHeight, Bitmap.Config.ARGB_8888)
      source.eraseColor(color)
      expectedCanvas.drawBitmap(
          source,
          null,
          RectF(0f, 0f, pixelWidth / density, pixelHeight / density),
          bitmapPaint,
      )
      expectedCanvas.restoreToCount(leafSave)
    }
    drawLeaf(1f, 2f, 8f, 7f, firstColor)
    drawLeaf(6f, 4f, 6f, 6f, secondColor)
    expectedCanvas.restoreToCount(save)

    assertEquals(2, f.backend.rasterCalls)
    assertTrue("Oracle must actually paint pixels", pixels(expected).any { it != background })
    assertArrayEquals(pixels(expected), pixels(actual))
    assertArrayEquals(beforeMatrix, matrixValues(actualCanvas), 0f)
    assertEquals(beforeClip, Rect().also { actualCanvas.getClipBounds(it) })
    assertEquals(beforeSaveCount, actualCanvas.saveCount)
  }

  private fun inheritedCanvasState(canvas: Canvas) {
    canvas.translate(7f, 5f)
    canvas.scale(1.25f, 0.9f)
    canvas.clipRect(1f, 1f, 34f, 28f)
  }

  @Suppress("DEPRECATION")
  private fun matrixValues(canvas: Canvas): FloatArray {
    val matrix = Matrix()
    canvas.getMatrix(matrix)
    return FloatArray(9).also { matrix.getValues(it) }
  }

  private fun pixels(bitmap: Bitmap): IntArray =
      IntArray(bitmap.width * bitmap.height).also {
        bitmap.getPixels(it, 0, bitmap.width, 0, 0, bitmap.width, bitmap.height)
      }

  @Test
  @org.robolectric.annotation.LooperMode(org.robolectric.annotation.LooperMode.Mode.PAUSED)
  fun failedFrameCancelsStationaryNativeLongPressWithoutAnotherInputEvent() {
    checkStationaryPressCancellation(retire = false)
  }

  @Test
  @org.robolectric.annotation.LooperMode(org.robolectric.annotation.LooperMode.Mode.PAUSED)
  fun retiringFrameCancelsStationaryNativeLongPressWithoutAnotherInputEvent() {
    checkStationaryPressCancellation(retire = true)
  }

  private fun checkStationaryPressCancellation(retire: Boolean) {
    val f = Fixture()
    val child = android.view.View(f.root.context)
    var longPresses = 0
    var cancellations = 0
    val timer = Runnable { longPresses++ }
    val handler = android.os.Handler(android.os.Looper.getMainLooper())
    child.setOnTouchListener { _, event ->
      when (event.actionMasked) {
        android.view.MotionEvent.ACTION_DOWN -> handler.postDelayed(timer, 500)
        android.view.MotionEvent.ACTION_CANCEL -> {
          cancellations++
          handler.removeCallbacks(timer)
        }
      }
      true
    }
    f.root.addView(child, FrameLayout.LayoutParams(40, 40))
    f.root.measure(
        android.view.View.MeasureSpec.makeMeasureSpec(40, android.view.View.MeasureSpec.EXACTLY),
        android.view.View.MeasureSpec.makeMeasureSpec(40, android.view.View.MeasureSpec.EXACTLY),
    )
    f.root.layout(0, 0, 40, 40)
    val gateField =
        SkiaFrame::class.java.getDeclaredField("inputGate").also { it.isAccessible = true }
    val gate = gateField.get(f.frame) as SkiaFrameInputGate
    gate.succeeded()
    gate.event(android.view.MotionEvent.ACTION_DOWN)
    val down =
        android.view.MotionEvent.obtain(0, 0, android.view.MotionEvent.ACTION_DOWN, 10f, 10f, 0)
    try {
      assertTrue(f.root.dispatchTouchEvent(down))
      SkiaFrame::class
          .java
          .getDeclaredField("nativeStreamStarted")
          .also { it.isAccessible = true }
          .setBoolean(f.frame, true)
      SkiaFrame::class
          .java
          .getDeclaredField("lastInputEvent")
          .also { it.isAccessible = true }
          .set(f.frame, android.view.MotionEvent.obtain(down))
    } finally {
      down.recycle()
    }
    if (retire) {
      f.frame.removePortal()
    } else {
      f.backend.failAt = 1
      assertTrue(f.frame.draw(f.canvas))
    }
    assertEquals(1, cancellations)
    org.robolectric.shadows.ShadowLooper.idleMainLooper(
        600,
        java.util.concurrent.TimeUnit.MILLISECONDS,
    )
    assertEquals(0, longPresses)
    if (retire) f.frame.removePortal() else f.frame.draw(f.canvas)
    assertEquals(SkiaFrameInputGate.CONSUME, gate.event(android.view.MotionEvent.ACTION_MOVE))
    assertEquals(1, cancellations)
  }

  /** Simulated dialog dispatch chain, not ReactModalHostView's JS dispatcher integration. */
  private class ModalDialog : FrameLayout(RuntimeEnvironment.getApplication()) {
    val dispatcher = SkiaFrame.ModalTouchDispatcher()
    val dialogActions = mutableListOf<Int>()
    val nativeActions = mutableListOf<Int>()

    override fun dispatchTouchEvent(event: android.view.MotionEvent): Boolean {
      dialogActions.add(event.actionMasked)
      return dispatcher.dispatch(this, event) { nativeEvent -> dispatchNative(nativeEvent) }
    }

    // Seed the real Android child touch target without invoking native Skia hit testing.
    fun dispatchNative(event: android.view.MotionEvent): Boolean {
      nativeActions.add(event.actionMasked)
      return super.dispatchTouchEvent(event)
    }
  }

  private class ModalFixture(val dialog: ModalDialog = ModalDialog()) {
    val backend = FakeBackend().apply { entries = entries() }
    val root = com.facebook.react.views.view.ReactViewGroup(RuntimeEnvironment.getApplication())
    val frame =
        SkiaFrame(
            root,
            1,
            1,
            mock<SurfaceMountingManager>(),
            null,
            backend,
            tileBudget(),
        )
    val childActions = mutableListOf<Int>()
    val child =
        object : android.view.View(RuntimeEnvironment.getApplication()) {
          override fun onTouchEvent(event: android.view.MotionEvent): Boolean {
            childActions.add(event.actionMasked)
            return true
          }
        }

    init {
      setField(root, "portalFrame", frame)
      root.addView(child, android.view.ViewGroup.LayoutParams(32, 32))
      dialog.addView(root, android.view.ViewGroup.LayoutParams(32, 32))
      dialog.layout(0, 0, 32, 32)
      root.layout(0, 0, 32, 32)
      child.layout(0, 0, 32, 32)
    }

    fun seedDown(nativeStarted: Boolean) {
      val down =
          android.view.MotionEvent.obtain(0, 0, android.view.MotionEvent.ACTION_DOWN, 4f, 4f, 0)
      try {
        if (nativeStarted) {
          setField(frame, "forwardingModalTouch", true)
          try {
            assertTrue(dialog.dispatchNative(down))
          } finally {
            setField(frame, "forwardingModalTouch", false)
          }
        }
        val gate = field(frame, "inputGate") as SkiaFrameInputGate
        gate.succeeded()
        gate.event(android.view.MotionEvent.ACTION_DOWN)
        setField(frame, "lastInputEvent", android.view.MotionEvent.obtain(down))
        setField(frame, "nativeStreamStarted", nativeStarted)
        setField(frame, "modalTouchOwner", java.lang.ref.WeakReference(dialog.dispatcher))
        setField(dialog.dispatcher, "active", frame)
        setField(dialog.dispatcher, "dialogOwner", java.lang.ref.WeakReference(dialog))
        setField(dialog.dispatcher, "lastDialogEvent", android.view.MotionEvent.obtain(down))
        if (!nativeStarted) {
          @Suppress("UNCHECKED_CAST")
          val pending = field(frame, "pending") as java.util.ArrayDeque<android.view.MotionEvent>
          pending.add(android.view.MotionEvent.obtain(down))
          setField(frame, "pendingDownFrame", backend.hit)
        }
      } finally {
        down.recycle()
      }
    }

    fun fail() {
      backend.isCurrent = false
      frame.draw(Canvas(Bitmap.createBitmap(32, 32, Bitmap.Config.ARGB_8888)))
    }

    fun send(action: Int) {
      val event = android.view.MotionEvent.obtain(0, 10, action, 4f, 4f, 0)
      try {
        assertTrue(dialog.dispatchTouchEvent(event))
      } finally {
        event.recycle()
      }
    }
  }

  @Test
  fun modalFailureImmediatelyCancelsThroughDialogAndChildOnceThenSwallowsTail() {
    val f = ModalFixture()
    f.seedDown(nativeStarted = true)
    assertEquals(listOf(android.view.MotionEvent.ACTION_DOWN), f.childActions)
    f.fail() // No subsequent MotionEvent is needed to terminate the native stream.
    assertEquals(listOf(android.view.MotionEvent.ACTION_CANCEL), f.dialog.dialogActions)
    assertEquals(
        listOf(android.view.MotionEvent.ACTION_DOWN, android.view.MotionEvent.ACTION_CANCEL),
        f.childActions,
    )
    assertEquals(f.childActions, f.dialog.nativeActions)
    f.send(android.view.MotionEvent.ACTION_MOVE)
    f.send(android.view.MotionEvent.ACTION_UP)
    assertEquals(
        listOf(android.view.MotionEvent.ACTION_DOWN, android.view.MotionEvent.ACTION_CANCEL),
        f.childActions,
    )
    assertEquals(f.childActions, f.dialog.nativeActions)
    assertEquals(null, field(f.dialog.dispatcher, "active"))
  }

  @Test
  fun oldPortalCleanupPreservesTheReplacementHostBoundary() {
    val outer = Fixture()
    var invalidations = 0
    val host =
        object : FrameLayout(outer.root.context) {
          override fun postInvalidateOnAnimation() {
            invalidations++
          }
        }
    outer.root.addView(host)
    val child = android.view.View(host.context).apply { id = 42 }
    host.addView(child)
    whenever(outer.manager.getViewForSkia(42)).thenReturn(child)

    fun portal() = SkiaFrame(host, 1, 7, outer.manager, null, outer.backend, tileBudget())
    val old = portal()
    old.removePortal()
    val replacement = portal()
    assertEquals(null, outer.frame.embeddedViews.find(42))
    old.removePortal()
    assertEquals(null, outer.frame.embeddedViews.find(42))
    val before = invalidations
    SkiaPortalRegistration.invalidatePortals(2)
    assertEquals(before, invalidations)
    SkiaPortalRegistration.invalidatePortals(1)
    assertEquals(before + 1, invalidations)
    replacement.removePortal()
    SkiaPortalRegistration.invalidatePortals(1)
    assertEquals(before + 1, invalidations)
    assertEquals(child, outer.frame.embeddedViews.find(42))
  }

  @Test
  fun retiringModalPortalCancelsStartedNativeStreamBeforeReplacement() {
    val f = ModalFixture()
    f.seedDown(nativeStarted = true)
    f.frame.removePortal()
    assertEquals(listOf(android.view.MotionEvent.ACTION_CANCEL), f.dialog.dialogActions)
    assertEquals(
        listOf(android.view.MotionEvent.ACTION_DOWN, android.view.MotionEvent.ACTION_CANCEL),
        f.childActions,
    )
    f.frame.removePortal()
    f.send(android.view.MotionEvent.ACTION_UP)
    assertEquals(f.childActions, f.dialog.nativeActions)
    assertEquals(2, f.childActions.size)
  }

  @Test
  fun retiringModalReleasesQueuedDownWithoutSendingNativeCancel() {
    val f = ModalFixture()
    f.seedDown(nativeStarted = false)
    f.frame.removePortal()
    assertEquals(null, field(f.dialog.dispatcher, "lastDialogEvent"))
    assertTrue(f.childActions.isEmpty())
    assertTrue(f.dialog.nativeActions.isEmpty())
  }

  @Test
  fun modalPendingDownFailureDoesNotInventNativeCancel() {
    val f = ModalFixture()
    f.seedDown(nativeStarted = false)
    f.fail()
    assertTrue(f.dialog.dialogActions.isEmpty())
    assertTrue(f.dialog.nativeActions.isEmpty())
    assertTrue(f.childActions.isEmpty())
    assertTrue((field(f.frame, "pending") as java.util.ArrayDeque<*>).isEmpty())
    f.send(android.view.MotionEvent.ACTION_MOVE)
    f.send(android.view.MotionEvent.ACTION_UP)
    assertTrue(f.dialog.nativeActions.isEmpty())
    assertTrue(f.childActions.isEmpty())
  }

  @Test
  fun staleModalOwnerCannotCancelReplacementActiveFrame() {
    val old = ModalFixture()
    old.seedDown(nativeStarted = true)
    old.dialog.removeView(old.root)
    val replacement = ModalFixture(old.dialog)
    replacement.seedDown(nativeStarted = true)
    old.dialog.dialogActions.clear()
    old.dialog.nativeActions.clear()
    old.fail()
    assertTrue(old.dialog.dialogActions.isEmpty())
    assertTrue(old.dialog.nativeActions.isEmpty())
    assertEquals(listOf(android.view.MotionEvent.ACTION_DOWN), replacement.childActions)
    assertTrue(field(old.dialog.dispatcher, "active") === replacement.frame)
    val up = android.view.MotionEvent.obtain(0, 10, android.view.MotionEvent.ACTION_UP, 4f, 4f, 0)
    try {
      assertTrue(old.dialog.dispatchNative(up))
    } finally {
      up.recycle()
    }
    assertEquals(
        listOf(android.view.MotionEvent.ACTION_DOWN, android.view.MotionEvent.ACTION_UP),
        replacement.childActions,
    )
  }

  companion object {
    private fun field(owner: Any, name: String): Any? =
        owner.javaClass.getDeclaredField(name).also { it.isAccessible = true }.get(owner)

    private fun setField(owner: Any, name: String, value: Any?) {
      owner.javaClass.getDeclaredField(name).also { it.isAccessible = true }.set(owner, value)
    }

    private fun tileBudget(
        surface: Int = 16 * 1024 * 1024,
        process: Int = 64 * 1024 * 1024,
        changeStagedBytes: LongConsumer = LongConsumer {},
    ) =
        SkiaTileCache.Budget(surface, process, changeStagedBytes) {
          object : SkiaTileCache.Reservation {
            override fun limitForStagedTile(bytes: Int) = Int.MAX_VALUE
            override fun restageCachedTile(bytes: Int) {
              changeStagedBytes.accept(bytes.toLong())
            }
            override fun finishAdmission(cacheBytes: Int, tileBytes: Int) {
              changeStagedBytes.accept(-tileBytes.toLong())
            }
          }
        }

    private fun entries(vararg modes: Int): IntArray {
      val end = 1 + 23 * modes.size
      return IntArray(end + 1).also { e ->
        modes.forEachIndexed { index, mode ->
          val i = 1 + index * 23
          e[i] = i + 23
          e[i + 1] = 42 + index
          e[i + 2] = mode
          e[i + 3] = 1
          e[i + 5] = java.lang.Float.floatToRawIntBits(4f)
          e[i + 6] = java.lang.Float.floatToRawIntBits(4f)
          e[i + 7] = java.lang.Float.floatToRawIntBits(1f)
          for (j in intArrayOf(0, 4, 8)) e[i + 14 + j] = java.lang.Float.floatToRawIntBits(1f)
        }
        e[end] = end
      }
    }
  }
}
