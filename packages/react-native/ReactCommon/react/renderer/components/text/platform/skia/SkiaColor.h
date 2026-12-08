/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include <react/renderer/graphics/Color.h>
#include "include/core/SkColor.h"
#include <algorithm>
#include <cmath>

namespace facebook::react::skia {
inline SkColor toSkColor(const SharedColor& value, SkColor fallback) {
  return value ? SkColorSetARGB(
                     alphaFromColor(value),
                     redFromColor(value),
                     greenFromColor(value),
                     blueFromColor(value))
               : fallback;
}

inline SkColor toSkColor(const SharedColor& value, SkColor fallback, Float opacity) {
  const auto base = toSkColor(value, fallback);
  if (!std::isfinite(opacity))
    return base;
  const auto alpha =
      std::lround(SkColorGetA(base) * std::clamp(opacity, Float{0}, Float{1}));
  return SkColorSetA(base, alpha);
}
} // namespace facebook::react::skia
