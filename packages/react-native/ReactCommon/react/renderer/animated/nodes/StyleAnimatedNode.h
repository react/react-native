/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/cxxstableapi/PrivateGuard.h>

/*
 * Adapted from react-native-windows under the MIT license.
 */

#pragma once

#include <react/renderer/animated/internal/BinaryAnimatedNodeProps.h>
#include "AnimatedNode.h"

#include <folly/dynamic.h>

namespace facebook::react {
class StyleAnimatedNode final : public AnimatedNode {
 public:
  StyleAnimatedNode(Tag tag, const folly::dynamic &config, NativeAnimatedNodesManager &manager);
  void collectViewUpdates(folly::dynamic &props);

#ifdef RN_SERIALIZABLE_STATE
  bool collectBinaryProps(std::vector<int32_t> &records);
#endif

  bool isLayoutStyleUpdated() const noexcept
  {
    return layoutStyleUpdated_;
  }

 private:
#ifdef RN_SERIALIZABLE_STATE
  std::vector<BinaryAnimatedPropNode> binaryPropNodes_;
#endif
  bool layoutStyleUpdated_{};
};
} // namespace facebook::react
