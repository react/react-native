/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include <react/renderer/components/scrollview/ScrollContentViewShadowNode.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include "../../SkiaMountTree.h"
#include "SkiaViewGeometry.h"
#include <algorithm>

namespace facebook::react::skia {
struct PlatformTree {
  detail::MountTree mounted;
  std::unordered_map<Tag, Tag> virtualHosts;
  std::vector<Tag> contentHosts;
};

#ifdef __ANDROID__
inline Float elevation(const ShadowView& view) {
  const auto* props = dynamic_cast<const ViewProps*>(view.props.get());
  return props && std::isfinite(props->elevation) ? props->elevation : 0;
}

template <typename Nodes>
void updateElevationOrder(const Nodes& nodes, typename Nodes::mapped_type& parent) {
  auto& order = parent.elevationOrder;
  order.clear();
  const auto lower = [&](Tag a, Tag b) {
    return elevation(nodes.at(a).view) < elevation(nodes.at(b).view);
  };
  if (!std::is_sorted(parent.children.begin(), parent.children.end(), lower)) {
    order = parent.children;
    std::stable_sort(order.begin(), order.end(), lower);
  }
}

// Retain the native coordinate spaces leading to embedded controls, including
// while their transforms are identity. Changing a transform must not reparent
// a focused editor.
template <typename Nodes>
bool markGeometryHosts(Nodes& nodes, Tag tag) {
  auto& node = nodes.at(tag);
  bool hasEmbeddedChild = false;
  for (Tag child : node.children) {
    hasEmbeddedChild |= markGeometryHosts(nodes, child);
  }
  node.retainsGeometryHost = hasEmbeddedChild &&
      node.view.componentHandle == ViewShadowNode::Handle();
  return hasEmbeddedChild || !node.sceneNode;
}
#endif

// Fabric layout is relative to the logical parent. Accumulate offsets across
// virtual nodes up to the nearest mounted parent.
template <typename Nodes, typename FinishFilter>
bool projectNode(
    Nodes& nodes,
    Tag tag,
    Tag parent,
    Point offset,
    PlatformTree& tree,
    const FinishFilter& finishFilter,
    bool requiresNativeHost = false,
    std::optional<Point> contentOrigin = std::nullopt) {
  auto& node = nodes.at(tag);
  const bool wasFiltered = node.hasFilterLayer();
  node.requiresNativeHost = requiresNativeHost;
  const auto& view = node.view;
  offset.x += view.layoutMetrics.frame.origin.x;
  offset.y += view.layoutMetrics.frame.origin.y;
  if (contentOrigin) {
    *contentOrigin += view.layoutMetrics.frame.origin;
  }
  const bool embedded = !node.sceneNode;
  if (requiresNativeHost || embedded || node.retainsGeometryHost) {
    if (contentOrigin && !requiresNativeHost &&
        (parent == view.surfaceId || nodes.at(parent).portal)) {
      tree.mounted.scrollContentOrigins.emplace(tag, *contentOrigin);
    }
    contentOrigin.reset();
    tree.mounted.order.push_back(tag);
    tree.mounted.children[parent].push_back(tag);
    auto& mountedView = tree.mounted.views.emplace(tag, view).first->second;
    mountedView.layoutMetrics.frame.origin = offset;
    parent = tag;
    offset = {};
  } else {
    node.portal = false;
    tree.virtualHosts.emplace(tag, parent);
  }
  if (isScroll(view) && !requiresNativeHost) {
#ifdef __ANDROID__
    if (!contentOrigin) {
      contentOrigin = offset;
    }
#endif
    offset -= scrollOffset(view, node.offset);
  }
  // A native scroll view needs its content view to measure and scroll its
  // children.
  bool nativeChildren =
      hostsChildrenSeparately(view) || (requiresNativeHost && isScroll(view));
#ifndef __ANDROID__
  // A container may attach its child in a different view controller. Keep the
  // child UIView there and render its virtual descendants in that host.
  if (requiresNativeHost) {
    node.portal = view.componentHandle == ViewShadowNode::Handle() ||
        view.componentHandle == ScrollContentViewShadowNode::Handle();
    if (node.portal)
      tree.contentHosts.push_back(tag);
    else
      nativeChildren = true;
  }
#endif
  const auto firstDescendant = tree.mounted.order.size();
#ifdef __ANDROID__
  updateElevationOrder(nodes, node);
#endif
  node.geometryChildren.clear();
  for (Tag child : node.children) {
    if (projectNode(
            nodes,
            child,
            parent,
            offset,
            tree,
            finishFilter,
            nativeChildren,
            contentOrigin)) {
      node.geometryChildren.push_back(child);
    }
  }
  finishFilter(node, wasFiltered);
  // Only virtual scroll offsets contribute to mounted descendant origins.
  node.scrollAffectsNativeLayout = isScroll(view) && !requiresNativeHost &&
      tree.mounted.order.size() != firstDescendant;
  return embedded || !node.geometryChildren.empty();
}

template <typename Nodes, typename FinishFilter>
void projectNativeChildren(Nodes& nodes, Tag root, PlatformTree& next, const FinishFilter& finishFilter) {
  auto& rootNode = nodes.at(root);
#ifdef __ANDROID__
  for (Tag child : rootNode.children) {
    markGeometryHosts(nodes, child);
  }
  updateElevationOrder(nodes, rootNode);
#endif
  const bool wasFiltered = rootNode.hasFilterLayer();
  rootNode.geometryChildren.clear();
  for (Tag child : rootNode.children) {
    if (projectNode(nodes, child, root, {}, next, finishFilter)) {
      rootNode.geometryChildren.push_back(child);
    }
  }
  finishFilter(rootNode, wasFiltered);
}
} // namespace facebook::react::skia
