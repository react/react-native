/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <cstdint>
#include <memory>
#include <vector>

namespace facebook::react {

class ShadowNodeFamily;

using PointerIdentifier = int32_t;

namespace detail {

// Keep family identities without retaining shadow nodes or a tree revision.
using PointerFamilyPath = std::vector<std::weak_ptr<const ShadowNodeFamily>>;

} // namespace detail

} // namespace facebook::react
