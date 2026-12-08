/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#if defined(__ANDROID__) || defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
#include "SkiaRasterCharge.h"
#include "SkiaImagePixels.h"
#include "SkiaImageBlur.h"

// Match the release ABI of the Skia archives in every configuration.
#define SK_RELEASE 1
#include "include/core/SkData.h"
#include "include/core/SkImage.h"
#include "include/core/SkPixmap.h"
#include "platform/skia/SkiaImageResource.h"
#include <folly/ScopeGuard.h>
#include <folly/container/small_vector.h>
#include <cmath>
#include <atomic>
#ifdef __ANDROID__
#include "platform/skia/android/SkiaHardwareBufferWatch.h"
#include <chrono>
#include <thread>
#endif
#include <new>
#include <utility>

namespace facebook::react::skia {
namespace {
std::atomic<uint64_t> decodedBytes{0};
std::atomic<uint64_t> derivedBytes{0};

// A recorded picture can retain these pixels beyond the decoded handle or blur
// job.
template <std::atomic<uint64_t>& bytes>
sk_sp<SkData> wrapChargedPixels(sk_sp<SkData> pixels) {
  if (!pixels)
    return nullptr;
  const size_t size = pixels->size();
  auto storage = SkData::MakeWithProc(
      pixels->data(),
      size,
      [](const void*, void* owner) {
        sk_sp<SkData> data(static_cast<SkData*>(owner));
        const auto released = data->size();
        data.reset();
        detail::releaseRasterCharge(bytes, released);
      },
      pixels.get());
  if (storage)
    (void)pixels.release();
  return storage;
}
} // namespace

ImagePixelUsage imagePixelUsage() {
  return {
      decodedBytes.load(std::memory_order_relaxed),
      derivedBytes.load(std::memory_order_relaxed)};
}

namespace detail {
static sk_sp<SkImage> copyDecodedPixels(const void* pixels, int width, int height, size_t stride, ImagePixelFormat format) {
  auto info = SkImageInfo::Make(
      width, height, kRGBA_8888_SkColorType, kPremul_SkAlphaType);
  const auto source = format == ImagePixelFormat::RGB565
      ? SkImageInfo::Make(width, height, kRGB_565_SkColorType, kOpaque_SkAlphaType)
      : info;
  if (pixels && width > 0 && height > 0 && width < (1 << 29) &&
      height < (1 << 29) && source.validRowBytes(stride) &&
      !SkImageInfo::ByteSizeOverflowed(source.computeByteSize(stride)) &&
      !SkImageInfo::ByteSizeOverflowed(info.computeMinByteSize())) {
    const size_t bytes = info.computeMinByteSize();
    decodedBytes.fetch_add(bytes, std::memory_order_relaxed);
    auto rollback = folly::makeGuard([&] { releaseRasterCharge(decodedBytes, bytes); });
    auto data = wrapChargedPixels<decodedBytes>(SkData::MakeUninitialized(bytes));
    if (!data)
      return nullptr;
    rollback.dismiss();
    if (SkPixmap(source, pixels, stride)
            .readPixels(info, data->writable_data(), info.minRowBytes())) {
      return SkImages::RasterFromData(info, std::move(data), info.minRowBytes());
    }
  }
  return nullptr;
}

std::shared_ptr<const DecodedImage> decodePixels(
    const void* source, int width, int height, size_t stride, float scale, ImagePixelFormat format) {
  auto pixels = copyDecodedPixels(source, width, height, stride, format);
  return pixels
      ? std::make_shared<DecodedImage>(
            std::move(pixels), std::isfinite(scale) && scale > 0 ? scale : 1.f)
      : nullptr;
}

static sk_sp<SkImage> makeBlurredPixels(
    const sk_sp<SkImage>& source,
    uint32_t radius,
    ImageBlurWorkspace& workspace,
    const std::function<bool()>& cancelled) {
  if (cancelled())
    return nullptr;
  SkPixmap pixels;
  if (!source->peekPixels(&pixels) || pixels.colorType() != kRGBA_8888_SkColorType)
    return source;
  try {
    auto data = SkData::MakeUninitialized(pixels.info().computeMinByteSize());
    if (!data)
      return source;
#ifdef __ANDROID__
    constexpr bool separateAxes = true;
#else
    // RN returns the output of its second full 2D pass.
    constexpr bool separateAxes = false;
#endif
    if (!blurImagePixels(
            static_cast<const uint8_t*>(pixels.addr()),
            pixels.rowBytes(),
            static_cast<uint8_t*>(data->writable_data()),
            pixels.width(),
            pixels.height(),
            radius,
            separateAxes,
            workspace,
            cancelled))
      return nullptr;
    auto storage = wrapChargedPixels<derivedBytes>(std::move(data));
    if (storage) {
      transferBlurWorkspaceToPixels(std::exchange(workspace.reservation, 0), derivedBytes, storage->size());
      if (auto image = SkImages::RasterFromData(pixels.info(), std::move(storage), pixels.info().minRowBytes()))
        return image;
    }
  } catch (const std::bad_alloc&) {
    // Keep the decoded image if the scratch allocation fails.
  }
  return source;
}
} // namespace detail

std::shared_ptr<ImageBlurCache> acquireBlur(
    const std::shared_ptr<const DecodedImage>& source,
    uint32_t radius) {
  std::lock_guard lock(source->blurMutex);
  auto& blurs = source->blurs;
  const auto it = blurs.find(radius);
  if (it != blurs.end()) {
    if (auto job = it->second.lock())
      return job;
  }
  std::erase_if(blurs, [](const auto& entry) { return entry.second.expired(); });
  auto job = std::make_shared<ImageBlurCache>(source, radius);
  blurs[radius] = job;
  return job;
}

bool ImageBlurCache::prepare(
    const std::function<bool()>& registered,
    const std::function<bool()>& current,
    const std::function<bool()>& cancelled,
    const std::function<void()>& observer) {
  // Recheck registration after every release or change of scene ownership.
  // A retired caller can leave either queue while another draw still owns
  // the shared job or its workspace.
  static folly::small_vector<ImageBlurCache*, maxImagePreparations> waiting;
  static unsigned computing = 0;
  static std::mutex computationMutex;
  detail::ImageBlurWorkspace layout{};
  {
    std::unique_lock lock(computationMutex);
    // A pixel or recording can die without taking the computation lock. Observe
    // the revision before checking room so that such a release cannot be lost.
#ifdef __ANDROID__
    bool waitingForHardware = false;
#endif
    auto waitFor = [&](auto predicate) {
      for (;;) {
        const auto revision = detail::blurRevision.load(std::memory_order_acquire);
        if (predicate())
          return;
        lock.unlock();
#ifdef __ANDROID__
        if (waitingForHardware) {
          // Hardware consumers can release the last handle without another frame.
          std::this_thread::sleep_for(std::chrono::milliseconds(8));
          collectHardwareBufferWatches();
        } else
#endif
        {
          detail::blurRevision.wait(revision, std::memory_order_acquire);
        }
        lock.lock();
      }
    };
    waitFor([&] { return !preparing || !registered(); });
    if (!registered())
      return false;
    if (ready.load(std::memory_order_acquire))
      return true;

    // One waiter per shared job competes for bytes. Preserve FIFO ordering
    // while allowing a retired job to withdraw from any position.
    waiting.push_back(this);
    preparing = true;
    bool ownsWorkspace = false;
    waitFor([&] {
      if (!registered())
        return true;
#ifdef __ANDROID__
      waitingForHardware = false;
#endif
      if (waiting.front() != this || computing == maxImageComputations)
        return false;
      ownsWorkspace = detail::tryReserveBlurWorkspace(
          source->pixels->width(), source->pixels->height(), radius, computing == 0, layout);
#ifdef __ANDROID__
      waitingForHardware = !ownsWorkspace && inFlightHardwareBufferBytes() != 0;
#endif
      return ownsWorkspace;
    });
    waiting.erase(std::find(waiting.begin(), waiting.end(), this));
    // Retirement can follow a successful reservation. Release those bytes
    // through the computation guard even when the scene is already gone.
    if (!ownsWorkspace) {
      preparing = false;
      lock.unlock();
      detail::notifyBlurWaiters();
      return false;
    }
    ++computing;
  }
  detail::notifyBlurWaiters();
  auto release = folly::makeGuard([this, &layout] {
    {
      std::lock_guard lock(computationMutex);
      detail::releaseBlurWorkspace(layout.reservation);
      --computing;
      preparing = false;
    }
    detail::notifyBlurWaiters();
  });
  if (!current())
    return false;
  if (observer)
    observer();
  pixels = detail::makeBlurredPixels(source->pixels, radius, layout, cancelled);
  if (!pixels)
    return false;
  ready.store(true, std::memory_order_release);
  return true;
}
} // namespace facebook::react::skia
#endif
