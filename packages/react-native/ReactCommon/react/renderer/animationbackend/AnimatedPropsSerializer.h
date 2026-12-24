/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <folly/dynamic.h>
#include "AnimatedProps.h"

namespace facebook::react {
struct PropsSnapshot;
} // namespace facebook::react

namespace facebook::react::animationbackend {

folly::dynamic packAnimatedProps(const AnimatedProps &animatedProps);
folly::dynamic packAnimatedPropsForClone(const AnimatedProps &animatedProps);
folly::dynamic packPropsSnapshotForClone(const PropsSnapshot &snapshot);
folly::dynamic synchronousMountOverrideProps(const folly::dynamic &props);

} // namespace facebook::react::animationbackend
