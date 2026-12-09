/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include "SkiaParagraphLayout.h"
#include "SkiaViewGeometry.h"
#include "modules/skparagraph/include/Paragraph.h"
#include <react/renderer/components/text/ParagraphShadowNode.h>
#include <react/renderer/components/view/TouchEventEmitter.h>
#include <unordered_map>

namespace facebook::react::skia {
// Shared only by a mounted paragraph and its hit snapshots. Every access
// to the SkParagraph is serialized by the owning surface mutex.
struct PreparedParagraph {
  Float width;
  std::optional<uint64_t> shapedWith;
  std::unique_ptr<::skia::textlayout::Paragraph> layout;
  explicit PreparedParagraph(Float value) : width(value) {}
};

struct HitNode {
  bool sceneNode{};
  ShadowView view;
  std::vector<Tag> children;
#ifdef __ANDROID__
  // Empty when Fabric mount order already matches Android paint order.
  std::vector<Tag> elevationOrder;
#endif
  const std::vector<Tag>& paintChildren() const {
#ifdef __ANDROID__
    if (!elevationOrder.empty())
      return elevationOrder;
#endif
    return children;
  }
  std::shared_ptr<PreparedParagraph> paragraph;
  bool portal{};
  std::optional<SkMatrix> animatedMatrix;
  Float offset{};
  uint64_t incarnation{};
};

using HitTree = std::unordered_map<Tag, HitNode>;
struct Hit {
  Tag tag{};
  SkMatrix pageToLocal = SkMatrix::I();
  SharedTouchEventEmitter emitter;
  Tag scrollTag{};
  bool embedded{};
  Tag owner{}; // Paragraph owning an inline text target.
  bool retired{};
};

struct HitFrameGeometry {
  std::unordered_map<Tag, Point> scrollOffsets;
  uint64_t fonts;
};

inline PreparedParagraph& prepareParagraphSlot(HitNode& node) {
  const auto width = node.view.layoutMetrics.getContentFrame().size.width;
  if (!node.paragraph || node.paragraph->width != width)
    node.paragraph = std::make_shared<PreparedParagraph>(width);
  return *node.paragraph;
}

// Both drawing and input can be the first consumer after a Fabric commit.
inline ::skia::textlayout::Paragraph& paragraphLayout(HitNode& node) {
  auto& prepared = prepareParagraphSlot(node);
  if (!prepared.layout) {
    const auto& state =
        static_cast<const ParagraphShadowNode::ConcreteState&>(*node.view.state)
            .getData();
    const auto fonts = fontGeneration();
    prepared.layout =
        layoutParagraph(state.attributedString, prepared.width, state.paragraphAttributes);
    if (fonts == fontGeneration())
      prepared.shapedWith = fonts;
  }
  return *prepared.layout;
}

template <typename Nodes>
Hit hitTest(
    Nodes& nodes,
    Tag tag,
    SkMatrix parent,
    Point page,
    Tag scrollTag = 0,
    std::vector<int32_t>* path = nullptr,
    float density = 1,
    bool insideParent = true,
    const HitFrameGeometry* recorded = nullptr) {
  auto entry = nodes.find(tag);
  if (entry == nodes.end() || entry->second.portal)
    return {};
  auto& node = entry->second;
  const auto& v = node.view;
  const auto& frame = v.layoutMetrics.frame;
  auto world = SkMatrix::Concat(parent, localMatrix(node.view, node.animatedMatrix));
  auto inverse = world.invert();
  if (!inverse)
    return {};
  auto point = inverse->mapPoint(SkPoint::Make(page.x, page.y));
  bool inside = point.x() >= 0 && point.y() >= 0 &&
      point.x() < frame.size.width && point.y() < frame.size.height;
  const auto* props = dynamic_cast<const ViewProps*>(v.props.get());
  if (props &&
      (props->pointerEvents == PointerEventsMode::None ||
       v.layoutMetrics.displayType == DisplayType::None))
    return {};
  auto childMatrix = world;
  if (isScroll(v)) {
    const auto& scrollProps = static_cast<const ScrollViewProps&>(*props);
    if (scrollProps.scrollEnabled)
      scrollTag = tag;
    auto offset =
        recorded ? recorded->scrollOffsets.at(tag) : scrollOffset(node.view, node.offset);
    childMatrix.preTranslate(-offset.x, -offset.y);
  }
  // Keep the host's own hit box, but don't dispatch to clipped descendants.
  if (!node.children.empty() && !hostsChildrenSeparately(v) &&
      (!props || props->pointerEvents != PointerEventsMode::BoxOnly) &&
      (!isScroll(v) || inside) &&
      (!props || !clipsContent(*props) ||
       roundedClip(
           SkRect::MakeWH(frame.size.width, frame.size.height),
           *props,
           v.layoutMetrics)
           .contains(point))) {
    for (auto it = node.paintChildren().rbegin();
         it != node.paintChildren().rend();
         ++it) {
      auto hit = hitTest(
          nodes,
          *it,
          childMatrix,
          page,
          scrollTag,
          path,
          density,
          inside,
          recorded);
      if (hit.retired)
        return hit;
      if (hit.emitter || hit.embedded) {
        if (hit.emitter)
          appendGestureTarget(path, tag, frame.size, *inverse, density);
        return hit;
      }
    }
  }
  // Expand virtual responders in local coordinates, within their parent.
  // Embedded controls keep their platform hit testing.
  bool hitsSelf = inside;
  if (props && node.sceneNode && (inside || insideParent)) {
    const auto& slop = props->hitSlop;
    hitsSelf = point.x() >= -slop.left && point.y() >= -slop.top &&
        point.x() < frame.size.width + slop.right &&
        point.y() < frame.size.height + slop.bottom;
  }
  if (hitsSelf && props && props->pointerEvents != PointerEventsMode::BoxNone) {
    if (!node.sceneNode)
      return {tag, *inverse, {}, scrollTag, true};
    if (props->pointerEvents != PointerEventsMode::BoxOnly && v.state &&
        v.componentHandle == ParagraphShadowNode::Handle()) {
      auto content = v.layoutMetrics.getContentFrame();
      float x = point.x() - content.origin.x;
      float y = point.y() - content.origin.y;
      // A snapshot that never shaped this paragraph cannot reconstruct its
      // old glyph positions with newly registered fonts.
      if (recorded && recorded->fonts != fontGeneration() &&
          (!node.paragraph || !node.paragraph->layout)) {
        Hit retired;
        retired.retired = true;
        return retired;
      }
      ::skia::textlayout::Paragraph::GlyphClusterInfo cluster;
      auto& paragraph = paragraphLayout(node);
      if (recorded && node.paragraph->shapedWith != recorded->fonts) {
        Hit retired;
        retired.retired = true;
        return retired;
      }
      if (paragraph.getClosestGlyphClusterAt(x, y, &cluster) &&
          cluster.fBounds.contains(x, y)) {
        auto index = cluster.fClusterTextRange.start;
        const auto& text =
            static_cast<const ParagraphShadowNode::ConcreteState&>(*v.state)
                .getData()
                .attributedString;
        for (const auto& fragment : text.getFragments()) {
          if (index < fragment.string.size()) {
            const auto& span = fragment.parentShadowView;
            if (auto emitter =
                    std::dynamic_pointer_cast<const TouchEventEmitter>(
                        span.eventEmitter)) {
              if (span.tag != tag)
                appendGestureTarget(
                    path, span.tag, frame.size, *inverse, density);
              appendGestureTarget(path, tag, frame.size, *inverse, density);
              return {
                  span.tag,
                  *inverse,
                  std::move(emitter),
                  scrollTag,
                  false,
                  tag};
            }
            break;
          }
          index -= fragment.string.size();
        }
      }
    }
    auto emitter =
        std::dynamic_pointer_cast<const TouchEventEmitter>(v.eventEmitter);
    if (emitter)
      appendGestureTarget(path, tag, frame.size, *inverse, density);
    return {tag, *inverse, std::move(emitter), scrollTag};
  }
  return {};
}
template <typename Nodes>
Hit hitInTree(
    Nodes& nodes,
    Tag host,
    Point point,
    std::vector<int32_t>* path,
    float density,
    const HitFrameGeometry* recorded = nullptr) {
  auto root = nodes.find(host);
  if (root == nodes.end())
    return {};
  for (auto it = root->second.paintChildren().rbegin();
       it != root->second.paintChildren().rend();
       ++it) {
    auto hit = hitTest(
        nodes, *it, SkMatrix::I(), point, 0, path, density, true, recorded);
    if (hit.retired || hit.emitter || hit.embedded)
      return hit;
  }
  return {};
}
} // namespace facebook::react::skia
