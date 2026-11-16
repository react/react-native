/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "BinaryAnimatedNodeProps.h"

#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/animated/NativeAnimatedNodesManager.h>
#include <react/renderer/animated/nodes/StyleAnimatedNode.h>
#include <react/renderer/animated/nodes/TransformAnimatedNode.h>
#include <react/renderer/animated/nodes/ValueAnimatedNode.h>
#include <react/renderer/components/view/BinaryPropIds.h>
#include <react/renderer/core/BinaryPropsWriter.h>

namespace facebook::react {

std::vector<BinaryAnimatedPropNode> binaryAnimatedPropNodes(
    const folly::dynamic& config) {
  std::vector<BinaryAnimatedPropNode> nodes;
  for (const auto& [name, tag] : config.items()) {
    int32_t id = -1;
    if (name == "style")
      id = 0;
    else if (name == "opacity")
      id = static_cast<int32_t>(ViewPropId::Opacity);
    else if (name == "transform")
      id = static_cast<int32_t>(ViewPropId::Transform);
    nodes.push_back({id, static_cast<Tag>(tag.asInt())});
  }
  return nodes;
}

bool collectBinaryAnimatedProps(
    const std::vector<BinaryAnimatedPropNode>& nodes,
    NativeAnimatedNodesManager& manager,
    std::vector<int32_t>& records,
    bool style) {
  BinaryPropsWriter writer{records};
  for (const auto& [id, tag] : nodes) {
    if (id < 0)
      return false;
    auto node = manager.getAnimatedNode<AnimatedNode>(tag);
    if (!node)
      return false;
    if (!style && node->type() == AnimatedNodeType::Style) {
      if (!static_cast<StyleAnimatedNode*>(node)->collectBinaryProps(records))
        return false;
    } else if (style && node->type() == AnimatedNodeType::Transform) {
      if (!static_cast<TransformAnimatedNode*>(node)->collectBinaryProps(
              records))
        return false;
    } else if (
        id == static_cast<int32_t>(ViewPropId::Opacity) &&
        node->type() == AnimatedNodeType::Value) {
      auto value = static_cast<ValueAnimatedNode*>(node);
      if (value->getIsColorValue())
        return false;
      writer.set(ViewPropId::Opacity, value->getValue());
    } else {
      return false;
    }
  }
  return true;
}
} // namespace facebook::react
#endif
