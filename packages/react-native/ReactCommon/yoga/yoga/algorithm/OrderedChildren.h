/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <algorithm>
#include <span>
#include <vector>

#include <yoga/node/Node.h>

namespace facebook::yoga {

/**
 * A node's layout children in order-modified document order: by ascending
 * `order`, then in document order (css-display-4 §3). This is the order a flex
 * container places its items in.
 *
 * It is a view of the node's own child vector, and so costs one pass over it,
 * unless `display: contents` children have to be flattened into the list or
 * children are out of `order`: both copy the children, and the second sorts the
 * copy.
 */
class OrderedChildren {
 public:
  using Iterator = std::span<yoga::Node* const>::iterator;

  explicit OrderedChildren(const yoga::Node* node)
      : children_(node->getChildren()) {
    if (node->hasContentsChildren()) [[unlikely]] {
      const auto layoutChildren = node->getLayoutChildren();
      copy_.assign(layoutChildren.begin(), layoutChildren.end());
      children_ = copy_;
    }

    const auto order = [](const yoga::Node* child) {
      return child->style().order();
    };
    if (!std::ranges::is_sorted(children_, {}, order)) [[unlikely]] {
      if (copy_.empty()) {
        copy_.assign(children_.begin(), children_.end());
      }
      std::ranges::stable_sort(copy_, {}, order);
      children_ = copy_;
    }
  }

  // children_ may point into copy_
  OrderedChildren(const OrderedChildren&) = delete;
  OrderedChildren& operator=(const OrderedChildren&) = delete;

  Iterator begin() const {
    return children_.begin();
  }

  Iterator end() const {
    return children_.end();
  }

 private:
  std::span<yoga::Node* const> children_;
  std::vector<yoga::Node*> copy_;
};

} // namespace facebook::yoga
