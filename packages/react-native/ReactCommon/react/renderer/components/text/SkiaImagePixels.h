/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <cstddef>
#include <memory>

namespace facebook::react::skia {
enum class ImagePixelFormat { PremultipliedRGBA, RGB565 };
struct DecodedImage;

namespace detail {
std::shared_ptr<const DecodedImage> decodePixels(
    const void* pixels, int width, int height, size_t stride, float scale, ImagePixelFormat format);
} // namespace detail
} // namespace facebook::react::skia
