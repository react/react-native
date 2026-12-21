/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <cmath>
#include <limits>

#include <yoga/algorithm/Cache.h>
#include <yoga/algorithm/PixelGrid.h>
#include <yoga/numeric/Comparison.h>

namespace facebook::yoga {

static bool isCompatibleSize(
    const SizingMode sizeMode,
    const float availableSize,
    const SizingMode lastSizeMode,
    const float lastAvailableSize,
    const float lastComputedSize,
    const float margin,
    const float pointScaleFactor) {
  if (sizeMode == lastSizeMode) {
    // Keep rounding for extreme constraints whose rounded values could overflow
    if (availableSize == lastAvailableSize &&
        std::abs(availableSize) < std::numeric_limits<float>::max() / 4) {
      return true;
    }
    const float effectiveSize = pointScaleFactor == 0
        ? availableSize
        : roundValueToPixelGrid(availableSize, pointScaleFactor, false, false);
    const float effectiveLastSize = pointScaleFactor == 0
        ? lastAvailableSize
        : roundValueToPixelGrid(
              lastAvailableSize, pointScaleFactor, false, false);
    if (yoga::inexactEquals(effectiveSize, effectiveLastSize)) {
      return true;
    }
  }

  const float size = availableSize - margin;
  if (sizeMode == SizingMode::StretchFit) {
    return yoga::inexactEquals(size, lastComputedSize);
  }

  // Order the two outer constraints before checking whether the previous
  // measurement still fits inside the new margin-free size
  return sizeMode == SizingMode::FitContent &&
      (lastSizeMode == SizingMode::MaxContent ||
       (lastSizeMode == SizingMode::FitContent &&
        lastAvailableSize > availableSize && yoga::isDefined(size))) &&
      (lastComputedSize <= size || yoga::inexactEquals(size, lastComputedSize));
}

bool canUseCachedMeasurement(
    const SizingMode widthMode,
    const float availableWidth,
    const SizingMode heightMode,
    const float availableHeight,
    const SizingMode lastWidthMode,
    const float lastAvailableWidth,
    const SizingMode lastHeightMode,
    const float lastAvailableHeight,
    const float lastComputedWidth,
    const float lastComputedHeight,
    const float marginRow,
    const float marginColumn,
    const yoga::Config* const config) {
  if (lastComputedHeight < 0 || lastComputedWidth < 0) {
    return false;
  }

  const float pointScaleFactor = config->getPointScaleFactor();

  return isCompatibleSize(
             widthMode,
             availableWidth,
             lastWidthMode,
             lastAvailableWidth,
             lastComputedWidth,
             marginRow,
             pointScaleFactor) &&
      isCompatibleSize(
             heightMode,
             availableHeight,
             lastHeightMode,
             lastAvailableHeight,
             lastComputedHeight,
             marginColumn,
             pointScaleFactor);
}

} // namespace facebook::yoga
