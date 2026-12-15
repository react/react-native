/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "BaseViewProps.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include <react/renderer/components/view/BackgroundImagePropsConversions.h>
#include <react/renderer/components/view/BoxShadowPropsConversions.h>
#include <react/renderer/components/view/FilterPropsConversions.h>
#include <react/renderer/components/view/conversions.h>
#include <react/renderer/components/view/primitives.h>
#include <react/renderer/components/view/propsConversions.h>
#include <react/renderer/core/graphicsConversions.h>
#include <react/renderer/core/propsConversions.h>
#include <react/renderer/css/CSSCornerShape.h>
#include <react/renderer/debug/debugStringConvertibleUtils.h>
#include <react/renderer/graphics/CornerShape.h>
#include <react/renderer/graphics/ValueUnit.h>

namespace facebook::react {

namespace {

using SharedCornerShapes = std::shared_ptr<const CornerShapeDeclarations>;

std::optional<float> readSuperellipse(const RawValue& value) {
  using Object = std::unordered_map<std::string, RawValue>;
  if (!value.hasType<Object>()) {
    return {};
  }
  const auto object = static_cast<Object>(value);
  auto it = object.find("superellipse");
  if (it == object.end() || !it->second.hasType<float>()) {
    return {};
  }
  const auto k = static_cast<float>(it->second);
  return std::isnan(k) ? std::nullopt : std::optional{k};
}

CornerShapeDeclarations::Value readCornerShape(
    const RawValue& value,
    size_t index) {
  if (value.hasType<std::string>()) {
    return static_cast<std::string>(value);
  }
  if (value.hasType<std::vector<RawValue>>()) {
    const auto entries = static_cast<std::vector<RawValue>>(value);
    if (entries.empty() ||
        entries.size() > CornerShapeDeclarations::limit(index)) {
      return {};
    }
    CornerShapeParameters parameters{};
    for (size_t i = 0; i < entries.size(); ++i) {
      auto k = readSuperellipse(entries[i]);
      if (!k) {
        return {};
      }
      parameters[i] = *k;
    }
    return expandCornerShape(parameters, entries.size());
  }
  if (auto k = readSuperellipse(value)) {
    return CornerShapeParameters{*k, *k, *k, *k};
  }
  return {};
}

SharedCornerShapes updateCornerShape(
    const SharedCornerShapes& source,
    size_t index,
    const RawValue& value) {
  auto declaration = readCornerShape(value, index);
  if (source ? source->values[index] == declaration
             : std::holds_alternative<std::monostate>(declaration)) {
    return source;
  }
  auto next = source ? std::make_shared<CornerShapeDeclarations>(*source)
                     : std::make_shared<CornerShapeDeclarations>();
  next->values[index] = std::move(declaration);
  if (std::all_of(next->values.begin(), next->values.end(), [](const auto& s) {
        return std::holds_alternative<std::monostate>(s);
      })) {
    return {};
  }
  return next;
}

SharedCornerShapes readCornerShapes(
    const RawProps& rawProps,
    SharedCornerShapes source) {
  const auto& names = CornerShapeDeclarations::names;
  for (size_t i = 0; i < names.size(); ++i) {
    if (const auto* value = rawProps.at(names[i])) {
      source = updateCornerShape(source, i, *value);
    }
  }
  return source;
}

std::array<float, 3> getTranslateForTransformOrigin(
    float viewWidth,
    float viewHeight,
    TransformOrigin transformOrigin) {
  float viewCenterX = viewWidth / 2;
  float viewCenterY = viewHeight / 2;

  std::array<float, 3> origin = {viewCenterX, viewCenterY, transformOrigin.z};

  for (size_t i = 0; i < transformOrigin.xy.size(); ++i) {
    auto& currentOrigin = transformOrigin.xy[i];
    if (currentOrigin.unit == UnitType::Point) {
      origin[i] = currentOrigin.value;
    } else if (currentOrigin.unit == UnitType::Percent) {
      origin[i] =
          ((i == 0) ? viewWidth : viewHeight) * currentOrigin.value / 100.0f;
    }
  }

  float newTranslateX = -viewCenterX + origin[0];
  float newTranslateY = -viewCenterY + origin[1];
  float newTranslateZ = origin[2];

  return std::array{newTranslateX, newTranslateY, newTranslateZ};
}

} // namespace

BaseViewProps::BaseViewProps(
    const PropsParserContext& context,
    const BaseViewProps& sourceProps,
    const RawProps& rawProps,
    const std::function<bool(const std::string&)>& filterObjectKeys)
    : YogaStylableProps(context, sourceProps, rawProps, filterObjectKeys),
      AccessibilityProps(context, sourceProps, rawProps),
      opacity(convertRawProp(
          context,
          rawProps,
          "opacity",
          sourceProps.opacity,
          (Float)1.0)),
      backgroundColor(convertRawProp(
          context,
          rawProps,
          "backgroundColor",
          sourceProps.backgroundColor,
          {})),
      borderRadii(convertRawProp(
          context,
          rawProps,
          CascadedRectangleCornersNames{
              .topLeft = "borderTopLeftRadius",
              .topRight = "borderTopRightRadius",
              .bottomLeft = "borderBottomLeftRadius",
              .bottomRight = "borderBottomRightRadius",
              .topStart = "borderTopStartRadius",
              .topEnd = "borderTopEndRadius",
              .bottomStart = "borderBottomStartRadius",
              .bottomEnd = "borderBottomEndRadius",
              .endEnd = "borderEndEndRadius",
              .endStart = "borderEndStartRadius",
              .startEnd = "borderStartEndRadius",
              .startStart = "borderStartStartRadius",
              .all = "borderRadius"},
          sourceProps.borderRadii,
          {})),
      cornerShapes(readCornerShapes(rawProps, sourceProps.cornerShapes)),
      borderColors(convertRawProp(
          context,
          rawProps,
          CascadedRectangleEdgesNames{
              .left = "borderLeftColor",
              .right = "borderRightColor",
              .top = "borderTopColor",
              .bottom = "borderBottomColor",
              .start = "borderStartColor",
              .end = "borderEndColor",
              .horizontal = "borderHorizontalColor",
              .vertical = "borderVerticalColor",
              .block = "borderBlockColor",
              .blockEnd = "borderBlockEndColor",
              .blockStart = "borderBlockStartColor",
              .inline_ = "borderInlineColor",
              .inlineEnd = "borderInlineEndColor",
              .inlineStart = "borderInlineStartColor",
              .all = "borderColor"},
          sourceProps.borderColors,
          {})),
      borderCurves(convertRawProp(
          context,
          rawProps,
          CascadedRectangleCornersNames{
              .topLeft = "borderTopLeftCurve",
              .topRight = "borderTopRightCurve",
              .bottomLeft = "borderBottomLeftCurve",
              .bottomRight = "borderBottomRightCurve",
              .topStart = "borderTopStartCurve",
              .topEnd = "borderTopEndCurve",
              .bottomStart = "borderBottomStartCurve",
              .bottomEnd = "borderBottomEndCurve",
              .endEnd = "borderEndEndCurve",
              .endStart = "borderEndStartCurve",
              .startEnd = "borderStartEndCurve",
              .startStart = "borderStartStartCurve",
              .all = "borderCurve"},
          sourceProps.borderCurves,
          {})),
      borderStyles(convertRawProp(
          context,
          rawProps,
          CascadedRectangleEdgesNames{
              .left = "borderLeftStyle",
              .right = "borderRightStyle",
              .top = "borderTopStyle",
              .bottom = "borderBottomStyle",
              .start = "borderStartStyle",
              .end = "borderEndStyle",
              .horizontal = "borderHorizontalStyle",
              .vertical = "borderVerticalStyle",
              .block = "borderBlockStyle",
              .blockEnd = "borderBlockEndStyle",
              .blockStart = "borderBlockStartStyle",
              .inline_ = "borderInlineStyle",
              .inlineEnd = "borderInlineEndStyle",
              .inlineStart = "borderInlineStartStyle",
              .all = "borderStyle"},
          sourceProps.borderStyles,
          {})),
      outlineColor(convertRawProp(
          context,
          rawProps,
          "outlineColor",
          sourceProps.outlineColor,
          {})),
      outlineOffset(convertRawProp(
          context,
          rawProps,
          "outlineOffset",
          sourceProps.outlineOffset,
          {})),
      outlineStyle(convertRawProp(
          context,
          rawProps,
          "outlineStyle",
          sourceProps.outlineStyle,
          {})),
      outlineWidth(convertRawProp(
          context,
          rawProps,
          "outlineWidth",
          sourceProps.outlineWidth,
          {})),
      shadowColor(convertRawProp(
          context,
          rawProps,
          "shadowColor",
          sourceProps.shadowColor,
          {})),
      shadowOffset(convertRawProp(
          context,
          rawProps,
          "shadowOffset",
          sourceProps.shadowOffset,
          Size{0, -3})),
      shadowOpacity(convertRawProp(
          context,
          rawProps,
          "shadowOpacity",
          sourceProps.shadowOpacity,
          {})),
      shadowRadius(convertRawProp(
          context,
          rawProps,
          "shadowRadius",
          sourceProps.shadowRadius,
          (Float)3)),
      cursor(
          convertRawProp(context, rawProps, "cursor", sourceProps.cursor, {})),
      boxShadow(convertRawProp(
          context,
          rawProps,
          "boxShadow",
          sourceProps.boxShadow,
          {})),
      filter(
          convertRawProp(context, rawProps, "filter", sourceProps.filter, {})),
      backgroundImage(convertRawProp(
          context,
          rawProps,
          "backgroundImage",
          convertRawProp(
              context,
              rawProps,
              "experimental_backgroundImage",
              sourceProps.backgroundImage,
              {}),
          {})),
      backgroundSize(convertRawProp(
          context,
          rawProps,
          "backgroundSize",
          convertRawProp(
              context,
              rawProps,
              "experimental_backgroundSize",
              sourceProps.backgroundSize,
              {}),
          {})),
      backgroundPosition(convertRawProp(
          context,
          rawProps,
          "backgroundPosition",
          convertRawProp(
              context,
              rawProps,
              "experimental_backgroundPosition",
              sourceProps.backgroundPosition,
              {}),
          {})),
      backgroundRepeat(convertRawProp(
          context,
          rawProps,
          "backgroundRepeat",
          convertRawProp(
              context,
              rawProps,
              "experimental_backgroundRepeat",
              sourceProps.backgroundRepeat,
              {}),
          {})),
      mixBlendMode(convertRawProp(
          context,
          rawProps,
          "mixBlendMode",
          sourceProps.mixBlendMode,
          {})),
      isolation(convertRawProp(
          context,
          rawProps,
          "isolation",
          sourceProps.isolation,
          {})),
      transform(convertRawProp(
          context,
          rawProps,
          "transform",
          sourceProps.transform,
          {})),
      transformOrigin(convertRawProp(
          context,
          rawProps,
          "transformOrigin",
          sourceProps.transformOrigin,
          {})),
      backfaceVisibility(convertRawProp(
          context,
          rawProps,
          "backfaceVisibility",
          sourceProps.backfaceVisibility,
          {})),
      shouldRasterize(convertRawProp(
          context,
          rawProps,
          "shouldRasterizeIOS",
          sourceProps.shouldRasterize,
          {})),
      zIndex(
          convertRawProp(context, rawProps, "zIndex", sourceProps.zIndex, {})),
      pointerEvents(convertRawProp(
          context,
          rawProps,
          "pointerEvents",
          sourceProps.pointerEvents,
          {})),
      hitSlop(convertRawProp(
          context,
          rawProps,
          "hitSlop",
          sourceProps.hitSlop,
          {})),
      onLayout(convertRawProp(
          context,
          rawProps,
          "onLayout",
          sourceProps.onLayout,
          {})),
      onSafeAreaInsetsChange(convertRawProp(
          context,
          rawProps,
          "experimental_onSafeAreaInsetsChange",
          sourceProps.onSafeAreaInsetsChange,
          {})),
      events(convertRawProp(context, rawProps, sourceProps.events, {})),
      collapsable(convertRawProp(
          context,
          rawProps,
          "collapsable",
          sourceProps.collapsable,
          true)),
      collapsableChildren(convertRawProp(
          context,
          rawProps,
          "collapsableChildren",
          sourceProps.collapsableChildren,
          true)),
      removeClippedSubviews(convertRawProp(
          context,
          rawProps,
          "removeClippedSubviews",
          sourceProps.removeClippedSubviews,
          false)) {}

#define VIEW_EVENT_CASE(eventType)                      \
  case CONSTEXPR_RAW_PROPS_KEY_HASH("on" #eventType): { \
    const auto offset = ViewEvents::Offset::eventType;  \
    ViewEvents defaultViewEvents{};                     \
    bool res = defaultViewEvents[offset];               \
    if (value.hasValue()) {                             \
      fromRawValue(context, value, res);                \
    }                                                   \
    events[offset] = res;                               \
    return;                                             \
  }

void BaseViewProps::setProp(
    const PropsParserContext& context,
    RawPropsPropNameHash hash,
    const char* propName,
    const RawValue& value) {
  // All Props structs setProp methods must always, unconditionally,
  // call all super::setProp methods, since multiple structs may
  // reuse the same values.
  YogaStylableProps::setProp(context, hash, propName, value);
  AccessibilityProps::setProp(context, hash, propName, value);

  static auto defaults = BaseViewProps{};

  if (propName != nullptr && std::string_view(propName).starts_with("corner")) {
    const auto& names = CornerShapeDeclarations::names;
    for (size_t i = 0; i < names.size(); ++i) {
      if (std::string_view(propName) == names[i]) {
        cornerShapes = updateCornerShape(cornerShapes, i, value);
        return;
      }
    }
  }
  switch (hash) {
    RAW_SET_PROP_SWITCH_CASE_BASIC(opacity);
    RAW_SET_PROP_SWITCH_CASE_BASIC(backgroundColor);
    RAW_SET_PROP_SWITCH_CASE_BASIC(backgroundImage);
    RAW_SET_PROP_SWITCH_CASE(backgroundImage, "experimental_backgroundImage");
    RAW_SET_PROP_SWITCH_CASE_BASIC(backgroundSize);
    RAW_SET_PROP_SWITCH_CASE(backgroundSize, "experimental_backgroundSize");
    RAW_SET_PROP_SWITCH_CASE_BASIC(backgroundPosition);
    RAW_SET_PROP_SWITCH_CASE(
        backgroundPosition, "experimental_backgroundPosition");
    RAW_SET_PROP_SWITCH_CASE_BASIC(backgroundRepeat);
    RAW_SET_PROP_SWITCH_CASE(backgroundRepeat, "experimental_backgroundRepeat");
    RAW_SET_PROP_SWITCH_CASE_BASIC(shadowColor);
    RAW_SET_PROP_SWITCH_CASE_BASIC(shadowOffset);
    RAW_SET_PROP_SWITCH_CASE_BASIC(shadowOpacity);
    RAW_SET_PROP_SWITCH_CASE_BASIC(shadowRadius);
    RAW_SET_PROP_SWITCH_CASE_BASIC(transform);
    RAW_SET_PROP_SWITCH_CASE_BASIC(transformOrigin);
    RAW_SET_PROP_SWITCH_CASE_BASIC(backfaceVisibility);
    RAW_SET_PROP_SWITCH_CASE(shouldRasterize, "shouldRasterizeIOS");
    RAW_SET_PROP_SWITCH_CASE_BASIC(zIndex);
    RAW_SET_PROP_SWITCH_CASE_BASIC(pointerEvents);
    RAW_SET_PROP_SWITCH_CASE_BASIC(isolation);
    RAW_SET_PROP_SWITCH_CASE_BASIC(hitSlop);
    RAW_SET_PROP_SWITCH_CASE_BASIC(onLayout);
    RAW_SET_PROP_SWITCH_CASE(
        onSafeAreaInsetsChange, "experimental_onSafeAreaInsetsChange");
    RAW_SET_PROP_SWITCH_CASE_BASIC(collapsable);
    RAW_SET_PROP_SWITCH_CASE_BASIC(collapsableChildren);
    RAW_SET_PROP_SWITCH_CASE_BASIC(removeClippedSubviews);
    RAW_SET_PROP_SWITCH_CASE_BASIC(cursor);
    RAW_SET_PROP_SWITCH_CASE_BASIC(outlineColor);
    RAW_SET_PROP_SWITCH_CASE_BASIC(outlineOffset);
    RAW_SET_PROP_SWITCH_CASE_BASIC(outlineStyle);
    RAW_SET_PROP_SWITCH_CASE_BASIC(outlineWidth);
    RAW_SET_PROP_SWITCH_CASE_BASIC(filter);
    RAW_SET_PROP_SWITCH_CASE_BASIC(boxShadow);
    RAW_SET_PROP_SWITCH_CASE_BASIC(mixBlendMode);
    // events field
    VIEW_EVENT_CASE(PointerEnter);
    VIEW_EVENT_CASE(PointerEnterCapture);
    VIEW_EVENT_CASE(PointerMove);
    VIEW_EVENT_CASE(PointerMoveCapture);
    VIEW_EVENT_CASE(PointerLeave);
    VIEW_EVENT_CASE(PointerLeaveCapture);
    VIEW_EVENT_CASE(PointerOver);
    VIEW_EVENT_CASE(PointerOverCapture);
    VIEW_EVENT_CASE(PointerOut);
    VIEW_EVENT_CASE(PointerOutCapture);
    VIEW_EVENT_CASE(Click);
    VIEW_EVENT_CASE(ClickCapture);
    VIEW_EVENT_CASE(PointerDown);
    VIEW_EVENT_CASE(PointerDownCapture);
    VIEW_EVENT_CASE(PointerUp);
    VIEW_EVENT_CASE(PointerUpCapture);
    VIEW_EVENT_CASE(GotPointerCapture);
    VIEW_EVENT_CASE(LostPointerCapture);
    VIEW_EVENT_CASE(MoveShouldSetResponder);
    VIEW_EVENT_CASE(MoveShouldSetResponderCapture);
    VIEW_EVENT_CASE(StartShouldSetResponder);
    VIEW_EVENT_CASE(StartShouldSetResponderCapture);
    VIEW_EVENT_CASE(ResponderGrant);
    VIEW_EVENT_CASE(ResponderReject);
    VIEW_EVENT_CASE(ResponderStart);
    VIEW_EVENT_CASE(ResponderEnd);
    VIEW_EVENT_CASE(ResponderRelease);
    VIEW_EVENT_CASE(ResponderMove);
    VIEW_EVENT_CASE(ResponderTerminate);
    VIEW_EVENT_CASE(ResponderTerminationRequest);
    VIEW_EVENT_CASE(ShouldBlockNativeResponder);
    VIEW_EVENT_CASE(TouchStart);
    VIEW_EVENT_CASE(TouchMove);
    VIEW_EVENT_CASE(TouchEnd);
    VIEW_EVENT_CASE(TouchCancel);
    // BorderRadii
    SET_CASCADED_RECTANGLE_CORNERS(borderRadii, "border", "Radius", value);
    SET_CASCADED_RECTANGLE_EDGES(borderColors, "border", "Color", value);
    SET_CASCADED_RECTANGLE_CORNERS(borderCurves, "border", "Curve", value);
    SET_CASCADED_RECTANGLE_EDGES(borderStyles, "border", "Style", value);
  }
}

#pragma mark - Convenience Methods

static BorderRadii ensureNoOverlap(const BorderRadii& radii, const Size& size) {
  // "Corner curves must not overlap: When the sum of any two adjacent border
  // radii exceeds the size of the border box, UAs must proportionally reduce
  // the used values of all border radii until none of them overlap."
  // Source: https://www.w3.org/TR/css-backgrounds-3/#corner-overlap

  float leftEdgeRadii = radii.topLeft.vertical + radii.bottomLeft.vertical;
  float topEdgeRadii = radii.topLeft.horizontal + radii.topRight.horizontal;
  float rightEdgeRadii = radii.topRight.vertical + radii.bottomRight.vertical;
  float bottomEdgeRadii =
      radii.bottomLeft.horizontal + radii.bottomRight.horizontal;

  float leftEdgeRadiiScale =
      (leftEdgeRadii > 0) ? std::min(size.height / leftEdgeRadii, (Float)1) : 0;
  float topEdgeRadiiScale =
      (topEdgeRadii > 0) ? std::min(size.width / topEdgeRadii, (Float)1) : 0;
  float rightEdgeRadiiScale = (rightEdgeRadii > 0)
      ? std::min(size.height / rightEdgeRadii, (Float)1)
      : 0;
  float bottomEdgeRadiiScale = (bottomEdgeRadii > 0)
      ? std::min(size.width / bottomEdgeRadii, (Float)1)
      : 0;

  return BorderRadii{
      .topLeft =
          {static_cast<float>(
               radii.topLeft.vertical *
               std::min(topEdgeRadiiScale, leftEdgeRadiiScale)),
           static_cast<float>(
               radii.topLeft.horizontal *
               std::min(topEdgeRadiiScale, leftEdgeRadiiScale))},
      .topRight =
          {static_cast<float>(
               radii.topRight.vertical *
               std::min(topEdgeRadiiScale, rightEdgeRadiiScale)),
           static_cast<float>(
               radii.topRight.horizontal *
               std::min(topEdgeRadiiScale, rightEdgeRadiiScale))},
      .bottomLeft =
          {static_cast<float>(
               radii.bottomLeft.vertical *
               std::min(bottomEdgeRadiiScale, leftEdgeRadiiScale)),
           static_cast<float>(
               radii.bottomLeft.horizontal *
               std::min(bottomEdgeRadiiScale, leftEdgeRadiiScale))},
      .bottomRight =
          {static_cast<float>(
               radii.bottomRight.vertical *
               std::min(bottomEdgeRadiiScale, rightEdgeRadiiScale)),
           static_cast<float>(
               radii.bottomRight.horizontal *
               std::min(bottomEdgeRadiiScale, rightEdgeRadiiScale))},
  };
}

static BorderRadii radiiPercentToPoint(
    const RectangleCorners<ValueUnit>& radii,
    const Size& size) {
  return BorderRadii{
      .topLeft =
          {radii.topLeft.resolve(size.height),
           radii.topLeft.resolve(size.width)},
      .topRight =
          {radii.topRight.resolve(size.height),
           radii.topRight.resolve(size.width)},
      .bottomLeft =
          {radii.bottomLeft.resolve(size.height),
           radii.bottomLeft.resolve(size.width)},
      .bottomRight =
          {radii.bottomRight.resolve(size.height),
           radii.bottomRight.resolve(size.width)},
  };
}

CascadedBorderWidths BaseViewProps::getBorderWidths() const {
  auto pick = [](const yoga::Style::Length& value,
                 const yoga::Style::Length& fallback) {
    return optionalFloatFromYogaValue(value.isDefined() ? value : fallback);
  };

  return CascadedBorderWidths{
      .left = optionalFloatFromYogaValue(yogaStyle.border(yoga::Edge::Left)),
      .top = pick(yogaStyle.border(yoga::Edge::Top), borderBlockStartWidth),
      .right = optionalFloatFromYogaValue(yogaStyle.border(yoga::Edge::Right)),
      .bottom = pick(yogaStyle.border(yoga::Edge::Bottom), borderBlockEndWidth),
      .start =
          pick(borderInlineStartWidth, yogaStyle.border(yoga::Edge::Start)),
      .end = pick(borderInlineEndWidth, yogaStyle.border(yoga::Edge::End)),
      .horizontal =
          pick(borderInlineWidth, yogaStyle.border(yoga::Edge::Horizontal)),
      .vertical =
          pick(borderBlockWidth, yogaStyle.border(yoga::Edge::Vertical)),
      .all = optionalFloatFromYogaValue(yogaStyle.border(yoga::Edge::All)),
  };
}

BorderMetrics BaseViewProps::resolveBorderMetrics(
    const LayoutMetrics& layoutMetrics) const {
  auto isRTL =
      bool{layoutMetrics.layoutDirection == LayoutDirection::RightToLeft};

  auto borderWidths = getBorderWidths();

  BorderRadii radii = radiiPercentToPoint(
      borderRadii.resolve(isRTL, ValueUnit{0.0f, UnitType::Point}),
      layoutMetrics.frame.size);

  auto shapes = cornerShapes
      ? cornerShapes->resolve(isRTL, layoutMetrics.wasLeftAndRightSwapped)
      : std::nullopt;
  const auto& size = layoutMetrics.frame.size;
  if (shapes) {
    const auto scale = cornerShape::radiusScale(
        {size.width, size.height},
        {radii.topLeft.horizontal,
         radii.topLeft.vertical,
         radii.topRight.horizontal,
         radii.topRight.vertical,
         radii.bottomRight.horizontal,
         radii.bottomRight.vertical,
         radii.bottomLeft.horizontal,
         radii.bottomLeft.vertical},
        *shapes);
    for (auto* radius :
         {&radii.topLeft,
          &radii.topRight,
          &radii.bottomRight,
          &radii.bottomLeft}) {
      radius->horizontal *= scale;
      radius->vertical *= scale;
    }
  } else {
    radii = ensureNoOverlap(radii, size);
  }
  return {
      .borderColors = borderColors.resolve(isRTL, {}),
      .borderWidths = borderWidths.resolve(isRTL, 0),
      .borderRadii = radii,
      .borderCurves = borderCurves.resolve(isRTL, BorderCurve::Circular),
      .borderStyles = borderStyles.resolve(isRTL, BorderStyle::Solid),
      .cornerShapes = shapes,
  };
}

Transform BaseViewProps::resolveTransform(
    const LayoutMetrics& layoutMetrics) const {
  const auto& frameSize = layoutMetrics.frame.size;
  return resolveTransform(frameSize, transform, transformOrigin);
}

Transform BaseViewProps::resolveTransform(
    const Size& frameSize,
    const Transform& transform,
    const TransformOrigin& transformOrigin) {
  auto transformMatrix = Transform{};

  // transform is matrix
  if (transform.operations.size() == 1 &&
      transform.operations[0].type == TransformOperationType::Arbitrary) {
    transformMatrix = transform;
  } else {
    for (const auto& operation : transform.operations) {
      transformMatrix = transformMatrix *
          Transform::FromTransformOperation(operation, frameSize, transform);
    }
  }

  if (transformOrigin.isSet()) {
    std::array<float, 3> translateOffsets = getTranslateForTransformOrigin(
        frameSize.width, frameSize.height, transformOrigin);
    transformMatrix =
        Transform::Translate(
            translateOffsets[0], translateOffsets[1], translateOffsets[2]) *
        transformMatrix *
        Transform::Translate(
            -translateOffsets[0], -translateOffsets[1], -translateOffsets[2]);
  }

  return transformMatrix;
}

bool BaseViewProps::getClipsContentToBounds() const {
  return yogaStyle.overflow() != yoga::Overflow::Visible;
}

#pragma mark - DebugStringConvertible

#if RN_DEBUG_STRING_CONVERTIBLE
SharedDebugStringConvertibleList BaseViewProps::getDebugProps() const {
  const auto& defaultBaseViewProps = BaseViewProps();

  return AccessibilityProps::getDebugProps() +
      YogaStylableProps::getDebugProps() +
      SharedDebugStringConvertibleList{
          debugStringConvertibleItem(
              "opacity", opacity, defaultBaseViewProps.opacity),
          debugStringConvertibleItem(
              "backgroundColor",
              backgroundColor,
              defaultBaseViewProps.backgroundColor),
          debugStringConvertibleItem(
              "zIndex", zIndex, defaultBaseViewProps.zIndex.value_or(0)),
          debugStringConvertibleItem(
              "pointerEvents",
              pointerEvents,
              defaultBaseViewProps.pointerEvents),
          debugStringConvertibleItem(
              "transform", transform, defaultBaseViewProps.transform),
          debugStringConvertibleItem(
              "backgroundImage",
              backgroundImage,
              defaultBaseViewProps.backgroundImage),
          debugStringConvertibleItem(
              "experimental_onSafeAreaInsetsChange",
              onSafeAreaInsetsChange,
              defaultBaseViewProps.onSafeAreaInsetsChange),
      };
}
#endif

} // namespace facebook::react
