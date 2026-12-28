/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/UmbrellaGuard.h>

#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>

#include <React/Debug.h>
#include <React/Graphics.h>
#include <React/RendererDebug.h>
#include <react/renderer/core/LayoutMetrics.h>
#include <react/renderer/core/ShadowNode.h>
#include <react/renderer/core/ShadowNodeFragment.h>

namespace facebook::react {

struct LayoutConstraints;
struct LayoutContext;

/*
 * Describes all sufficient layout API (in approach-agnostic way)
 * which makes a concurrent layout possible.
 */
class LayoutableShadowNode : public ShadowNode {
 public:
  LayoutableShadowNode(
      const ShadowNodeFragment &fragment,
      const ShadowNodeFamily::Shared &family,
      ShadowNodeTraits traits);

  LayoutableShadowNode(const ShadowNode &sourceShadowNode, const ShadowNodeFragment &fragment);

  /*
   * Supplies transforms that take precedence over `getTransform()` when
   * computing layout metrics or hit-testing. The committed ShadowTree does not
   * know about transforms that were applied to the mounted views directly
   * (e.g. by native-driven animations, which skip the commit), so the layout
   * queries would otherwise disagree with what is on the screen. A provider
   * returns `std::nullopt` for nodes it has no override for.
   */
  class TransformOverrideProvider {
   public:
    virtual ~TransformOverrideProvider() = default;
    virtual std::optional<Transform> getTransformOverride(const LayoutableShadowNode &shadowNode) const = 0;
  };

  struct LayoutInspectingPolicy {
    bool includeTransform{true};
    bool includeViewportOffset{false};
    // Clip against every node with the FormsContentClip trait on the way up
    // from the measured node.
    bool enableOverflowClipping{false};
    // When enableOverflowClipping is true, also clip against the ancestor
    // passed as the reference node. IntersectionObserver sets this false:
    // the spec clips ancestors *until* the root, then intersects with the
    // rootMargin-expanded root intersection rectangle.
    bool clipSpecifiedAncestor{true};
    // Optional source of transforms that override `getTransform()` of the
    // inspected nodes (see `TransformOverrideProvider`). Not owned.
    const TransformOverrideProvider *transformOverrideProvider{nullptr};
    // When enableOverflowClipping is true, expand the clip rect of every
    // scroll container ancestor (FormsScrollContainer) by these margins
    // before clipping (not the measured node's own clip). Percentages resolve
    // against each clip rect. This is IntersectionObserver's `scrollMargin`.
    std::optional<EdgeMargins> clipMargin{};
  };

  using UnsharedList = std::vector<LayoutableShadowNode *>;

  /*
   * Returns layout metrics of a node represented as `descendantNodeFamily`
   * from `rootNode` like `computeRelativeLayoutMetrics` but returns absolute
   * transform for node if used as root.
   */
  static LayoutMetrics computeLayoutMetricsFromRoot(
      const ShadowNodeFamily &descendantNodeFamily,
      const LayoutableShadowNode &rootNode,
      LayoutInspectingPolicy policy);

  /*
   * Returns layout metrics of a node represented as `descendantNodeFamily`
   * computed relatively to given `ancestorNode`. Returns `EmptyLayoutMetrics`
   * if the nodes don't form an ancestor-descender relationship in the same
   * tree.
   */
  static LayoutMetrics computeRelativeLayoutMetrics(
      const ShadowNodeFamily &descendantNodeFamily,
      const LayoutableShadowNode &ancestorNode,
      LayoutInspectingPolicy policy);

  /*
   * Computes the layout metrics of a node relative to its specified ancestors.
   */
  static LayoutMetrics computeRelativeLayoutMetrics(const AncestorList &ancestors, LayoutInspectingPolicy policy);

  /*
   * Performs layout of the tree starting from this node. Usually is being
   * called on the root node.
   * Default implementation does nothing.
   */
  virtual void layoutTree(LayoutContext layoutContext, LayoutConstraints layoutConstraints) = 0;

  /*
   * Measures the node (and node content, probably recursively) with
   * given constrains and relying on possible layout.
   * Default implementation returns zero size.
   */
  virtual Size measureContent(const LayoutContext &layoutContext, const LayoutConstraints &layoutConstraints) const;

  /*
   * Measures the node with given `layoutContext` and `layoutConstraints`.
   * The size of nested content and the padding should be included, the margin
   * should *not* be included. Default implementation returns zero size.
   */
  virtual Size measure(const LayoutContext &layoutContext, const LayoutConstraints &layoutConstraints) const;

  /*
   * Computes layout recursively.
   * Additional environmental constraints might be provided via `layoutContext`
   * argument.
   *
   * The typical concrete-layout-specific implementation of this method should:
   * - Measure children with `LayoutConstraints` calculated from its size using
   *   a particular layout approach;
   * - Calculate and assign `LayoutMetrics` for the children;
   * - Call itself recursively on every child if needed.
   */
  virtual void layout(LayoutContext layoutContext) = 0;

  /*
   * Returns layout metrics computed during previous layout pass.
   */
  LayoutMetrics getLayoutMetrics() const;

  const LayoutableShadowNode *asLayoutable() const override
  {
    return this;
  }

  /*
   * Returns a transform object that represents transformations that will/should
   * be applied on top of regular layout metrics by mounting layer.
   * The `transform` value modifies a coordinate space of a layout system.
   * Default implementation returns `Identity` transform.
   */
  virtual Transform getTransform() const;

  /*
   * Returns offset which is applied to children's origin in
   * `LayoutableShadowNode::getRelativeLayoutMetrics` and
   * `LayoutableShadowNode::findNodeAtPoint`.
   * `includeTransform` is a flag to include the transform in the offset. This
   * is a rare case but needed for case where transform is involved for e.g. in
   * ScrollView.
   */
  virtual Point getContentOriginOffset(bool includeTransform) const;

  /*
   * Sets layout metrics for the shadow node.
   */
  void setLayoutMetrics(LayoutMetrics layoutMetrics);

  /*
   * Returns the ShadowNode that is rendered at the Point received as a
   * parameter.
   */
  static std::shared_ptr<const ShadowNode> findNodeAtPoint(
      const std::shared_ptr<const ShadowNode> &node,
      Point point,
      const TransformOverrideProvider *transformOverrideProvider = nullptr);

  /*
   * Returns the transform of `shadowNode`, taking `transformOverrideProvider`
   * (optional) into account.
   */
  static Transform resolveTransform(
      const LayoutableShadowNode &shadowNode,
      const TransformOverrideProvider *transformOverrideProvider);

  /*
   * Clean or Dirty layout state:
   * Indicates whether all nodes (and possibly their subtrees) along the path
   * to the root node should be re-laid out.
   */
  virtual void dirtyLayout() = 0;
  virtual bool getIsLayoutClean() const = 0;

  /*
   * Unifed methods to access text layout metrics.
   */
  virtual Float baseline(const LayoutContext &layoutContext, Size size) const;

  virtual bool canBeTouchTarget() const;
  virtual bool canChildrenBeTouchTarget() const;

  /*
   * Returns layoutable children to iterate on.
   */
  LayoutableShadowNode::UnsharedList getLayoutableChildNodes() const;

#pragma mark - DebugStringConvertible

#if RN_DEBUG_STRING_CONVERTIBLE
  SharedDebugStringConvertibleList getDebugProps() const override;
#endif

  LayoutMetrics layoutMetrics_;
};

} // namespace facebook::react
