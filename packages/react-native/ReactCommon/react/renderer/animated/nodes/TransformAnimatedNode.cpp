/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

/*
 * Adapted from react-native-windows under the MIT license.
 */

#include "TransformAnimatedNode.h"

#include <react/debug/react_native_assert.h>
#include <react/renderer/animated/NativeAnimatedNodesManager.h>
#include <react/renderer/animated/internal/primitives.h>
#include <react/renderer/animated/nodes/ValueAnimatedNode.h>
#include <algorithm>
#include <utility>
#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/animationbackend/BinaryAnimatedProps.h>
#include <react/renderer/components/view/BinaryPropIds.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#endif

namespace facebook::react {

static constexpr std::string_view sTransformsName{"transforms"};
static constexpr std::string_view sPropertyName{"property"};
static constexpr std::string_view sTypeName{"type"};
static constexpr std::string_view sAnimatedName{"animated"};
static constexpr std::string_view sNodeTagName{"nodeTag"};
static constexpr std::string_view sValueName{"value"};
static constexpr std::string_view sTransformPropName{"transform"};

TransformAnimatedNode::TransformAnimatedNode(
    Tag tag,
    const folly::dynamic& config,
    NativeAnimatedNodesManager& manager)
    : AnimatedNode(tag, config, manager, AnimatedNodeType::Transform) {
#ifdef RN_SERIALIZABLE_STATE
  if (!manager.useSharedAnimatedBackend() || !useBinaryAnimatedProps())
    return;
  static constexpr std::pair<std::string_view, TransformOperationId>
      operations[] = {
          {"perspective", TransformOperationId::Perspective},
          {"rotate", TransformOperationId::RotateZ},
          {"rotateX", TransformOperationId::RotateX},
          {"rotateY", TransformOperationId::RotateY},
          {"rotateZ", TransformOperationId::RotateZ},
          {"scale", TransformOperationId::Scale},
          {"scaleX", TransformOperationId::ScaleX},
          {"scaleY", TransformOperationId::ScaleY},
          {"translateX", TransformOperationId::TranslateX},
          {"translateY", TransformOperationId::TranslateY},
          {"skewX", TransformOperationId::SkewX},
          {"skewY", TransformOperationId::SkewY},
      };
  for (const auto& transform : getConfig()[sTransformsName]) {
    const auto& property = transform[sPropertyName].asString();
    const auto* operation = std::ranges::find_if(
        operations, [&](const auto& entry) { return entry.first == property; });
    const auto isAnimated = transform[sTypeName].asString() == sAnimatedName;
    const auto& value =
        isAnimated ? transform[sNodeTagName] : transform[sValueName];
    if (operation == std::end(operations) ||
        (!isAnimated && !value.isNumber())) {
      binaryTransforms_.clear();
      return;
    }
    binaryTransforms_.push_back(
        {operation->second,
         isAnimated ? static_cast<Tag>(value.asInt())
                    : animated::undefinedAnimatedNodeIdentifier,
         isAnimated ? 0 : value.asDouble()});
  }
#endif
}

#ifdef RN_SERIALIZABLE_STATE
bool TransformAnimatedNode::collectBinaryProps(std::vector<int32_t>& records) {
  if (binaryTransforms_.empty())
    return false;
  BinaryPropsWriter writer{records};
  auto array = writer.beginArray();
  records[array] |= static_cast<int32_t>(ViewPropId::Transform) << 8;
  for (const auto& transform : binaryTransforms_) {
    double value = transform.value;
    if (transform.nodeTag != animated::undefinedAnimatedNodeIdentifier) {
      auto node =
          manager_->getAnimatedNode<ValueAnimatedNode>(transform.nodeTag);
      if (!node)
        continue;
      value = node->getValue();
    }
    writer.integer(static_cast<int32_t>(transform.operation));
    writer.number(value);
  }
  writer.end(array);
  return true;
}
#endif

void TransformAnimatedNode::collectViewUpdates(folly::dynamic& props) {
  folly::dynamic transforms = folly::dynamic::array();
  auto transformsArray = getConfig()[sTransformsName];
  react_native_assert(transformsArray.type() == folly::dynamic::ARRAY);
  for (const auto& transform : transformsArray) {
    std::optional<double> value;
    if (transform[sTypeName].asString() == sAnimatedName) {
      const auto inputTag = static_cast<Tag>(transform[sNodeTagName].asInt());
      if (const auto node =
              manager_->getAnimatedNode<ValueAnimatedNode>(inputTag)) {
        value = node->getValue();
      }
    } else if (const auto* staticValue = transform.get_ptr(sValueName);
               staticValue != nullptr && staticValue->isNumber()) {
      // JS omits the key when the static value is `undefined`; throwing here
      // would escape the noexcept callers and abort the app.
      value = staticValue->asDouble();
    }
    if (value) {
      const auto property = transform[sPropertyName].asString();
      transforms.push_back(folly::dynamic::object(property, value.value()));
    }
  }
  props[sTransformPropName] = std::move(transforms);
}

} // namespace facebook::react
