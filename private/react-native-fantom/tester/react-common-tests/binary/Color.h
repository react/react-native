/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/renderer/graphics/Color.h>

#ifndef ANDROID
namespace facebook::react {
inline int toAndroidRepr(const SharedColor &color)
{
  return *color;
}
} // namespace facebook::react
#endif
