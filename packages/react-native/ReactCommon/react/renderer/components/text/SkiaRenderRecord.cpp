/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#if defined(__ANDROID__) || \
    defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
#include "SkiaRasterCharge.h"
#include "SkiaRenderRecord.h"

#define SK_RELEASE 1
#include <atomic>
#include "include/core/SkBBHFactory.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkDrawable.h"
#include "include/core/SkPicture.h"
#include "include/core/SkPictureRecorder.h"

namespace facebook::react::skia {
namespace {
std::atomic<uint64_t> recordBytes{0};

// The picture owns its index even when a snapshot outlives its CanvasState.
// Keep the original replay order without building a spatial tree.
class PictureIndex final : public SkBBoxHierarchy {
 public:
  void account(const SkPicture& picture) {
    bytes_ = picture.approximateBytesUsed();
    recordBytes.fetch_add(bytes_, std::memory_order_relaxed);
  }

  ~PictureIndex() override {
    detail::releaseRasterCharge(recordBytes, bytes_);
  }

  void insert(const SkRect[], int count) override {
    count_ = count;
  }

  void search(const SkRect&, std::vector<int>* results) const override {
    for (int i = 0; i < count_; ++i)
      results->push_back(i);
  }

  size_t bytesUsed() const override {
    return sizeof(*this);
  }

 private:
  size_t bytes_{};
  int count_{};
};

// A recorded layer retains this drawable by reference. Its estimate therefore
// excludes the source picture already charged to PictureIndex.
class CanvasPicture final : public SkDrawable {
 public:
  explicit CanvasPicture(sk_sp<SkPicture> picture)
      : picture_(std::move(picture)) {
    recordBytes.fetch_add(sizeof(*this), std::memory_order_relaxed);
  }

  ~CanvasPicture() override {
    detail::releaseRasterCharge(recordBytes, sizeof(*this));
  }

 private:
  SkRect onGetBounds() override { return picture_->cullRect(); }
  void onDraw(SkCanvas* canvas) override { canvas->drawPicture(picture_); }
  sk_sp<SkPicture> onMakePictureSnapshot() override { return picture_; }

  sk_sp<SkPicture> picture_;
};

} // namespace

uint64_t retainedRenderRecordBytes() {
  return recordBytes.load(std::memory_order_relaxed);
}

detail::RenderRecord detail::recordLayer(
    const SkRect& bounds, const std::function<void(SkCanvas&)>& paint) {
  SkPictureRecorder recorder;
  paint(*recorder.beginRecording(bounds));
  auto layer = recorder.finishRecordingAsDrawable();
  if (!layer)
    return {};
  const size_t bytes = layer->approximateBytesUsed();
  recordBytes.fetch_add(bytes, std::memory_order_relaxed);
  // Initialize the replay ID before sharing the layer with another thread.
  layer->getGenerationID();
  return {layer.release(), [bytes](SkDrawable* owned) {
    owned->unref();
    detail::releaseRasterCharge(recordBytes, bytes);
  }};
}

detail::RenderRecord detail::recordCanvasPicture(
    const SkRect& bounds, const std::function<void(SkCanvas&)>& paint) {
  SkPictureRecorder recorder;
  auto index = sk_make_sp<PictureIndex>();
  paint(*recorder.beginRecording(bounds, index));
  auto picture = recorder.finishRecordingAsPicture();
  if (!picture)
    return {};
  // Skia's empty picture does not retain the index.
  if (!index->unique())
    index->account(*picture);
  auto source = sk_make_sp<CanvasPicture>(std::move(picture));
  return {source.release(), [](SkDrawable* owned) { owned->unref(); }};
}
} // namespace facebook::react::skia
#endif
