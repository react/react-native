/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>

namespace facebook::react::skia {

struct ImagePixelUsage {
  uint64_t decodedBytes;
  uint64_t derivedBytes;
};
// Process-wide working set used for raster admission. Image and record
// owners update their counters independently of platform reservations.
struct RasterWorkingSet {
  static constexpr size_t budgetBytes = 64 * 1024 * 1024;

  ImagePixelUsage images;
  uint64_t recordBytes;
  uint64_t blurWorkspaceBytes;
  uint64_t cpuRasterBytes;
  // Active platform reservations, excluding cached targets and resources in flight.
  uint64_t platformReservationBytes;
  uint64_t cachedMetalTargetBytes;
  uint64_t stagedTileBytes;
  uint64_t cachedTileBytes;
  uint64_t ganeshCacheBytes;
  uint64_t inFlightTileBytes{};
  uint64_t inFlightMetalDrawableBytes{};
  uint64_t imageConversionBytes{};
  uint64_t inFlightMetalTargetBytes{};

  size_t availableBytes() const {
    // Required fallback resources can exceed the soft limit.
    size_t room = capacityBytes;
    for (uint64_t bytes : {images.decodedBytes, images.derivedBytes, recordBytes,
                           blurWorkspaceBytes, cpuRasterBytes, platformReservationBytes,
                           cachedMetalTargetBytes, stagedTileBytes, cachedTileBytes, ganeshCacheBytes, inFlightTileBytes,
                           inFlightMetalDrawableBytes, imageConversionBytes, inFlightMetalTargetBytes}) {
      if (bytes >= room)
        return 0;
      room -= static_cast<size_t>(bytes);
    }
    return room;
  }

 private:
  // Defined by the selected backend. The native fallback admits no raster work.
  static const size_t capacityBytes;
};

} // namespace facebook::react::skia
