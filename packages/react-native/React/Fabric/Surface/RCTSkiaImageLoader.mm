/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTSkiaImageLoader.h"

#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#include <folly/ScopeGuard.h>
#include <cmath>
#include <memory>
#include <mutex>
#include <vector>
#include <react/renderer/components/image/ImageShadowNode.h>
#include <react/renderer/imagemanager/ImageResponseObserver.h>
#include <react/utils/ManagedObjectWrapper.h>

namespace {
struct ImageVariant {
  UITraitCollection *traits;
  std::weak_ptr<const facebook::react::skia::DecodedImage> pixels;
};
} // namespace

@interface RCTSkiaDecodedImageEntry : NSObject {
 @public
  std::vector<ImageVariant> variants;
}
@end

@implementation RCTSkiaDecodedImageEntry
@end

namespace facebook::react::skia {
namespace {
DecodedImageHandle convertImage(UIImage *image)
{
  const CGSize size = image.size;
  const CGFloat scale = image.scale;
  const auto width = std::round(size.width * scale);
  const auto height = std::round(size.height * scale);
  // Match the dimensions accepted by the decoded RGBA destination.
  if (!(width > 0 && width < (1 << 29) && height > 0 && height < (1 << 29))) {
    return nullptr;
  }
  const size_t w = static_cast<size_t>(width);
  const size_t h = static_cast<size_t>(height);
  const size_t rowBytes = w * 4;
  const size_t bytes = rowBytes * h; // Both dimensions are below 2^29 on arm64.
  CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  auto charge = std::make_unique<size_t>(0);
  retainCPURasterBytes(bytes, CPURasterUse::ImageConversion);
  CGContextRef context = CGBitmapContextCreateWithData(
      nullptr,
      w,
      h,
      8,
      rowBytes,
      space,
      kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big,
      [](void *info, void *) {
        auto *bytes = static_cast<size_t *>(info);
        // Ownership transfers only after Core Graphics creates the context.
        if (*bytes) {
          releaseCPURasterBytes(*bytes, CPURasterUse::ImageConversion);
          delete bytes;
        }
      },
      charge.get());
  CGColorSpaceRelease(space);
  if (!context) {
    releaseCPURasterBytes(bytes, CPURasterUse::ImageConversion);
    return nullptr;
  }
  auto releaseContext = folly::makeGuard([context] { CGContextRelease(context); });
  *charge = bytes;
  // A UIImage subclass can retain the current context from drawInRect:.
  charge.release();
  CGContextTranslateCTM(context, 0, h);
  CGContextScaleCTM(context, 1, -1);
  UIGraphicsPushContext(context);
  @try {
    [image drawInRect:CGRectMake(0, 0, w, h)];
  } @finally {
    UIGraphicsPopContext();
  }
  return decodeImage(CGBitmapContextGetData(context), w, h, rowBytes, scale);
}

DecodedImageHandle pixelsForImage(UIImage *image)
{
  // Subclasses, symbols and animated images can draw different content on each call.
  if (object_getClass(image) != UIImage.class || !image.CGImage || image.isSymbolImage || image.images) {
    return convertImage(image);
  }
  static char key;
  static std::mutex entriesMutex;
  RCTSkiaDecodedImageEntry *entry;
  {
    std::lock_guard lock(entriesMutex);
    entry = objc_getAssociatedObject(image, &key);
    if (!entry) {
      entry = [RCTSkiaDecodedImageEntry new];
      objc_setAssociatedObject(image, &key, entry, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
  }
  // Serialize conversion only for this image. Publish to Fabric after unlocking.
  @synchronized(entry) {
    UITraitCollection *traits = UITraitCollection.currentTraitCollection;
    std::erase_if(entry->variants, [](const auto &variant) { return variant.pixels.expired(); });
    for (const auto &variant : entry->variants) {
      if ([variant.traits isEqual:traits]) {
        if (auto pixels = variant.pixels.lock()) {
          return pixels;
        }
      }
    }
    auto pixels = convertImage(image);
    if (pixels) {
      entry->variants.push_back({traits, pixels});
    }
    return pixels;
  }
}

class ImageObserver final : public ImageResponseObserver {
 public:
  ImageObserver(SurfaceId surface, Tag tag, uint64_t request) : surface_(surface), tag_(tag), request_(request) {}
  void didReceiveProgress(float, int64_t, int64_t) const override {}
  void didReceiveFailure(const ImageLoadError &) const override
  {
    completeImage(surface_, tag_, request_, nullptr, 0, 0, 0);
  }
  void didReceiveImage(const ImageResponse &response) const override
  {
    // The request may have retired while the image loader was decoding.
    if (tryReuseImage(surface_, tag_, request_, nullptr, {})) {
      return;
    }
    UIImage *image = (UIImage *)unwrapManagedObject(response.getImage());
    auto pixels = pixelsForImage(image);
    if (!tryReuseImage(surface_, tag_, request_, pixels, {})) {
      completeImage(surface_, tag_, request_, nullptr, 0, 0, 0);
    }
  }

 private:
  SurfaceId surface_;
  Tag tag_;
  uint64_t request_;
};
} // namespace

CancelImage loadPlatformImage(const ShadowView &view, uint64_t request)
{
  auto state = std::static_pointer_cast<const ImageShadowNode::ConcreteState>(view.state);
  auto observer = std::make_shared<ImageObserver>(view.surfaceId, view.tag, request);
  auto coordinator = state->getData().getImageRequest().getSharedObserverCoordinator();
  coordinator->addObserver(observer);
  return [coordinator, observer] { coordinator->removeObserver(observer); };
}
} // namespace facebook::react::skia
