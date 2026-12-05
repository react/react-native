/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "UIManager.h"

#include <react/renderer/components/root/RootShadowNode.h>
#include <react/renderer/core/ShadowNode.h>
#include <deque>
#include <memory>
#include <unordered_set>

namespace facebook::react {

/* Commit a map of ShadowNode props to ShadowTree, with guarantee that each
 * ShadowNode is cloned only once in the commit.
 */
void UIManager::updateShadowTree(
    std::unordered_map<Tag, folly::dynamic>&& tagToProps) {
  const auto& contextContainer = *contextContainer_;

  auto remainingTagToProps = std::move(tagToProps);

  if (delegate_ != nullptr) {
    delegate_->uiManagerDidUpdateShadowTree(remainingTagToProps);
  }

  getShadowTreeRegistry().enumerate([&](const ShadowTree& shadowTree,
                                        bool& stop) {
    if (remainingTagToProps.empty()) {
      stop = true;
      return;
    }

    auto rootShadowNode = shadowTree.getCurrentRevision().rootShadowNode;
    auto surfaceId = rootShadowNode->getSurfaceId();

    // Step 1: Find the families of the tags in this surface, and take their
    // props out of the remaining map.

    std::unordered_set<std::shared_ptr<const ShadowNodeFamily>> families;
    std::unordered_map<Tag, folly::dynamic> surfaceTagToProps;

    std::deque<std::shared_ptr<const ShadowNode>> deque{rootShadowNode};

    // Every node is found once the map is empty, so the rest of the tree does
    // not need to be visited.
    while (!deque.empty() && !remainingTagToProps.empty()) {
      auto shadowNode = std::move(deque.front());
      deque.pop_front();

      if (auto nodeHandle = remainingTagToProps.extract(shadowNode->getTag())) {
        families.insert(shadowNode->getFamilyShared());
        surfaceTagToProps.insert(std::move(nodeHandle));
      }

      for (const auto& child : shadowNode->getChildren()) {
        deque.push_back(child);
      }
    }

    if (families.empty()) {
      return;
    }

    // Step 2: Clone the nodes and their ancestors, and commit.
    //
    // Clone the root that the transaction receives, not `rootShadowNode`.
    // Another thread can commit between the walk above and this commit (for
    // example, `SurfaceHandler::constraintLayout` after the surface is
    // resized, or a native state update). Returning a tree cloned from
    // `rootShadowNode` would silently revert that commit, and retrying the
    // transaction would not help because it would return the same tree.

    shadowTree.commit(
        [&](const RootShadowNode& oldRootShadowNode)
            -> RootShadowNode::Unshared {
          return std::static_pointer_cast<RootShadowNode>(
              oldRootShadowNode.cloneMultiple(
                  families,
                  [&](const ShadowNode& oldShadowNode,
                      const ShadowNodeFragment& fragment) {
                    auto newProps = ShadowNodeFragment::propsPlaceholder();
                    if (auto propsIt =
                            surfaceTagToProps.find(oldShadowNode.getTag());
                        propsIt != surfaceTagToProps.end()) {
                      PropsParserContext propsParserContext{
                          surfaceId, contextContainer};
                      newProps =
                          oldShadowNode.getComponentDescriptor().cloneProps(
                              propsParserContext,
                              oldShadowNode.getProps(),
                              RawProps(propsIt->second));
                    }
                    return oldShadowNode.clone(
                        {.props = newProps, .children = fragment.children});
                  }));
        },
        {});
  });
}

} // namespace facebook::react
