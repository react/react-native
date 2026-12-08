/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <android/hardware_buffer.h>
#include <cstddef>
#include <cstdint>

namespace facebook::react::skia {

constexpr size_t maxBitmapWatchBatch = 32;
struct BitmapWatchTarget {
  uint64_t token;
  const void *pixels;
  size_t bytes;
};
uint64_t openBitmapWatch();
uint32_t enrollBitmapWatches(const BitmapWatchTarget *targets, size_t count);
void discardBitmapWatch(uint64_t token);

// Each buffer receives one consecutive positive token. Zero declines the batch.
uint64_t prepareHardwareBufferWatches(
    AHardwareBuffer* const* buffers,
    size_t count);
// The Java owner hands off its tile exactly once while it still holds the
// bitmap.
void retireStagedHardwareTile(uint64_t token, int surface, size_t bytes);
void retainInFlightHardwareBuffer(uint64_t token, int surface, size_t bytes);
void setHardwareBufferCacheOwner(
    uint64_t token,
    const void* owner,
    int surface,
    size_t bytes);
void retireHardwareBufferCache(const void* owner);
void releaseHardwareTileCache(const void* owner, size_t bytes);
// A failed inspection preserves all outstanding charges.
void collectHardwareBufferWatches();
uint64_t inFlightHardwareBufferBytes();
uint64_t surfaceInFlightHardwareBufferBytes(int surface);

} // namespace facebook::react::skia
