/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include <react/renderer/components/text/SkiaSurface.h>

namespace facebook::react::skia {
CancelImage loadPlatformImage(const ShadowView &view, uint64_t request);
} // namespace facebook::react::skia
