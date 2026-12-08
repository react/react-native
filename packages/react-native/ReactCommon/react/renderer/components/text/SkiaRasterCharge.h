/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace facebook::react::skia::detail {

struct ImageBlurWorkspace;

// Observe the revision before testing admission so that a concurrent release cannot be missed.
extern std::atomic<uint64_t> blurRevision;
void notifyBlurWaiters() noexcept;
bool tryReserveBlurWorkspace(
    int width, int height, uint32_t radius, bool onlyJob, ImageBlurWorkspace& layout);
void releaseBlurWorkspace(size_t bytes);
void transferBlurWorkspaceToPixels(size_t reserved, std::atomic<uint64_t>& pixels, size_t bytes);

// Reconcile the owned context after submission, trimming, or destruction.
void updateGaneshCacheBytes(size_t previous, size_t next);

// Final owners can release records or pixels outside a surface transaction.
void releaseRasterCharge(std::atomic<uint64_t>& counter, uint64_t bytes) noexcept;

} // namespace facebook::react::skia::detail
