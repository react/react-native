/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include <react/renderer/components/image/ImageShadowNode.h>
#include <react/renderer/components/view/ViewProps.h>
#include "../../SkiaCanvas.h"
#include "SkiaColor.h"
#include "SkiaViewGeometry.h"
#include "include/core/SkBlendMode.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkColorFilter.h"
#include "include/core/SkImage.h"
#include "include/core/SkPath.h"
#include "include/core/SkShader.h"
#include "include/core/SkBlurTypes.h"
#include "include/core/SkMaskFilter.h"
#include "include/core/SkPaint.h"
#include <algorithm>
#include <optional>

namespace facebook::react::skia {
inline bool isImage(const ShadowView& view) {
  return view.componentHandle == ImageShadowNode::Handle();
}

inline const ConcreteState<CanvasState>* canvasState(const ShadowView& view) {
  return dynamic_cast<const ConcreteState<CanvasState>*>(view.state.get());
}

// An opaque rounded background supplies a stable shadow outline on both
// platforms.
inline std::optional<SkPaint> outlineShadow(const ViewProps& props) {
  if (!(props.shadowOpacity > 0) || props.getClipsContentToBounds() ||
      SkColorGetA(toSkColor(props.backgroundColor, SK_ColorTRANSPARENT)) != 255)
    return std::nullopt;
  auto tint = toSkColor(props.shadowColor, SK_ColorBLACK, props.shadowOpacity);
  if (!SkColorGetA(tint))
    return std::nullopt;
  SkPaint brush;
  brush.setColor(tint);
  brush.setAntiAlias(true);
  if (props.shadowRadius > 0)
    brush.setMaskFilter(
        SkMaskFilter::MakeBlur(kNormal_SkBlurStyle, props.shadowRadius));
  return brush;
}

inline bool extendShadowBounds(const ViewProps& props, SkRect& bounds) {
  auto shadow = outlineShadow(props);
  if (!shadow)
    return false;
  auto caster =
      bounds.makeOffset(props.shadowOffset.width, props.shadowOffset.height);
  SkRect blurred;
  bounds.join(shadow->computeFastBounds(caster, &blurred));
  return true;
}

// Leaves the content clip on the canvas for subsequent node painting.
inline void paintViewDecoration(
    SkCanvas& canvas,
    const SkRect& rect,
    const ViewProps& props,
    const LayoutMetrics& metrics,
    bool image,
    bool sceneNode) {
  const bool clips = clipsContent(props) || image;
  const auto border = props.resolveBorderMetrics(metrics);
  const auto& widths = border.borderWidths;
  const bool hasBorder = sceneNode &&
      (widths.top > 0 || widths.bottom > 0 || widths.left > 0 ||
       widths.right > 0);
  if (props.backgroundColor || clips || hasBorder) {
    const auto corners = borderCorners(border.borderRadii);
    SkRRect rounded;
    rounded.setRectRadii(rect, corners.data());
    if (auto shadow = outlineShadow(props)) {
      auto caster = rounded.makeOffset(
          props.shadowOffset.width, props.shadowOffset.height);
      canvas.drawRRect(caster, *shadow);
    }
    if (props.backgroundColor) {
      SkPaint brush;
      brush.setAntiAlias(true);
      brush.setColor(toSkColor(props.backgroundColor, SK_ColorTRANSPARENT));
      canvas.drawRRect(rounded, brush);
    }
    if (hasBorder) {
      // Split the rounded border into sides along the corner diagonals.
      SkAutoCanvasRestore borderScope(&canvas, true);
      canvas.clipRRect(rounded, true);
      auto inner = SkRect::MakeLTRB(
          widths.left,
          widths.top,
          rect.right() - widths.right,
          rect.bottom() - widths.bottom);
      if (!inner.isEmpty()) {
        SkVector inside[4];
        Float dx[] = {widths.left, widths.right, widths.right, widths.left};
        Float dy[] = {widths.top, widths.top, widths.bottom, widths.bottom};
        for (int j = 0; j < 4; ++j) {
          inside[j].set(
              std::max<Float>(0, corners[j].x() - dx[j]),
              std::max<Float>(0, corners[j].y() - dy[j]));
        }
        SkRRect hole;
        hole.setRectRadii(inner, inside);
        canvas.clipRRect(hole, SkClipOp::kDifference, true);
      }
      const auto& colors = border.borderColors;
      if (colors.isUniform()) {
        canvas.drawColor(toSkColor(colors.top, SK_ColorBLACK));
      } else {
        SkPoint outer[4], inset[4];
        rect.toQuad(outer);
        inner.toQuad(inset);
        SkColor sides[] = {
            toSkColor(colors.top, SK_ColorBLACK),
            toSkColor(colors.right, SK_ColorBLACK),
            toSkColor(colors.bottom, SK_ColorBLACK),
            toSkColor(colors.left, SK_ColorBLACK)};
        SkPaint brush;
        for (int j = 0; j < 4; ++j) {
          int next = (j + 1) % 4;
          SkPoint side[] = {outer[j], outer[next], inset[next], inset[j]};
          brush.setColor(sides[j]);
          canvas.drawPath(SkPath::Polygon(side, true), brush);
        }
      }
    }
    if (clips) {
      if (rounded.isRect()) {
        canvas.clipRect(rect);
      } else {
        canvas.clipRRect(rounded, true);
      }
    }
  }
}

inline void paintImage(
    SkCanvas& canvas,
    const SkRect& rect,
    const sk_sp<SkImage>& image,
    const ImageProps& imageProps,
    float intrinsicScale) {
  const auto mode = imageProps.resizeMode;
  SkAutoCanvasRestore imageScope(&canvas, true);
  canvas.clipRect(rect);
  auto dst = rect;
  if (mode != ImageResizeMode::Stretch && mode != ImageResizeMode::Repeat) {
    const float sx = rect.width() / image->width();
    const float sy = rect.height() / image->height();
    float scale = mode == ImageResizeMode::Cover ? std::max(sx, sy)
                                                 : std::min(sx, sy);
    if (mode == ImageResizeMode::Center || mode == ImageResizeMode::None) {
#ifdef __ANDROID__
      // Fresco CENTER_INSIDE / StartInside shrink but never enlarge pixels.
      scale = std::min(scale, intrinsicScale);
#else
      // UIKit Center / TopLeft position the delivered UIImage without
      // another resize; oversized content is clipped to the image view.
      scale = intrinsicScale;
#endif
    }
    const float w = image->width() * scale, h = image->height() * scale;
    const bool topLeft = mode == ImageResizeMode::None;
    dst = SkRect::MakeXYWH(
        topLeft ? 0 : (rect.width() - w) / 2,
        topLeft ? 0 : (rect.height() - h) / 2,
        w,
        h);
  }
  SkPaint imagePaint;
  if (imageProps.tintColor) {
    imagePaint.setColorFilter(
        SkColorFilters::Blend(
            toSkColor(*imageProps.tintColor, SK_ColorTRANSPARENT),
            SkBlendMode::kSrcIn));
  }
  if (mode == ImageResizeMode::Repeat) {
#ifdef __ANDROID__
    // Match native ScaleTypeStartInside in physical pixels, then map into
    // Fabric layout points. Never enlarge a decoded bitmap.
    const float tileScale = std::min(
        {intrinsicScale,
         rect.width() / image->width(),
         rect.height() / image->height()});
#else
    // UIKit tiles the decoded UIImage at its intrinsic point size. The
    // loader may already have downsampled it; do not shrink it again here.
    const float tileScale = intrinsicScale;
#endif
    imagePaint.setShader(image->makeShader(
        SkTileMode::kRepeat,
        SkTileMode::kRepeat,
        SkSamplingOptions(SkFilterMode::kLinear),
        SkMatrix::Scale(tileScale, tileScale)));
    canvas.drawRect(rect, imagePaint);
  } else {
    canvas.drawImageRect(
        image, dst, SkSamplingOptions(SkFilterMode::kLinear), &imagePaint);
  }
}
} // namespace facebook::react::skia
