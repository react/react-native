/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <CoreGraphics/CoreGraphics.h>
#include <react/renderer/graphics/ColorComponents.h>

#include <cmath>
#include <cstdint>

/*
 * Color helpers shared by the Apple platforms' `HostPlatformColor`
 * implementations. They use only CoreGraphics, so the UIKit and AppKit
 * implementations can both include them.
 */
namespace facebook::react::apple {

inline int32_t int32FromColorComponents(const ColorComponents &components)
{
  float ratio = 255;
  auto color = ((int32_t)std::round((float)components.alpha * ratio) & 0xff) << 24 |
      ((int)std::round((float)components.red * ratio) & 0xff) << 16 |
      ((int)std::round((float)components.green * ratio) & 0xff) << 8 |
      ((int)std::round((float)components.blue * ratio) & 0xff);
  return color;
}

inline bool isDisplayP3ColorSpace(CGColorRef color)
{
  CGColorSpaceRef colorSpace = CGColorGetColorSpace(color);

  if (CGColorSpaceGetModel(colorSpace) == kCGColorSpaceModelRGB) {
    CFStringRef name = CGColorSpaceGetName(colorSpace);
    if (name != nullptr && (CFEqual(name, kCGColorSpaceDisplayP3) != 0u)) {
      return true;
    }
  }
  return false;
}

} // namespace facebook::react::apple
