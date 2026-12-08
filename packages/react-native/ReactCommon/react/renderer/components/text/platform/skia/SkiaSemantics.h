/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include <react/renderer/components/text/ParagraphShadowNode.h>
#include "../../SkiaSurface.h"
#include "SkiaViewGeometry.h"

namespace facebook::react::skia {
inline bool isActionable(const ShadowView& view, const ViewProps& props) {
#ifdef __ANDROID__
  if (props.focusable)
    return true;
#endif
  const auto roles = AccessibilityTraits::Button | AccessibilityTraits::Link;
  return props.onAccessibilityTap ||
      (props.accessibilityTraits & roles) != AccessibilityTraits::None ||
      // ScrollView also registers this responder to finish drags.
      (!isScroll(view) &&
       props.events.bits.test(
           static_cast<size_t>(ViewEvents::Offset::ResponderRelease)));
}
inline bool hidesSemantics(const ShadowView& view, const ViewProps& props) {
  return view.layoutMetrics.displayType == DisplayType::None ||
      props.accessibilityElementsHidden ||
      props.importantForAccessibility == ImportantForAccessibility::NoHideDescendants;
}

template <typename Nodes>
void appendReadableLabel(const Nodes& nodes, Tag tag, std::string& label) {
  const auto& node = nodes.at(tag);
  const auto* props = dynamic_cast<const ViewProps*>(node.view.props.get());
  if (!props || node.portal || hidesSemantics(node.view, *props))
    return;
  if (!props->accessibilityLabel.empty()) {
    if (!label.empty()) label += ", ";
    label += props->accessibilityLabel;
    return;
  }
  if (node.view.componentHandle == ParagraphShadowNode::Handle() &&
      node.view.state) {
    const auto& text =
        static_cast<const ParagraphShadowNode::ConcreteState&>(*node.view.state)
            .getData()
            .attributedString;
    bool first = true;
    for (const auto& fragment : text.getFragments()) {
      if (fragment.isAttachment() || fragment.string.empty())
        continue;
      if (first && !label.empty()) label += ", ";
      label += fragment.string;
      first = false;
    }
    return;
  }
  for (Tag child : node.children)
    appendReadableLabel(nodes, child, label);
}

template <typename Nodes>
void collectSemantics(
    const Nodes& nodes,
    Tag tag,
    SkMatrix matrix,
    SkRect clip,
    bool grouped,
    Tag nativeParent,
    const SkMatrix& hostToParent,
    bool insideNativeGroup,
    bool includeNativeChildren,
    std::vector<SemanticsNode>& out) {
  const auto& node = nodes.at(tag);
  const auto& v = node.view;
  auto props = dynamic_cast<const ViewProps*>(v.props.get());
  if (!props || hidesSemantics(v, *props) || node.animatedOpacity.value_or(props->opacity) <= 0)
    return;
  const bool nativeBoundary = node.portal || hostsChildrenSeparately(v);
  if (!includeNativeChildren && nativeBoundary) return;
  matrix.preConcat(localMatrix(node.view, node.animatedMatrix));
  auto size = v.layoutMetrics.frame.size;
  auto bounds = matrix.mapRect(SkRect::MakeWH(size.width, size.height));
  auto visible = bounds;
  bool inClip = visible.intersect(clip);
  if (clipsContent(*props) || isScroll(v)) {
    if (!inClip)
      return;
    clip = visible;
  }
  bool paragraph = v.componentHandle == ParagraphShadowNode::Handle();
  bool actionable = isActionable(v, *props);
  bool scroll = isScroll(v) &&
      static_cast<const ScrollViewProps&>(*props).scrollEnabled &&
      maxScrollOffset(v) > 0;
  bool semanticGroup = props->accessible || actionable;
  // Android decides whether each real group is exposed or flattened for the
  // requesting service. Keep its logical children together in either case.
  const bool nativeGroup = node.retainsGeometryHost;
  if (includeNativeChildren && (nativeBoundary || nativeGroup || !node.sceneNode)) {
    SemanticsNode child{};
    child.tag = tag;
    child.nativeParent = nativeParent;
    child.flags = NativeChild;
    out.push_back(std::move(child));
  }
  if (nativeBoundary) return;
  if (inClip && node.sceneNode && !nativeGroup &&
      props->importantForAccessibility != ImportantForAccessibility::No &&
      (actionable || scroll ||
       (!grouped &&
        (paragraph || semanticGroup || !props->accessibilityLabel.empty() ||
         !props->accessibilityRole.empty() ||
         props->importantForAccessibility ==
             ImportantForAccessibility::Yes)))) {
    const auto state = props->accessibilityState.value_or(AccessibilityState{});
    int flags = (paragraph ? Text : 0) | (actionable ? Clickable : 0) |
        (state.disabled ? Disabled : 0) | (state.selected ? Selected : 0) |
        (state.checked != AccessibilityState::None ? Checkable : 0) |
        (state.checked == AccessibilityState::Checked ? Checked : 0);
    if (insideNativeGroup && paragraph && !semanticGroup) flags |= NonFocusableText;
    if (scroll && node.offset < maxScrollOffset(v))
      flags |= ScrollForward;
    if (scroll && node.offset > 0)
      flags |= ScrollBackward;
    std::string label;
    if (scroll && !semanticGroup)
      label = props->accessibilityLabel;
    else
      appendReadableLabel(nodes, tag, label);
    if (!label.empty() || actionable || scroll) {
      auto parentBounds = visible;
      if (insideNativeGroup) {
        parentBounds = SkMatrix::Concat(hostToParent, matrix).mapRect(
            SkRect::MakeWH(size.width, size.height));
        if (visible != bounds) parentBounds.intersect(hostToParent.mapRect(visible));
      }
      out.push_back(
          {tag,
           {{visible.left(), visible.top()},
            {visible.width(), visible.height()}},
           std::move(label),
           props->accessibilityRole,
           flags,
           props->accessibilityHint,
           props->testId,
           props->accessibilityTraits,
           nativeParent,
           {{parentBounds.left(), parentBounds.top()},
            {parentBounds.width(), parentBounds.height()}}});
    }
  }
  if (isScroll(v)) {
    auto offset = scrollOffset(v, node.offset);
    matrix.preTranslate(-offset.x, -offset.y);
  }
  SkMatrix hostToGroup;
  if (nativeGroup && !matrix.invert(&hostToGroup)) return;
  for (Tag child : node.children) {
    collectSemantics(
        nodes,
        child,
        matrix,
        clip,
        !nativeGroup && (grouped || semanticGroup),
        nativeGroup ? tag : nativeParent,
        nativeGroup ? hostToGroup : hostToParent,
        insideNativeGroup || nativeGroup,
        includeNativeChildren,
        out);
  }
}
} // namespace facebook::react::skia
