/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/Graphics.h>
#include <functional>
#include <memory>
#include <string_view>

#ifdef __ANDROID__
#include <React/RendererCore.h>
#endif

#ifdef RN_SERIALIZABLE_STATE
#include <folly/dynamic.h>
#endif

class SkDrawable;
class SkCanvas;

namespace facebook::react::skia {

// A recording context is valid only during CanvasState::record. Coordinates
// are relative to the recording viewport. Paths use SVG path data.
class Canvas {
 public:
  virtual ~Canvas() = default;
  virtual void save() = 0;
  virtual void restore() = 0;
  virtual void translate(Point offset) = 0;
  virtual void scale(Float x, Float y) = 0;
  virtual void clipRect(Rect rect) = 0;
  virtual void fillRect(Rect rect, SharedColor color) = 0;
  virtual bool fillPath(std::string_view path, SharedColor color) = 0;
  virtual bool
  strokePath(std::string_view path, SharedColor color, Float width) = 0;
};

// Use as the state data of a ConcreteViewShadowNode to draw the component
// directly in the Skia scene. Copies share one immutable recording.
class CanvasState {
 public:
  CanvasState() = default;
  static CanvasState record(
      Size viewport,
      const std::function<void(Canvas&)>& draw);
  void replay(SkCanvas& canvas, const Rect& destination) const;

#ifdef RN_SERIALIZABLE_STATE
  CanvasState(const CanvasState& previous, folly::dynamic)
      : CanvasState(previous) {}
  folly::dynamic getDynamic() const {
    return {};
  }
#endif

 private:
  Size viewport_{};
  std::shared_ptr<SkDrawable> picture_;
};

} // namespace facebook::react::skia

#ifdef __ANDROID__
namespace facebook::react {
// Fabric and application component libraries must use the same RTTI for
// scene membership checks when they are loaded as separate Android DSOs.
extern template class ConcreteState<skia::CanvasState>;
} // namespace facebook::react
#endif
