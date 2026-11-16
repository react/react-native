/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "AnimatedPropsBuilder.h"
#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/components/view/BoxShadowPropsConversions.h>
#include <react/renderer/components/view/FilterPropsConversions.h>
#include <react/renderer/components/view/ViewPropsBinaryConversions.h>
#include "BinaryAnimatedProps.h"
#endif

namespace facebook::react {

void AnimatedPropsBuilder::setOpacity(Float value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::Opacity, value);
    return;
  }
#endif
  set<Float>(OPACITY, value);
}

void AnimatedPropsBuilder::setWidth(yoga::Style::SizeLength value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::Width, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Style::SizeLength>(WIDTH, value);
}

void AnimatedPropsBuilder::setHeight(yoga::Style::SizeLength value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::Height, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Style::SizeLength>(HEIGHT, value);
}

void AnimatedPropsBuilder::setBorderRadii(CascadedBorderRadii& value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeRadius(writer, ViewPropId::BorderRadius, value.all);
    writeRadius(writer, ViewPropId::BorderTopLeftRadius, value.topLeft);
    writeRadius(writer, ViewPropId::BorderTopRightRadius, value.topRight);
    writeRadius(writer, ViewPropId::BorderBottomRightRadius, value.bottomRight);
    writeRadius(writer, ViewPropId::BorderBottomLeftRadius, value.bottomLeft);
    writeRadius(writer, ViewPropId::BorderTopStartRadius, value.topStart);
    writeRadius(writer, ViewPropId::BorderTopEndRadius, value.topEnd);
    writeRadius(writer, ViewPropId::BorderBottomStartRadius, value.bottomStart);
    writeRadius(writer, ViewPropId::BorderBottomEndRadius, value.bottomEnd);
    writeRadius(writer, ViewPropId::BorderEndEndRadius, value.endEnd);
    writeRadius(writer, ViewPropId::BorderEndStartRadius, value.endStart);
    writeRadius(writer, ViewPropId::BorderStartEndRadius, value.startEnd);
    writeRadius(writer, ViewPropId::BorderStartStartRadius, value.startStart);
    return;
  }
#endif
  set<CascadedBorderRadii>(BORDER_RADII, value);
}

void AnimatedPropsBuilder::setBorderWidth(
    CascadedRectangleEdges<yoga::StyleLength>& value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    if (value.left) {
      writeYogaValue(writer, ViewPropId::BorderLeftWidth, *value.left);
    }
    if (value.top) {
      writeYogaValue(writer, ViewPropId::BorderTopWidth, *value.top);
    }
    if (value.right) {
      writeYogaValue(writer, ViewPropId::BorderRightWidth, *value.right);
    }
    if (value.bottom) {
      writeYogaValue(writer, ViewPropId::BorderBottomWidth, *value.bottom);
    }
    if (value.start) {
      writeYogaValue(writer, ViewPropId::BorderStartWidth, *value.start);
    }
    if (value.end) {
      writeYogaValue(writer, ViewPropId::BorderEndWidth, *value.end);
    }
    if (value.horizontal) {
      writeYogaValue(
          writer, ViewPropId::BorderHorizontalWidth, *value.horizontal);
    }
    if (value.vertical) {
      writeYogaValue(writer, ViewPropId::BorderVerticalWidth, *value.vertical);
    }
    if (value.all) {
      writeYogaValue(writer, ViewPropId::BorderWidth, *value.all);
    }
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<CascadedRectangleEdges<yoga::StyleLength>>(BORDER_WIDTH, value);
}

void AnimatedPropsBuilder::setBorderColor(CascadedBorderColors& value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeColor(writer, ViewPropId::BorderColor, value.all);
    writeColor(writer, ViewPropId::BorderLeftColor, value.left);
    writeColor(writer, ViewPropId::BorderRightColor, value.right);
    writeColor(writer, ViewPropId::BorderTopColor, value.top);
    writeColor(writer, ViewPropId::BorderBottomColor, value.bottom);
    writeColor(writer, ViewPropId::BorderEndColor, value.end);
    writeColor(writer, ViewPropId::BorderStartColor, value.start);
    writeColor(writer, ViewPropId::BorderBlockColor, value.block);
    writeColor(writer, ViewPropId::BorderBlockEndColor, value.blockEnd);
    writeColor(writer, ViewPropId::BorderBlockStartColor, value.blockStart);
    writeColor(writer, ViewPropId::BorderHorizontalColor, value.horizontal);
    writeColor(writer, ViewPropId::BorderVerticalColor, value.vertical);
    return;
  }
#endif
  set<CascadedBorderColors>(BORDER_COLOR, value);
}

void AnimatedPropsBuilder::setMargin(
    CascadedRectangleEdges<yoga::StyleLength>& value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    if (value.left) {
      writeYogaValue(writer, ViewPropId::MarginLeft, *value.left);
    }
    if (value.top) {
      writeYogaValue(writer, ViewPropId::MarginTop, *value.top);
    }
    if (value.right) {
      writeYogaValue(writer, ViewPropId::MarginRight, *value.right);
    }
    if (value.bottom) {
      writeYogaValue(writer, ViewPropId::MarginBottom, *value.bottom);
    }
    if (value.start) {
      writeYogaValue(writer, ViewPropId::MarginStart, *value.start);
    }
    if (value.end) {
      writeYogaValue(writer, ViewPropId::MarginEnd, *value.end);
    }
    if (value.horizontal) {
      writeYogaValue(writer, ViewPropId::MarginHorizontal, *value.horizontal);
    }
    if (value.vertical) {
      writeYogaValue(writer, ViewPropId::MarginVertical, *value.vertical);
    }
    if (value.all) {
      writeYogaValue(writer, ViewPropId::Margin, *value.all);
    }
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<CascadedRectangleEdges<yoga::StyleLength>>(MARGIN, value);
}

void AnimatedPropsBuilder::setPadding(
    CascadedRectangleEdges<yoga::StyleLength>& value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    if (value.left) {
      writeYogaValue(writer, ViewPropId::PaddingLeft, *value.left);
    }
    if (value.top) {
      writeYogaValue(writer, ViewPropId::PaddingTop, *value.top);
    }
    if (value.right) {
      writeYogaValue(writer, ViewPropId::PaddingRight, *value.right);
    }
    if (value.bottom) {
      writeYogaValue(writer, ViewPropId::PaddingBottom, *value.bottom);
    }
    if (value.start) {
      writeYogaValue(writer, ViewPropId::PaddingStart, *value.start);
    }
    if (value.end) {
      writeYogaValue(writer, ViewPropId::PaddingEnd, *value.end);
    }
    if (value.horizontal) {
      writeYogaValue(writer, ViewPropId::PaddingHorizontal, *value.horizontal);
    }
    if (value.vertical) {
      writeYogaValue(writer, ViewPropId::PaddingVertical, *value.vertical);
    }
    if (value.all) {
      writeYogaValue(writer, ViewPropId::Padding, *value.all);
    }
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<CascadedRectangleEdges<yoga::StyleLength>>(PADDING, value);
}

void AnimatedPropsBuilder::setPosition(
    CascadedRectangleEdges<yoga::StyleLength>& value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    if (value.left) {
      writeYogaValue(writer, ViewPropId::Left, *value.left);
    }
    if (value.top) {
      writeYogaValue(writer, ViewPropId::Top, *value.top);
    }
    if (value.right) {
      writeYogaValue(writer, ViewPropId::Right, *value.right);
    }
    if (value.bottom) {
      writeYogaValue(writer, ViewPropId::Bottom, *value.bottom);
    }
    if (value.start) {
      writeYogaValue(writer, ViewPropId::Start, *value.start);
    }
    if (value.end) {
      writeYogaValue(writer, ViewPropId::End, *value.end);
    }
    if (value.horizontal) {
      writeYogaValue(writer, ViewPropId::InsetInline, *value.horizontal);
    }
    if (value.vertical) {
      writeYogaValue(writer, ViewPropId::InsetBlock, *value.vertical);
    }
    if (value.all) {
      writeYogaValue(writer, ViewPropId::Inset, *value.all);
    }
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<CascadedRectangleEdges<yoga::StyleLength>>(POSITION, value);
}

void AnimatedPropsBuilder::setFlex(yoga::FloatOptional value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::Flex, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::FloatOptional>(FLEX, value);
}

void AnimatedPropsBuilder::setTransform(const Transform& t) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::Transform, TransformOperations{t});
    return;
  }
#endif
  set<Transform>(TRANSFORM, t);
}

void AnimatedPropsBuilder::setTransformOrigin(const TransformOrigin& value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::TransformOrigin, value);
    return;
  }
#endif
  set<TransformOrigin>(TRANSFORM_ORIGIN, value);
}

void AnimatedPropsBuilder::setBackgroundColor(SharedColor value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::BackgroundColor, *value);
    return;
  }
#endif
  set<SharedColor>(BACKGROUND_COLOR, value);
}

void AnimatedPropsBuilder::setShadowColor(SharedColor value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeShadowColor(writer, ViewPropId::ShadowColor, value);
    return;
  }
#endif
  set<SharedColor>(SHADOW_COLOR, value);
}

void AnimatedPropsBuilder::setShadowOpacity(Float value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::ShadowOpacity, value);
    return;
  }
#endif
  set<Float>(SHADOW_OPACITY, value);
}

void AnimatedPropsBuilder::setShadowRadius(Float value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::ShadowRadius, value);
    return;
  }
#endif
  set<Float>(SHADOW_RADIUS, value);
}

void AnimatedPropsBuilder::setShadowOffset(Size value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::ShadowOffset, value);
    return;
  }
#endif
  set<Size>(SHADOW_OFFSET, value);
}

void AnimatedPropsBuilder::setFilter(const std::vector<FilterFunction>& value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::Filter, value);
    return;
  }
#endif
  set<std::vector<FilterFunction>>(FILTER, std::move(value));
}

void AnimatedPropsBuilder::setOutlineColor(SharedColor value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::OutlineColor, *value);
    return;
  }
#endif
  set<SharedColor>(OUTLINE_COLOR, value);
}

void AnimatedPropsBuilder::setOutlineOffset(Float value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::OutlineOffset, value);
    return;
  }
#endif
  set<Float>(OUTLINE_OFFSET, value);
}

void AnimatedPropsBuilder::setOutlineStyle(OutlineStyle value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::OutlineStyle, value);
    return;
  }
#endif
  set<OutlineStyle>(OUTLINE_STYLE, value);
}

void AnimatedPropsBuilder::setOutlineWidth(Float value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::OutlineWidth, value);
    return;
  }
#endif
  set<Float>(OUTLINE_WIDTH, value);
}

void AnimatedPropsBuilder::setAlignContent(yoga::Align value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::AlignContent, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Align>(ALIGN_CONTENT, value);
}

void AnimatedPropsBuilder::setAlignItems(yoga::Align value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::AlignItems, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Align>(ALIGN_ITEMS, value);
}

void AnimatedPropsBuilder::setAlignSelf(yoga::Align value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::AlignSelf, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Align>(ALIGN_SELF, value);
}

void AnimatedPropsBuilder::setAspectRatio(yoga::FloatOptional value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::AspectRatio, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::FloatOptional>(ASPECT_RATIO, value);
}

void AnimatedPropsBuilder::setBoxSizing(yoga::BoxSizing value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::BoxSizing, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::BoxSizing>(BOX_SIZING, value);
}

void AnimatedPropsBuilder::setDisplay(yoga::Display value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::Display, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Display>(DISPLAY, value);
}

void AnimatedPropsBuilder::setFlexBasis(yoga::Style::SizeLength value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::FlexBasis, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Style::SizeLength>(FLEX_BASIS, value);
}

void AnimatedPropsBuilder::setFlexDirection(yoga::FlexDirection value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::FlexDirection, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::FlexDirection>(FLEX_DIRECTION, value);
}

void AnimatedPropsBuilder::setRowGap(yoga::Style::Length value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::RowGap, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Style::Length>(ROW_GAP, value);
}

void AnimatedPropsBuilder::setColumnGap(yoga::Style::Length value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::ColumnGap, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Style::Length>(COLUMN_GAP, value);
}

void AnimatedPropsBuilder::setFlexGrow(yoga::FloatOptional value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::FlexGrow, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::FloatOptional>(FLEX_GROW, value);
}

void AnimatedPropsBuilder::setFlexShrink(yoga::FloatOptional value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::FlexShrink, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::FloatOptional>(FLEX_SHRINK, value);
}

void AnimatedPropsBuilder::setFlexWrap(yoga::Wrap value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::FlexWrap, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Wrap>(FLEX_WRAP, value);
}

void AnimatedPropsBuilder::setJustifyContent(yoga::Justify value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::JustifyContent, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Justify>(JUSTIFY_CONTENT, value);
}

void AnimatedPropsBuilder::setMaxHeight(yoga::Style::SizeLength value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::MaxHeight, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Style::SizeLength>(MAX_HEIGHT, value);
}

void AnimatedPropsBuilder::setMaxWidth(yoga::Style::SizeLength value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::MaxWidth, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Style::SizeLength>(MAX_WIDTH, value);
}

void AnimatedPropsBuilder::setMinHeight(yoga::Style::SizeLength value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::MinHeight, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Style::SizeLength>(MIN_HEIGHT, value);
}

void AnimatedPropsBuilder::setMinWidth(yoga::Style::SizeLength value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::MinWidth, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Style::SizeLength>(MIN_WIDTH, value);
}

void AnimatedPropsBuilder::setOverflow(yoga::Overflow value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::StyleOverflow, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Overflow>(STYLE_OVERFLOW, value);
}

void AnimatedPropsBuilder::setPositionType(yoga::PositionType value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writeYogaValue(writer, ViewPropId::PositionType, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::PositionType>(POSITION_TYPE, value);
}

void AnimatedPropsBuilder::setZIndex(std::optional<int> value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::ZIndex, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<std::optional<int>>(Z_INDEX, value);
}

void AnimatedPropsBuilder::setDirection(yoga::Direction value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::Direction, value);
    recordsHaveLayoutUpdates = true;
    return;
  }
#endif
  set<yoga::Direction>(DIRECTION, value);
}

void AnimatedPropsBuilder::setBorderCurves(CascadedBorderCurves& value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::BorderCurve, value.all);
    writer.setEnum(ViewPropId::BorderTopLeftCurve, value.topLeft);
    writer.setEnum(ViewPropId::BorderTopRightCurve, value.topRight);
    writer.setEnum(ViewPropId::BorderBottomRightCurve, value.bottomRight);
    writer.setEnum(ViewPropId::BorderBottomLeftCurve, value.bottomLeft);
    writer.setEnum(ViewPropId::BorderTopStartCurve, value.topStart);
    writer.setEnum(ViewPropId::BorderTopEndCurve, value.topEnd);
    writer.setEnum(ViewPropId::BorderBottomStartCurve, value.bottomStart);
    writer.setEnum(ViewPropId::BorderBottomEndCurve, value.bottomEnd);
    writer.setEnum(ViewPropId::BorderEndEndCurve, value.endEnd);
    writer.setEnum(ViewPropId::BorderEndStartCurve, value.endStart);
    writer.setEnum(ViewPropId::BorderStartEndCurve, value.startEnd);
    writer.setEnum(ViewPropId::BorderStartStartCurve, value.startStart);
    return;
  }
#endif
  set<CascadedBorderCurves>(BORDER_CURVES, value);
}

void AnimatedPropsBuilder::setBorderStyles(CascadedBorderStyles& value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::BorderStyle, value.all);
    writer.setEnum(ViewPropId::BorderLeftStyle, value.left);
    writer.setEnum(ViewPropId::BorderRightStyle, value.right);
    writer.setEnum(ViewPropId::BorderTopStyle, value.top);
    writer.setEnum(ViewPropId::BorderBottomStyle, value.bottom);
    writer.setEnum(ViewPropId::BorderEndStyle, value.end);
    writer.setEnum(ViewPropId::BorderStartStyle, value.start);
    writer.setEnum(ViewPropId::BorderBlockStyle, value.block);
    writer.setEnum(ViewPropId::BorderBlockEndStyle, value.blockEnd);
    writer.setEnum(ViewPropId::BorderBlockStartStyle, value.blockStart);
    writer.setEnum(ViewPropId::BorderHorizontalStyle, value.horizontal);
    writer.setEnum(ViewPropId::BorderVerticalStyle, value.vertical);
    return;
  }
#endif
  set<CascadedBorderStyles>(BORDER_STYLES, value);
}

void AnimatedPropsBuilder::setPointerEvents(PointerEventsMode value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::PointerEvents, value);
    return;
  }
#endif
  set<PointerEventsMode>(POINTER_EVENTS, value);
}

void AnimatedPropsBuilder::setIsolation(Isolation value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::Isolation, value);
    return;
  }
#endif
  set<Isolation>(ISOLATION, value);
}

void AnimatedPropsBuilder::setCursor(Cursor value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::Cursor, value);
    return;
  }
#endif
  set<Cursor>(CURSOR, value);
}

void AnimatedPropsBuilder::setBoxShadow(const std::vector<BoxShadow>& value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::BoxShadow, value);
    return;
  }
#endif
  set<std::vector<BoxShadow>>(BOX_SHADOW, value);
}

void AnimatedPropsBuilder::setMixBlendMode(BlendMode value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::MixBlendMode, value);
    return;
  }
#endif
  set<BlendMode>(MIX_BLEND_MODE, value);
}

void AnimatedPropsBuilder::setBackfaceVisibility(BackfaceVisibility value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    BinaryPropsWriter writer{records};
    writer.setEnum(ViewPropId::BackfaceVisibility, value);
    return;
  }
#endif
  set<BackfaceVisibility>(BACKFACE_VISIBILITY, value);
}

void AnimatedPropsBuilder::setText(std::string value) {
  text = std::move(value);
}

void AnimatedPropsBuilder::storeDynamic(folly::dynamic& d) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps() && encodeBinaryAnimatedProps(records, d)) {
    return;
  }
#endif
  rawProps = std::make_unique<RawProps>(std::move(d));
}

void AnimatedPropsBuilder::storeJSI(jsi::Runtime& runtime, jsi::Value& value) {
#ifdef RN_SERIALIZABLE_STATE
  if (useBinaryAnimatedProps()) {
    auto dynamic = jsi::dynamicFromValue(runtime, value);
    if (encodeBinaryAnimatedProps(records, dynamic)) {
      return;
    }
  }
#endif
  rawProps = std::make_unique<RawProps>(runtime, value);
}

AnimatedProps AnimatedPropsBuilder::get() {
#ifdef RN_SERIALIZABLE_STATE
  if (!records.empty()) {
    auto dynamic = rawProps ? rawProps->toDynamic() : folly::dynamic::object();
    auto decoded = decodeBinaryAnimatedProps(records);
    for (const auto& [name, value] : decoded.items())
      dynamic[name] = value;
    rawProps = std::make_unique<RawProps>(std::move(dynamic));
    records.clear();
  }
  recordsHaveLayoutUpdates = false;
#endif
  return AnimatedProps{
      std::move(props), std::move(rawProps), std::exchange(text, std::nullopt)};
}

void AnimatedPropsBuilder::addMutation(
    AnimationMutations& mutations,
    Tag tag,
    std::shared_ptr<const ShadowNodeFamily> family,
    bool hasLayoutUpdates) {
#ifdef RN_SERIALIZABLE_STATE
  hasLayoutUpdates |= std::exchange(recordsHaveLayoutUpdates, false);
  if (!records.empty() && !rawProps) {
    mutations.records.push_back(
        {.tag = tag,
         .family = family,
         .records = std::exchange(records, {}),
         .hasLayoutUpdates = hasLayoutUpdates});
    if (props.empty() && !text)
      return;
  }
#endif
  mutations.batch.push_back(
      {.tag = tag,
       .family = std::move(family),
       .props = get(),
       .hasLayoutUpdates = hasLayoutUpdates});
}

} // namespace facebook::react
