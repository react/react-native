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

#include "AnimatedNode.h"

#include <memory>
#include <vector>

namespace facebook::react {

struct TransformConfig {
 public:
  std::string property;
  Tag nodeTag;
  double value;
};

class TransformAnimatedNode final : public AnimatedNode {
 public:
  TransformAnimatedNode(Tag tag, const folly::dynamic &config, NativeAnimatedNodesManager &manager);
  ~TransformAnimatedNode() override;

  void collectViewUpdates(folly::dynamic &props);
#ifdef RN_SERIALIZABLE_STATE
  bool collectBinaryProps(std::vector<int32_t> &records);

#endif

 private:
  struct BinaryProps;
  std::unique_ptr<BinaryProps> binaryProps_;
};
} // namespace facebook::react
