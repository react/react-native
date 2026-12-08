/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#if defined(__ANDROID__) || defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
#include "SkiaRasterLedger.h"
#include "SkiaImageBlur.h"
#include "SkiaRasterCharge.h"

#ifdef __ANDROID__
#include "platform/skia/android/SkiaHardwareBufferWatch.h"
#endif

#include <algorithm>
#include <cassert>
#include <mutex>

namespace facebook::react::skia {
namespace {
std::mutex budgetMutex;
size_t blurWorkspaceBytes{};
size_t platformRasterBytes{};
size_t cachedMetalTargetBytes{};
size_t inFlightMetalDrawableBytes{};
size_t inFlightMetalTargetBytes{};
size_t cpuRasterBytes{};
size_t imageConversionBytes{};
uint64_t stagedTileBytes{};
size_t cachedTileBytes{};
uint64_t ganeshCacheBytes{};

RasterWorkingSet rasterWorkingSetLocked() {
  RasterWorkingSet usage{imagePixelUsage(), retainedRenderRecordBytes(), blurWorkspaceBytes,
          cpuRasterBytes, platformRasterBytes - cachedMetalTargetBytes, cachedMetalTargetBytes, stagedTileBytes,
          cachedTileBytes, ganeshCacheBytes};
#ifdef __ANDROID__
  usage.inFlightTileBytes = inFlightHardwareBufferBytes();
#endif
  usage.inFlightMetalDrawableBytes = inFlightMetalDrawableBytes;
  usage.inFlightMetalTargetBytes = inFlightMetalTargetBytes;
  usage.imageConversionBytes = imageConversionBytes;
  return usage;
}
} // namespace

namespace detail {
std::atomic<uint64_t> blurRevision{0};

void notifyBlurWaiters() noexcept {
  blurRevision.fetch_add(1, std::memory_order_release);
  blurRevision.notify_all();
}

bool tryReserveBlurWorkspace(
    int width, int height, uint32_t radius, bool onlyJob, ImageBlurWorkspace& layout) {
  std::lock_guard lock(budgetMutex);
  const auto room = rasterWorkingSetLocked().availableBytes();
  layout = imageBlurWorkspace(width, height, radius, room);
  // A required over-budget computation can proceed once it has exclusive use.
  if (!onlyJob && layout.reservation > room)
    return false;
  blurWorkspaceBytes += layout.reservation;
  return true;
}

void releaseBlurWorkspace(size_t bytes) {
  if (bytes != 0) {
    std::lock_guard lock(budgetMutex);
    assert(bytes <= blurWorkspaceBytes);
    blurWorkspaceBytes -= bytes;
  }
}

void transferBlurWorkspaceToPixels(
    size_t reserved, std::atomic<uint64_t>& pixels, size_t bytes) {
  std::lock_guard lock(budgetMutex);
  assert(reserved <= blurWorkspaceBytes);
  blurWorkspaceBytes -= reserved;
  pixels.fetch_add(bytes, std::memory_order_relaxed);
}

} // namespace detail

void detail::updateGaneshCacheBytes(size_t previous, size_t next) {
  if (next == previous)
    return;
  {
    std::lock_guard lock(budgetMutex);
    assert(previous <= ganeshCacheBytes);
    ganeshCacheBytes = ganeshCacheBytes - previous + next;
  }
  if (previous > next)
    notifyBlurWaiters();
}

void detail::releaseRasterCharge(std::atomic<uint64_t>& counter, uint64_t bytes) noexcept {
  if (bytes != 0) {
    counter.fetch_sub(bytes, std::memory_order_relaxed);
    detail::notifyBlurWaiters();
  }
}

const size_t RasterWorkingSet::capacityBytes = RasterWorkingSet::budgetBytes;

RasterWorkingSet rasterWorkingSet() {
  std::lock_guard lock(budgetMutex);
  return rasterWorkingSetLocked();
}

size_t availableRasterBytes() {
  std::lock_guard lock(budgetMutex);
  return rasterWorkingSetLocked().availableBytes();
}

size_t resizeCachedTileBytes(size_t previous, size_t wanted) {
  {
    std::lock_guard lock(budgetMutex);
    assert(previous <= cachedTileBytes);
    if (wanted >= previous) {
      const size_t growth = std::min(wanted - previous, rasterWorkingSetLocked().availableBytes());
      cachedTileBytes += growth;
      return previous + growth;
    }
    cachedTileBytes -= previous - wanted;
  }
  detail::notifyBlurWaiters();
  return wanted;
}

void stageReservedGpuTile(size_t bytes) {
  std::lock_guard lock(budgetMutex);
  assert(bytes <= platformRasterBytes - cachedMetalTargetBytes);
  platformRasterBytes -= bytes;
  stagedTileBytes += bytes;
}

#ifdef __ANDROID__
void releaseHardwareTileCache(const void* owner, size_t bytes) {
  std::lock_guard lock(budgetMutex);
  assert(bytes <= cachedTileBytes);
  retireHardwareBufferCache(owner);
  cachedTileBytes -= bytes;
  detail::notifyBlurWaiters();
}

void retireStagedHardwareTile(uint64_t token, int surface, size_t bytes) {
  std::lock_guard lock(budgetMutex);
  assert(bytes <= stagedTileBytes);
  retainInFlightHardwareBuffer(token, surface, bytes);
  stagedTileBytes -= bytes;
  detail::notifyBlurWaiters();
}
#endif

void restageCachedTile(size_t bytes) {
  std::lock_guard lock(budgetMutex);
  assert(bytes <= cachedTileBytes);
  cachedTileBytes -= bytes;
  stagedTileBytes += bytes;
}

size_t stagedTileCacheLimit(size_t previous, size_t tileBytes) {
  std::lock_guard lock(budgetMutex);
  auto usage = rasterWorkingSetLocked();
  assert(previous <= usage.cachedTileBytes && tileBytes <= usage.stagedTileBytes);
  // Only this tile can fund growth. Its charge remains visible to other callers.
  usage.stagedTileBytes -= tileBytes;
#ifdef __ANDROID__
  if (usage.inFlightTileBytes && usage.availableBytes() < tileBytes) {
    collectHardwareBufferWatches();
    usage.inFlightTileBytes = inFlightHardwareBufferBytes();
  }
#endif
  return previous + std::min(tileBytes, usage.availableBytes());
}

void finishStagedTileCacheAdmission(size_t previous, size_t next, size_t tileBytes) {
  {
    std::lock_guard lock(budgetMutex);
    assert(previous <= cachedTileBytes && tileBytes <= stagedTileBytes);
    assert(next <= previous || next - previous <= tileBytes);
    cachedTileBytes = cachedTileBytes - previous + next;
    stagedTileBytes -= tileBytes;
  }
  if (next < previous || next - previous < tileBytes)
    detail::notifyBlurWaiters();
}

void changeStagedTileBytes(int64_t delta) {
  {
    std::lock_guard lock(budgetMutex);
    assert(delta >= 0 || static_cast<uint64_t>(-delta) <= stagedTileBytes);
    stagedTileBytes += delta;
  }
  if (delta < 0)
    detail::notifyBlurWaiters();
}

bool tryReserveRasterBytes(size_t bytes) {
  std::lock_guard lock(budgetMutex);
#ifdef __ANDROID__
  if (inFlightHardwareBufferBytes() && bytes > rasterWorkingSetLocked().availableBytes()) {
    collectHardwareBufferWatches();
  }
#endif
  if (!bytes || bytes > rasterWorkingSetLocked().availableBytes())
    return false;
  platformRasterBytes += bytes;
  return true;
}

void retainCPURasterBytes(size_t bytes, CPURasterUse use) {
  std::lock_guard lock(budgetMutex);
  auto &counter = use == CPURasterUse::Frame ? cpuRasterBytes : imageConversionBytes;
  counter += bytes;
}

void releaseCPURasterBytes(size_t bytes, CPURasterUse use) {
  {
    std::lock_guard lock(budgetMutex);
    auto &counter = use == CPURasterUse::Frame ? cpuRasterBytes : imageConversionBytes;
    assert(bytes <= counter);
    counter -= bytes;
  }
  detail::notifyBlurWaiters();
}

void replaceCachedMetalTargetBytes(size_t previous, size_t next) {
  std::lock_guard lock(budgetMutex);
  assert(previous <= cachedMetalTargetBytes);
  cachedMetalTargetBytes -= previous;
  assert(next <= platformRasterBytes - cachedMetalTargetBytes);
  cachedMetalTargetBytes += next;
}

void submitMetalBytes(size_t bytes, MetalWork work) {
  std::lock_guard lock(budgetMutex);
  assert(bytes <= platformRasterBytes - cachedMetalTargetBytes);
  platformRasterBytes -= bytes;
  auto& pending = work == MetalWork::Target ? inFlightMetalTargetBytes : inFlightMetalDrawableBytes;
  pending += bytes;
}

void releaseMetalBytes(size_t bytes, MetalWork work) {
  {
    std::lock_guard lock(budgetMutex);
    auto& pending = work == MetalWork::Target ? inFlightMetalTargetBytes : inFlightMetalDrawableBytes;
    assert(bytes <= pending);
    pending -= bytes;
  }
  detail::notifyBlurWaiters();
}

void reuseMetalTargetBytes(size_t bytes) {
  std::lock_guard lock(budgetMutex);
  assert(bytes <= inFlightMetalTargetBytes);
  inFlightMetalTargetBytes -= bytes;
  platformRasterBytes += bytes;
}

void releaseRasterBytes(size_t bytes) {
  {
    std::lock_guard lock(budgetMutex);
    assert(bytes <= platformRasterBytes - cachedMetalTargetBytes);
    platformRasterBytes -= bytes;
  }
  detail::notifyBlurWaiters();
}

} // namespace facebook::react::skia
#endif
