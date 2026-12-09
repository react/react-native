/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include "SkiaViewGeometry.h"

namespace facebook::react::skia {
// Position actual platform children in their nearest native parent's
// coordinates. Clip in surface coordinates first, then convert to the
// child-local clip rect.
template <typename Nodes>
void collectGeometry(
    const Nodes& nodes,
    Tag tag,
    Point origin,
    Point nativeOrigin,
    SkRect clip,
    std::vector<SkRRect>& roundedClips,
    bool virtualParent,
    float density,
    bool includePortals,
    std::vector<int32_t>& out) {
  const auto& n = nodes.at(tag);
  if (n.portal && !includePortals)
    return;
  const auto& v = n.view;
  const auto& f = v.layoutMetrics.frame;
  origin.x += f.origin.x;
  origin.y += f.origin.y;
  auto bounds =
      SkRect::MakeXYWH(origin.x, origin.y, f.size.width, f.size.height);
  bool scene = n.sceneNode && !n.retainsGeometryHost;
  if (!scene && virtualParent) {
    auto visible = bounds;
    if (!visible.intersect(clip) ||
        v.layoutMetrics.displayType == DisplayType::None)
      visible.setEmpty();
    bool full = visible == bounds;
    auto px = [density](float x) {
      return static_cast<int>(std::round(x * density));
    };
    auto local = visible;
    if (!local.isEmpty())
      local.offset(-origin.x, -origin.y);
    // Only send ancestor clips that intersect the visible part of the child.
    out.insert(
        out.end(),
        {tag,
         px(origin.x - nativeOrigin.x),
         px(origin.y - nativeOrigin.y),
         full ? -1 : px(local.left()),
         px(local.top()),
         px(local.right()),
         px(local.bottom()),
         0});
    const size_t countIndex = out.size() - 1;
    for (const auto& rounded : roundedClips) {
      if (visible.isEmpty() || rounded.contains(visible))
        continue;
      const auto& r = rounded.rect();
      out.insert(
          out.end(),
          {px(r.left() - origin.x),
           px(r.top() - origin.y),
           px(r.right() - origin.x),
           px(r.bottom() - origin.y)});
      for (auto corner :
           {SkRRect::kUpperLeft_Corner,
            SkRRect::kUpperRight_Corner,
            SkRRect::kLowerRight_Corner,
            SkRRect::kLowerLeft_Corner}) {
        const auto radii = rounded.radii(corner);
        out.push_back(px(radii.x()));
        out.push_back(px(radii.y()));
      }
      ++out[countIndex];
    }
  }
  if (n.geometryChildren.empty())
    return;
  if (hostsChildrenSeparately(v)) {
    // The native parent positions each host. Its descendants use host-local
    // bounds.
    for (Tag pageTag : n.geometryChildren) {
      const auto& page = nodes.at(pageTag);
      if (page.portal && !includePortals)
        continue;
      const auto size = page.view.layoutMetrics.frame.size;
      std::vector<SkRRect> pageClips;
      for (Tag child : page.geometryChildren) {
        collectGeometry(
            nodes,
            child,
            {},
            {},
            SkRect::MakeWH(size.width, size.height),
            pageClips,
            true,
            density,
            includePortals,
            out);
      }
    }
    return;
  }
  auto props = dynamic_cast<const ViewProps*>(v.props.get());
  if (v.layoutMetrics.displayType == DisplayType::None ||
      ((isScroll(v) || (props && clipsContent(*props))) &&
       !clip.intersect(bounds))) {
    clip.setEmpty();
  }
  bool pushed = false;
  if (scene && props && clipsContent(*props) && !clip.isEmpty()) {
    auto rounded = roundedClip(bounds, *props, v.layoutMetrics);
    if (!rounded.isRect()) {
      roundedClips.push_back(rounded);
      pushed = true;
    }
  }
  if (!scene)
    nativeOrigin = origin;
  if (isScroll(v))
    origin -= scrollOffset(v, n.offset);
  for (Tag child : n.geometryChildren) {
    collectGeometry(
        nodes,
        child,
        origin,
        nativeOrigin,
        clip,
        roundedClips,
        scene,
        density,
        includePortals,
        out);
  }
  if (pushed)
    roundedClips.pop_back();
}

template <typename Nodes>
void appendHostGeometry(
    const Nodes& nodes,
    SurfaceId id,
    Tag host,
    float density,
    bool includePortals,
    std::vector<int32_t>& result) {
  const auto& node = nodes.at(host);
  const auto size = node.view.layoutMetrics.frame.size;
  const SkRect clip = host == id
      ? SkRect::MakeLTRB(
            -SK_ScalarMax, -SK_ScalarMax, SK_ScalarMax, SK_ScalarMax)
      : SkRect::MakeWH(size.width, size.height);
  std::vector<SkRRect> roundedClips;
  for (Tag child : node.geometryChildren) {
    collectGeometry(
        nodes,
        child,
        {},
        {},
        clip,
        roundedClips,
        true,
        density,
        includePortals,
        result);
  }
}
} // namespace facebook::react::skia
