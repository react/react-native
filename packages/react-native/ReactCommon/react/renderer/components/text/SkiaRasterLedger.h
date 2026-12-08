/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include "SkiaRasterBudget.h"

namespace facebook::react::skia {

// Live CPU pixel payloads owned by this renderer across all surfaces.
ImagePixelUsage imagePixelUsage();
// SkPicture estimates for records retained by scene nodes or active replays.
// Referenced image payloads are accounted separately.
uint64_t retainedRenderRecordBytes();
RasterWorkingSet rasterWorkingSet();
// Process-wide headroom after retained pixels, pictures, active CPU blur
// workspaces and platform raster reservations. Recheck on actual allocation.
size_t availableRasterBytes();
bool tryReserveRasterBytes(size_t bytes);
void releaseRasterBytes(size_t bytes);
enum class MetalWork { Target, Drawable };
void submitMetalBytes(size_t bytes, MetalWork work);
void releaseMetalBytes(size_t bytes, MetalWork work);
void reuseMetalTargetBytes(size_t bytes);
// Reclassify an existing reservation when the completed target enters or leaves the cache.
void replaceCachedMetalTargetBytes(size_t previous, size_t next);
// Both required allocations count even when the soft target is exhausted.
enum class CPURasterUse { Frame, ImageConversion };
void retainCPURasterBytes(size_t bytes, CPURasterUse use);
void releaseCPURasterBytes(size_t bytes, CPURasterUse use);
// Resize one tile cache lease and return the granted bytes, retaining its existing share on growth.
size_t resizeCachedTileBytes(size_t previous, size_t wanted);
// Android hands an already charged GPU tile to staging, then optionally to a host cache.
void stageReservedGpuTile(size_t bytes);
// A prepared frame still owns an evicted tile until its final emission.
void restageCachedTile(size_t bytes);
size_t stagedTileCacheLimit(size_t previous, size_t tileBytes);
void finishStagedTileCacheAdmission(size_t previous, size_t next, size_t tileBytes);
// Uncached tiles required to emit a prepared frame may exceed the soft budget.
void changeStagedTileBytes(int64_t delta);

} // namespace facebook::react::skia
