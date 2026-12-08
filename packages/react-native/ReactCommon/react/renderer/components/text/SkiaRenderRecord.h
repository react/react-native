/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <functional>
#include <memory>

class SkCanvas;
class SkDrawable;
struct SkRect;

namespace facebook::react::skia::detail {

// All owners of a cached layer share one charge, including active replays.
using RenderRecord = std::shared_ptr<SkDrawable>;
RenderRecord recordCanvasPicture(const SkRect& bounds, const std::function<void(SkCanvas&)>& paint);
RenderRecord recordLayer(const SkRect& bounds, const std::function<void(SkCanvas&)>& paint);

} // namespace facebook::react::skia::detail
