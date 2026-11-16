/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/components/view/primitives.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#include <react/renderer/graphics/Transform.h>

namespace facebook::react {
struct TransformOperations {
  const Transform &transform;
};
folly::dynamic toDynamic(const TransformOperations &operations);
void writeValue(BinaryPropsWriter &writer, const TransformOperations &operations);
void writeValue(BinaryPropsWriter &writer, const TransformOrigin &origin);
template <typename Sink>
void writeFields(Sink &sink, const BoxShadow &shadow);
template <typename Sink>
void writeFields(Sink &sink, const FilterFunction &filter);
} // namespace facebook::react
#endif
