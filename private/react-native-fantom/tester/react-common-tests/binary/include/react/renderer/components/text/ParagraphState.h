/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <folly/dynamic.h>
#include <react/renderer/attributedstring/AttributedString.h>
#include <react/renderer/attributedstring/ParagraphAttributes.h>
#include <react/renderer/core/ConcreteState.h>
#include <react/renderer/textlayoutmanager/TextLayoutManager.h>

namespace facebook::react {
// Host text layout does not export state to a JVM.
struct ParagraphState {
  AttributedString attributedString;
  ParagraphAttributes paragraphAttributes;
  std::weak_ptr<const TextLayoutManager> layoutManager;
  Size layoutSize;

  folly::dynamic getDynamic() const {
    return folly::dynamic::object();
  }
};
template <>
inline void ConcreteState<ParagraphState>::updateState(
    folly::dynamic&&,
    EventQueue::UpdateMode updateMode) const {
  updateState(ParagraphState{getData()}, updateMode);
}
} // namespace facebook::react
