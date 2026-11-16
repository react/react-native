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

#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/components/view/BinaryPropIds.h>
#endif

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

  void collectViewUpdates(folly::dynamic &props);
#ifdef RN_SERIALIZABLE_STATE
  bool collectBinaryProps(std::vector<int32_t> &records);

 private:
  struct BinaryTransform {
    TransformOperationId operation;
    Tag nodeTag;
    double value;
  };
  std::vector<BinaryTransform> binaryTransforms_;
#endif
};
} // namespace facebook::react
