/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include <react/renderer/components/text/ParagraphShadowNode.h>
#include "../../SkiaSurface.h"
#include "SkiaViewGeometry.h"
#include "SkiaViewPaint.h"

namespace facebook::react::skia {
struct FrameIndex {
  size_t nodeCount{1}; // Includes the host, which has no drawing entry.
  std::vector<size_t> scrollEntries;
};

// Emit entries in Fabric paint order. Draw an embedded subtree once.
template <typename Nodes>
bool hasSceneChild(const Nodes& nodes, const typename Nodes::mapped_type& n) {
  for (auto tag : n.children) {
    const auto& child = nodes.at(tag);
    if (child.sceneNode || hasSceneChild(nodes, child))
      return true;
  }
  return false;
}

template <typename Nodes>
void appendFrame(
    const Nodes& nodes,
    Tag tag,
    std::vector<int32_t>& out,
    FrameIndex* index,
    bool insideFilter) {
  const auto& n = nodes.at(tag);
  if (n.portal)
    return;
  const auto& v = n.view;
  auto props = dynamic_cast<const ViewProps*>(v.props.get());
  if (v.layoutMetrics.displayType == DisplayType::None)
    return;
  auto alpha = n.animatedOpacity.value_or(props ? props->opacity : 1.f);
  auto frame = v.layoutMetrics.frame;
  auto border =
      props ? props->resolveBorderMetrics(v.layoutMetrics) : BorderMetrics{};
  const auto& w = border.borderWidths;
  bool leaf = v.props && !n.sceneNode &&
      (hostsChildrenSeparately(v) || !hasSceneChild(nodes, n));
  const bool customCanvas = canvasState(v) != nullptr;
  bool ink = props &&
      (props->backgroundColor || w.left || w.top || w.right || w.bottom ||
       n.image || customCanvas || v.componentHandle == ParagraphShadowNode::Handle());
  const bool filtered = n.hasFilterLayer();
  int mode = leaf ? 2 : ((ink || filtered) && n.sceneNode ? 1 : 0);
  if (insideFilter)
    mode = 0;
  SkRect paintBounds = SkRect::MakeWH(frame.size.width, frame.size.height);
  if (mode == 1 && extendShadowBounds(*props, paintBounds))
    mode = RasterWithPaintBounds;
  int32_t payload = static_cast<int32_t>(n.revision);
  // Solid fills can be recorded directly in the hardware canvas display list.
#ifdef __ANDROID__
  if (mode == 1 && !filtered && !n.image && !customCanvas &&
      v.componentHandle != ParagraphShadowNode::Handle() && !w.left && !w.top &&
      !w.right && !w.bottom) {
    payload = static_cast<int32_t>(
        toSkColor(props->backgroundColor, SK_ColorTRANSPARENT));
    mode = SkColorGetA(static_cast<SkColor>(payload)) ? 3 : 0;
  }
#endif
  // Store the end offset so the host can skip a clipped subtree.
#ifdef __ANDROID__
  if (!insideFilter && mode != RasterWithPaintBounds && n.sceneNode &&
      !n.requiresNativeHost && props && props->elevation > 0 &&
      (props->backgroundColor || w.left || w.top || w.right || w.bottom))
    mode |= ElevatedOutline;
#endif
  const size_t start = out.size();
  if (index) {
    ++index->nodeCount;
    if (isScroll(v)) index->scrollEntries.push_back(start);
  }
  out.insert(
      out.end(),
      {0,
       tag,
       mode,
       payload,
       props &&
           (clipsContent(*props) || isScroll(v) || isImage(v))});
  auto put = [&](float f) {
    int32_t bits;
    memcpy(&bits, &f, sizeof(bits));
    out.push_back(bits);
  };
  auto offset = isScroll(v) ? scrollOffset(v, n.offset) : Point{};
  put(frame.size.width);
  put(frame.size.height);
  put(alpha);
  put(offset.x);
  put(offset.y);
  const auto& r = border.borderRadii;
  put(r.topLeft.horizontal);
  put(r.topRight.horizontal);
  put(r.bottomRight.horizontal);
  put(r.bottomLeft.horizontal);
  auto matrix = localMatrix(n.view, n.animatedMatrix);
  for (int i = 0; i < 9; ++i)
    put(matrix[i]);
#ifdef __ANDROID__
  if (mode & ElevatedOutline) {
    put(props->elevation);
    out.push_back(
        static_cast<int32_t>(toSkColor(props->shadowColor, SK_ColorBLACK)));
  }
#endif
  if (mode == RasterWithPaintBounds) {
    put(paintBounds.x());
    put(paintBounds.y());
    put(paintBounds.width());
    put(paintBounds.height());
  }
#ifdef __ANDROID__
  const bool usesCorners = mode == 3 || (mode & ElevatedOutline) || out[start + 4];
#else
  const bool usesCorners = out[start + 4] && !leaf && !n.children.empty();
#endif
  if (usesCorners &&
      (r.topLeft.horizontal != r.topLeft.vertical || r.topRight.horizontal != r.topRight.vertical ||
       r.bottomRight.horizontal != r.bottomRight.vertical || r.bottomLeft.horizontal != r.bottomLeft.vertical)) {
    out[start + 2] |= EllipticalCorners;
    put(r.topLeft.vertical);
    put(r.topRight.vertical);
    put(r.bottomRight.vertical);
    put(r.bottomLeft.vertical);
  }
  if (!leaf)
    for (auto child : n.paintChildren())
      appendFrame(nodes, child, out, index, filtered || insideFilter);
  out[start] = static_cast<int32_t>(out.size());
}

template <typename Nodes>
std::vector<int32_t> buildFrame(
    const Nodes& nodes,
    const typename Nodes::mapped_type& host,
    FrameIndex* index = nullptr) {
  std::vector<int32_t> entries{0};
  for (Tag child : host.paintChildren())
    appendFrame(nodes, child, entries, index, false);
  return entries;
}
} // namespace facebook::react::skia
