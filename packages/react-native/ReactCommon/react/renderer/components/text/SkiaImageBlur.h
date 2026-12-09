/*
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include "SkiaRasterBudget.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <vector>

namespace facebook::react::skia::detail {

inline constexpr size_t imageBlurBudget = RasterWorkingSet::budgetBytes;

struct ImageBlurWorkspace {
  size_t channelsPerPass;
  size_t reservation;
  int bandRows; // Zero for a full-height scratch plane.
};

inline ImageBlurWorkspace imageBlurWorkspace(
    int width, int height, uint32_t radius, size_t available = imageBlurBudget)
{
  // One RGBA result, one scratch plane and one row of 64-bit column sums
  // for the channels processed together. Divide first to avoid overflow.
  const auto bytesPerColumn = [height](size_t channels) -> uint64_t {
    return (4 + channels) * static_cast<uint64_t>(height) + channels * sizeof(uint64_t);
  };
  const uint64_t columns = static_cast<uint64_t>(width);
  if (columns <= available / bytesPerColumn(4))
    return {4, static_cast<size_t>(columns * bytesPerColumn(4)), 0};
  if (columns <= available / bytesPerColumn(1))
    return {1, static_cast<size_t>(columns * bytesPerColumn(1)), 0};
  // Both platform kernels have two vertical passes. A band needs two radii
  // of input on either side to produce the same clamped and rounded pixels.
  const int overlap = 4 * static_cast<int>(radius);
  const int rows = std::max(64, overlap);
  const int expanded = std::min(height, rows + overlap);
  const uint64_t bandScratch = 8 * static_cast<uint64_t>(expanded) + 4 * sizeof(uint64_t);
  // An oversized job runs alone, but its reservation still includes the full workspace.
  const auto charge = [columns](uint64_t perColumn) -> size_t {
    constexpr auto maxBytes = std::numeric_limits<size_t>::max();
    return columns > maxBytes / perColumn ? maxBytes
                                          : static_cast<size_t>(columns * perColumn);
  };
  if (bandScratch >= static_cast<uint64_t>(height) + sizeof(uint64_t))
    return {1, charge(bytesPerColumn(1)), 0};
  return {4, charge(4 * static_cast<uint64_t>(height) + bandScratch), rows};
}

// A clamped box pass over premultiplied RGBA bytes. Quantize only at the end
// of this pass: Android calls H and V separately; iOS uses a full 2D pass.
// The buffers are distinct. A one-channel pass can read or write one lane
// of interleaved RGBA by using a four-byte pixel step and an offset pointer.
template <size_t channels = 4, size_t sourceStep = channels, size_t outputStep = channels>
inline bool imageBoxBlurPass(
    const uint8_t *source,
    size_t sourceStride,
    uint8_t *output,
    int width,
    int height,
    uint32_t radius,
    bool horizontal,
    bool vertical,
    const std::function<bool()> &cancelled = {})
{
  static_assert(channels == 1 || (channels == 4 && sourceStep == 4 && outputStep == 4));
  constexpr size_t inputSpacing = sourceStep / channels;
  constexpr size_t outputSpacing = outputStep / channels;
  const size_t stride = static_cast<size_t>(width) * channels;
  const uint64_t diameter = 2 * static_cast<uint64_t>(radius) + 1;
  const uint64_t divisor = (horizontal ? diameter : 1) * (vertical ? diameter : 1);
  std::vector<uint64_t> columns(stride);
  const int reachX = std::min<uint32_t>(radius, width - 1);
  const int reachY = std::min<uint32_t>(radius, height - 1);
  if (vertical) {
    for (size_t i = 0; i < stride; ++i) {
      columns[i] = static_cast<uint64_t>(source[i * inputSpacing]) * (radius + 1) +
          static_cast<uint64_t>(source[(height - 1) * sourceStride + i * inputSpacing]) * (radius - reachY);
    }
    for (int y = 1; y <= reachY; ++y) {
      if ((y - 1) % 32 == 0 && cancelled && cancelled())
        return false;
      for (size_t i = 0; i < stride; ++i)
        columns[i] += source[y * sourceStride + i * inputSpacing];
    }
  }
  for (int y = 0; y < height; ++y) {
    if (y % 32 == 0 && cancelled && cancelled())
      return false;
    if (!vertical) {
      for (size_t i = 0; i < stride; ++i)
        columns[i] = source[y * sourceStride + i * inputSpacing];
    }
    std::array<uint64_t, channels> window{};
    if (horizontal) {
      for (size_t c = 0; c < channels; ++c) {
        window[c] = columns[c] * (radius + 1);
        for (int x = 1; x <= reachX; ++x)
          window[c] += columns[static_cast<size_t>(x) * channels + c];
        window[c] += columns[stride - channels + c] * (radius - reachX);
      }
    }
    for (int x = 0; x < width; ++x) {
      const size_t index = static_cast<size_t>(x) * channels;
      for (size_t c = 0; c < channels; ++c) {
        const uint64_t sum = horizontal ? window[c] : columns[index + c];
        output[(y * stride + index + c) * outputSpacing] = static_cast<uint8_t>((sum + divisor / 2) / divisor);
      }
      if (horizontal && x + 1 < width) {
        const auto entering =
            static_cast<size_t>(std::min<int64_t>(width - 1, static_cast<int64_t>(x) + radius + 1)) * channels;
        const auto leaving = static_cast<size_t>(std::max<int64_t>(0, static_cast<int64_t>(x) - radius)) * channels;
        for (size_t c = 0; c < channels; ++c) {
          window[c] += columns[entering + c];
          window[c] -= columns[leaving + c];
        }
      }
    }
    if (vertical && y + 1 < height) {
      const auto entering =
          static_cast<size_t>(std::min<int64_t>(height - 1, static_cast<int64_t>(y) + radius + 1)) * sourceStride;
      const auto leaving = static_cast<size_t>(std::max<int64_t>(0, static_cast<int64_t>(y) - radius)) * sourceStride;
      for (size_t i = 0; i < stride; ++i) {
        columns[i] += source[entering + i * inputSpacing];
        columns[i] -= source[leaving + i * inputSpacing];
      }
    }
  }
  return true;
}

template <size_t channels>
bool blurChannels(
    const uint8_t* sourceBytes, size_t sourceStride, uint8_t* output, uint8_t* scratch, int width,
    int height, uint32_t radius, bool separateAxes, const std::function<bool()>& cancelled) {
  const size_t scratchStride = static_cast<size_t>(width) * channels;
  const int iterations = separateAxes ? 2 : 1;
  for (size_t lane = 0; lane < 4; lane += channels) {
    const uint8_t* input = sourceBytes + lane;
    size_t inputStride = sourceStride;
    for (int iteration = 0; iteration < iterations; ++iteration) {
      if (!imageBoxBlurPass<channels, 4, channels>(
              input,
              inputStride,
              scratch,
              width,
              height,
              radius,
              true,
              !separateAxes,
              cancelled) ||
          !imageBoxBlurPass<channels, channels, 4>(
              scratch,
              scratchStride,
              output + lane,
              width,
              height,
              radius,
              !separateAxes,
              true,
              cancelled))
        return false;
      input = output + lane;
      inputStride = static_cast<size_t>(width) * 4;
    }
  }
  return true;
}

inline bool blurImageBands(
    const uint8_t* source, size_t sourceStride, uint8_t* output, int width, int height,
    uint32_t radius, int bandRows, bool separateAxes, const std::function<bool()>& cancelled) {
  const int halo = 2 * static_cast<int>(radius);
  const size_t stride = static_cast<size_t>(width) * 4;
  const size_t bandBytes = stride * std::min(height, bandRows + 2 * halo);
  std::vector<uint8_t> filtered(bandBytes), scratch(bandBytes);
  for (int begin = 0; begin < height;) {
    const int count = std::min(bandRows, height - begin);
    const int end = begin + count;
    const int top = std::max(0, begin - halo);
    const int bottom = end + std::min(halo, height - end);
    if (!blurChannels<4>(source + top * sourceStride, sourceStride, filtered.data(), scratch.data(), width,
                         bottom - top, radius, separateAxes, cancelled))
      return false;
    std::memcpy(output + begin * stride, filtered.data() + (begin - top) * stride, count * stride);
    begin = end;
  }
  return true;
}

inline bool blurImagePixels(
    const uint8_t* source, size_t sourceStride, uint8_t* output, int width, int height,
    uint32_t radius, bool separateAxes, const ImageBlurWorkspace& layout, const std::function<bool()>& cancelled) {
  if (layout.bandRows)
    return blurImageBands(source, sourceStride, output, width, height, radius,
                          layout.bandRows, separateAxes, cancelled);
  std::vector<uint8_t> scratch(static_cast<size_t>(width) * height * layout.channelsPerPass);
  return layout.channelsPerPass == 4
      ? blurChannels<4>(source, sourceStride, output, scratch.data(), width, height, radius, separateAxes, cancelled)
      : blurChannels<1>(source, sourceStride, output, scratch.data(), width, height, radius, separateAxes, cancelled);
}

} // namespace facebook::react::skia::detail
