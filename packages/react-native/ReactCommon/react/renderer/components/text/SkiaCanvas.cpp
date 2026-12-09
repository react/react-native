/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#if defined(__ANDROID__) || \
    defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
#include "SkiaCanvas.h"
#include "SkiaRenderRecord.h"

#define SK_RELEASE 1
#include "platform/skia/SkiaColor.h"
#include <cmath>
#include <string>
#include "include/core/SkCanvas.h"
#include "include/core/SkDrawable.h"
#include "include/core/SkPaint.h"
#include "include/utils/SkParsePath.h"

namespace facebook::react::skia {
namespace {
SkRect bounds(Rect rect) {
  return SkRect::MakeXYWH(
      rect.origin.x, rect.origin.y, rect.size.width, rect.size.height);
}

SkPaint brush(const SharedColor& color) {
  SkPaint paint;
  paint.setAntiAlias(true);
  paint.setColor(toSkColor(color, SK_ColorTRANSPARENT));
  return paint;
}

class RecordingCanvas final : public Canvas {
 public:
  explicit RecordingCanvas(SkCanvas& canvas) : canvas_(canvas) {}
  void save() override {
    canvas_.save();
  }
  void restore() override {
    canvas_.restore();
  }
  void translate(Point offset) override {
    canvas_.translate(offset.x, offset.y);
  }
  void scale(Float x, Float y) override {
    canvas_.scale(x, y);
  }
  void clipRect(Rect rect) override {
    canvas_.clipRect(bounds(rect));
  }
  void fillRect(Rect rect, SharedColor color) override {
    canvas_.drawRect(bounds(rect), brush(color));
  }
  bool fillPath(std::string_view path, SharedColor color) override {
    return drawPath(path, brush(color));
  }
  bool strokePath(std::string_view path, SharedColor color, Float width)
      override {
    if (!(width > 0) || !std::isfinite(width))
      return false;
    auto paint = brush(color);
    paint.setStyle(SkPaint::kStroke_Style);
    paint.setStrokeWidth(width);
    return drawPath(path, paint);
  }

 private:
  bool drawPath(std::string_view data, const SkPaint& paint) {
    if (data.find('\0') != std::string_view::npos)
      return false;
    auto path = SkParsePath::FromSVGString(std::string(data).c_str());
    if (!path)
      return false;
    canvas_.drawPath(*path, paint);
    return true;
  }
  SkCanvas& canvas_;
};
} // namespace

CanvasState CanvasState::record(
    Size viewport,
    const std::function<void(Canvas&)>& draw) {
  CanvasState result;
  if (!(viewport.width > 0 && viewport.height > 0) ||
      !std::isfinite(viewport.width) || !std::isfinite(viewport.height) ||
      !draw)
    return result;
  result.picture_ = detail::recordCanvasPicture(
      SkRect::MakeWH(viewport.width, viewport.height), [&](SkCanvas& recording) {
        RecordingCanvas canvas(recording);
        draw(canvas);
      });
  result.viewport_ = viewport;
  return result;
}

void CanvasState::replay(SkCanvas& canvas, const Rect& destination) const {
  if (!picture_ || destination.size.width <= 0 || destination.size.height <= 0)
    return;
  SkAutoCanvasRestore scope(&canvas, true);
  canvas.clipRect(bounds(destination));
  canvas.translate(destination.origin.x, destination.origin.y);
  canvas.scale(
      destination.size.width / viewport_.width,
      destination.size.height / viewport_.height);
  canvas.drawDrawable(picture_.get());
}
} // namespace facebook::react::skia
#endif
