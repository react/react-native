/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#ifdef RN_SERIALIZABLE_STATE
#include <folly/dynamic.h>
#include <react/renderer/core/ReactPrimitives.h>
#include <vector>

namespace facebook::react {
class NativeAnimatedNodesManager;

struct BinaryAnimatedPropNode {
  int32_t propId;
  Tag nodeTag;
};

std::vector<BinaryAnimatedPropNode> binaryAnimatedPropNodes(const folly::dynamic &config);
bool collectBinaryAnimatedProps(
    const std::vector<BinaryAnimatedPropNode> &nodes,
    NativeAnimatedNodesManager &manager,
    std::vector<int32_t> &records,
    bool style);
} // namespace facebook::react
#endif
