/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include <react/renderer/components/scrollview/ScrollViewShadowNode.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/mounting/ShadowView.h>
#include "include/core/SkMatrix.h"
#include "include/core/SkRRect.h"
#include <array>
#include <cmath>
#include <cstring>
#include <optional>
#include <string_view>
#include <vector>

namespace facebook::react::skia {
inline bool isScroll(const ShadowView& v) {
  return v.componentHandle == ScrollViewShadowNode::Handle();
}

inline bool horizontalScrollAxis(const ViewProps& props) {
  const auto direction = props.yogaStyle.flexDirection();
  return direction == yoga::FlexDirection::Row ||
      direction == yoga::FlexDirection::RowReverse;
}

// The pager mounts pages in native holders. Modal children belong to a separate
// window.
inline bool hostsChildrenSeparately(const ShadowView& view) {
  if (view.traits.check(ShadowNodeTraits::Trait::HostsChildrenSeparately))
    return true;
  // Preserve interoperability with components built before this trait existed.
  const std::string_view name = view.componentName ? view.componentName : "";
  return name == "RNCViewPager" || name == "ModalHostView" ||
      name == "RCTModalHostView";
}

inline Size contentSize(const ShadowView& v) {
  if (!v.state)
    return {};
  return static_cast<const ScrollViewShadowNode::ConcreteState&>(*v.state)
      .getData()
      .getContentSize();
}

inline bool clipsContent(const ViewProps& props) {
  return props.getClipsContentToBounds() || !props.filter.empty();
}

inline Point scrollOffset(const ShadowView& view, Float offset) {
  const auto& props = static_cast<const ScrollViewProps&>(*view.props);
  return horizontalScrollAxis(props) ? Point{offset, 0} : Point{0, offset};
}

inline Float maxScrollOffset(const ShadowView& view) {
  const auto content = contentSize(view);
  const auto viewport = view.layoutMetrics.frame.size;
  const auto& props = static_cast<const ScrollViewProps&>(*view.props);
  return std::max(
      Float{0}, horizontalScrollAxis(props) ? content.width - viewport.width
                                           : content.height - viewport.height);
}

template <typename Scalar>
inline SkMatrix projectTransform(const Scalar* m) {
  return SkMatrix::MakeAll(
      m[0], m[4], m[12], m[1], m[5], m[13], m[3], m[7], m[15]);
}

// Painting and hit testing share the same parent-relative transform.
inline SkMatrix localMatrix(
    const ShadowView& view,
    const std::optional<SkMatrix>& animatedMatrix) {
  const auto& frame = view.layoutMetrics.frame;
  auto matrix = SkMatrix::Translate(frame.origin.x, frame.origin.y);
  if (auto props = dynamic_cast<const ViewProps*>(view.props.get())) {
    const auto transform = animatedMatrix
        ? *animatedMatrix
        : projectTransform(props->resolveTransform(view.layoutMetrics).matrix.data());
    matrix.preTranslate(frame.size.width / 2, frame.size.height / 2);
    matrix.preConcat(transform);
    matrix.preTranslate(-frame.size.width / 2, -frame.size.height / 2);
  }
  return matrix;
}

// One record per logical ancestor, from the touched leaf to its surface host.
inline void appendGestureTarget(
    std::vector<int32_t>* path,
    Tag tag,
    const Size& size,
    SkMatrix pageToLocal,
    float density) {
  if (!path)
    return;
  path->push_back(tag);
  path->push_back(static_cast<int32_t>(std::round(size.width * density)));
  path->push_back(static_cast<int32_t>(std::round(size.height * density)));
  pageToLocal.preScale(1 / density, 1 / density);
  pageToLocal.postScale(density, density);
  SkScalar values[9];
  pageToLocal.get9(values);
  for (float value : values) {
    int32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    path->push_back(bits);
  }
}

inline std::array<SkVector, 4> borderCorners(const BorderRadii& radii) {
  return {{
      SkVector::Make(radii.topLeft.horizontal, radii.topLeft.vertical),
      SkVector::Make(radii.topRight.horizontal, radii.topRight.vertical),
      SkVector::Make(radii.bottomRight.horizontal, radii.bottomRight.vertical),
      SkVector::Make(radii.bottomLeft.horizontal, radii.bottomLeft.vertical),
  }};
}

inline SkRRect roundedClip(
    const SkRect& bounds,
    const ViewProps& props,
    const LayoutMetrics& metrics) {
  const auto corners = borderCorners(props.resolveBorderMetrics(metrics).borderRadii);
  SkRRect rounded;
  rounded.setRectRadii(bounds, corners.data());
  return rounded;
}
} // namespace facebook::react::skia
