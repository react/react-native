/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include "include/core/SkImage.h"
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <utility>

namespace facebook::react::skia {
inline constexpr unsigned maxImageComputations = 2;
inline constexpr unsigned maxImagePreparations = maxImageComputations + 2;

struct ImageBlurCache;
struct DecodedImage {
  sk_sp<SkImage> pixels;
  float scale{1};
  // Nodes and active draws own the derived pixels. Sharing the decoded
  // handle alone must not keep unused blur results alive.
  mutable std::mutex blurMutex;
  mutable std::unordered_map<uint32_t, std::weak_ptr<ImageBlurCache>> blurs;
  DecodedImage(sk_sp<SkImage> image, float imageScale)
      : pixels(std::move(image)), scale(imageScale) {}
};

struct ImageBlurCache {
  const std::shared_ptr<const DecodedImage> source;
  const uint32_t radius;
  sk_sp<SkImage> pixels;
  std::atomic<bool> ready{false};

  ImageBlurCache(std::shared_ptr<const DecodedImage> image, uint32_t value)
      : source(std::move(image)), radius(value) {}
  bool prepare(
      const std::function<bool()>& registered,
      const std::function<bool()>& current,
      const std::function<bool()>& cancelled,
      const std::function<void()>& observer);

 private:
  bool preparing{};
};

std::shared_ptr<ImageBlurCache> acquireBlur(
    const std::shared_ptr<const DecodedImage>& source,
    uint32_t radius);
} // namespace facebook::react::skia
