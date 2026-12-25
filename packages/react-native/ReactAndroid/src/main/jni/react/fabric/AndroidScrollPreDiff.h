/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include <react/renderer/core/ReactPrimitives.h>

namespace facebook::react {

void noteAndroidSurfaceScrollActivity(SurfaceId surfaceId);

} // namespace facebook::react
