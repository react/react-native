/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/renderer/graphics/Color.h>
#include <react/renderer/graphics/Transform.h>
#include <react/renderer/graphics/TransformUtils.h>
#include <cmath>
#include <stdexcept>
#include <unordered_set>
#include "AnimatedPropsRegistry.h"
#include "AnimatedPropsSerializer.h"

namespace facebook::react {

namespace {

// `colorComponentsFromColor` resolves semantic and appearance-dependent colors
// on every platform; the scalar channel accessors don't.
int32_t argbFromColor(const SharedColor& color) {
  const auto components = colorComponentsFromColor(color);
  const auto channel = [](float value) {
    return static_cast<uint32_t>(
        static_cast<int32_t>(std::round(value * 255.0f)) & 0xff);
  };
  return static_cast<int32_t>(
      (channel(components.alpha) << 24) | (channel(components.red) << 16) |
      (channel(components.green) << 8) | channel(components.blue));
}

void packBorderRadiusCorner(
    folly::dynamic& dyn,
    const std::string& propName,
    const std::optional<ValueUnit>& cornerValue) {
  if (cornerValue.has_value()) {
    dyn.insert(propName, cornerValue.value().value);
  }
}

void packBorderRadii(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  const auto& borderRadii = get<CascadedBorderRadii>(animatedProp);

  packBorderRadiusCorner(dyn, "borderTopRightRadius", borderRadii.topRight);
  packBorderRadiusCorner(dyn, "borderTopLeftRadius", borderRadii.topLeft);
  packBorderRadiusCorner(
      dyn, "borderBottomRightRadius", borderRadii.bottomRight);
  packBorderRadiusCorner(dyn, "borderBottomLeftRadius", borderRadii.bottomLeft);
  packBorderRadiusCorner(dyn, "borderTopStartRadius", borderRadii.topStart);
  packBorderRadiusCorner(dyn, "borderTopEndRadius", borderRadii.topEnd);
  packBorderRadiusCorner(
      dyn, "borderBottomStartRadius", borderRadii.bottomStart);
  packBorderRadiusCorner(dyn, "borderBottomEndRadius", borderRadii.bottomEnd);
  packBorderRadiusCorner(dyn, "borderStartStartRadius", borderRadii.startStart);
  packBorderRadiusCorner(dyn, "borderStartEndRadius", borderRadii.startEnd);
  packBorderRadiusCorner(dyn, "borderEndStartRadius", borderRadii.endStart);
  packBorderRadiusCorner(dyn, "borderEndEndRadius", borderRadii.endEnd);

  if (borderRadii.all.has_value()) {
    dyn.insert("borderRadius", borderRadii.all.value().value);
  }
}

void packOpacity(folly::dynamic& dyn, const AnimatedPropBase& animatedProp) {
  dyn.insert("opacity", get<Float>(animatedProp));
}

void packTransform(folly::dynamic& dyn, const AnimatedPropBase& animatedProp) {
  const auto& transform = get<Transform>(animatedProp);
  auto transformArray = folly::dynamic::array();

  for (const auto& operation : transform.operations) {
    updateTransformProps(transform, operation, transformArray);
  }

  dyn.insert("transform", transformArray);
}

std::string unitTypeToString(UnitType unit) {
  switch (unit) {
    case UnitType::Undefined:
      return "undefined";
    case UnitType::Point:
      return "point";
    case UnitType::Percent:
      return "percent";
    default:
      throw std::runtime_error("Unknown unit type");
  }
}

void packTransformOrigin(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  const auto& transformOrigin = get<TransformOrigin>(animatedProp);
  auto originArray = folly::dynamic::array();
  for (const auto& xyValue : transformOrigin.xy) {
    folly::dynamic valueObj = folly::dynamic::object();
    valueObj["value"] = xyValue.value;
    valueObj["unit"] = unitTypeToString(xyValue.unit);
    originArray.push_back(valueObj);
  }
  originArray.push_back(transformOrigin.z);
  dyn.insert("transformOrigin", originArray);
}

void packBackgroundColor(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  const auto& backgroundColor = get<SharedColor>(animatedProp);
  dyn.insert("backgroundColor", argbFromColor(backgroundColor));
}

void packShadowColor(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  const auto& shadowColor = get<SharedColor>(animatedProp);
  dyn.insert("shadowColor", argbFromColor(shadowColor));
}

void packShadowOffset(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  const auto& shadowOffset = get<Size>(animatedProp);
  dyn.insert(
      "shadowOffset",
      folly::dynamic::object("width", shadowOffset.width)(
          "height", shadowOffset.height));
}

void packShadowOpacity(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  dyn.insert("shadowOpacity", get<Float>(animatedProp));
}

void packShadowRadius(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  dyn.insert("shadowRadius", get<Float>(animatedProp));
}

void packBorderColorEdge(
    folly::dynamic& dyn,
    const std::string& propName,
    const std::optional<SharedColor>& colorValue) {
  if (colorValue.has_value() && colorValue.value()) {
    dyn.insert(propName, argbFromColor(colorValue.value()));
  }
}

void packBorderColor(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  const auto& borderColors = get<CascadedBorderColors>(animatedProp);

  packBorderColorEdge(dyn, "borderLeftColor", borderColors.left);
  packBorderColorEdge(dyn, "borderTopColor", borderColors.top);
  packBorderColorEdge(dyn, "borderRightColor", borderColors.right);
  packBorderColorEdge(dyn, "borderBottomColor", borderColors.bottom);
  packBorderColorEdge(dyn, "borderStartColor", borderColors.start);
  packBorderColorEdge(dyn, "borderEndColor", borderColors.end);

  if (borderColors.all.has_value() && borderColors.all.value()) {
    dyn.insert("borderColor", argbFromColor(borderColors.all.value()));
  }
}

void packFilter(folly::dynamic& dyn, const AnimatedPropBase& animatedProp) {
  const auto& filters = get<std::vector<FilterFunction>>(animatedProp);
  auto filterArray = folly::dynamic::array();
  for (const auto& f : filters) {
    folly::dynamic filterObj = folly::dynamic::object();
    std::string typeKey = toString(f.type);
    if (std::holds_alternative<Float>(f.parameters)) {
      filterObj[typeKey] = std::get<Float>(f.parameters);
    } else if (std::holds_alternative<DropShadowParams>(f.parameters)) {
      const auto& dropShadowParams = std::get<DropShadowParams>(f.parameters);
      folly::dynamic shadowObj = folly::dynamic::object();
      shadowObj["offsetX"] = dropShadowParams.offsetX;
      shadowObj["offsetY"] = dropShadowParams.offsetY;
      shadowObj["standardDeviation"] = dropShadowParams.standardDeviation;
      if (dropShadowParams.color) {
        shadowObj["color"] = argbFromColor(dropShadowParams.color);
      }
      filterObj[typeKey] = shadowObj;
    }
    filterArray.push_back(filterObj);
  }
  dyn.insert("filter", filterArray);
}

void packOutlineColor(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  const auto& outlineColor = get<SharedColor>(animatedProp);
  dyn.insert("outlineColor", argbFromColor(outlineColor));
}

void packOutlineOffset(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  dyn.insert("outlineOffset", get<Float>(animatedProp));
}

void packOutlineStyle(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  const auto& outlineStyle = get<OutlineStyle>(animatedProp);
  std::string styleStr;
  switch (outlineStyle) {
    case OutlineStyle::Solid:
      styleStr = "solid";
      break;
    case OutlineStyle::Dotted:
      styleStr = "dotted";
      break;
    case OutlineStyle::Dashed:
      styleStr = "dashed";
      break;
    default:
      throw std::runtime_error("Unknown outline style");
  }
  dyn.insert("outlineStyle", styleStr);
}

void packOutlineWidth(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  dyn.insert("outlineWidth", get<Float>(animatedProp));
}

void packBorderCurveEdge(
    folly::dynamic& dyn,
    const std::string& propName,
    const std::optional<BorderCurve>& curveValue) {
  if (curveValue.has_value()) {
    std::string curveStr;
    switch (curveValue.value()) {
      case BorderCurve::Circular:
        curveStr = "circular";
        break;
      case BorderCurve::Continuous:
        curveStr = "continuous";
        break;
      default:
        throw std::runtime_error("Unknown border curve");
    }
    dyn.insert(propName, curveStr);
  }
}

void packBorderCurves(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  const auto& borderCurves = get<CascadedBorderCurves>(animatedProp);

  packBorderCurveEdge(dyn, "borderTopLeftCurve", borderCurves.topLeft);
  packBorderCurveEdge(dyn, "borderTopRightCurve", borderCurves.topRight);
  packBorderCurveEdge(dyn, "borderBottomLeftCurve", borderCurves.bottomLeft);
  packBorderCurveEdge(dyn, "borderBottomRightCurve", borderCurves.bottomRight);

  if (borderCurves.all.has_value()) {
    std::string curveStr;
    switch (borderCurves.all.value()) {
      case BorderCurve::Circular:
        curveStr = "circular";
        break;
      case BorderCurve::Continuous:
        curveStr = "continuous";
        break;
      default:
        throw std::runtime_error("Unknown border curve");
    }
    dyn.insert("borderCurve", curveStr);
  }
}

std::string borderStyleToString(BorderStyle style) {
  switch (style) {
    case BorderStyle::Solid:
      return "solid";
    case BorderStyle::Dotted:
      return "dotted";
    case BorderStyle::Dashed:
      return "dashed";
    default:
      throw std::runtime_error("Unknown border style");
  }
}

void packBorderStyleEdge(
    folly::dynamic& dyn,
    const std::string& propName,
    const std::optional<BorderStyle>& styleValue) {
  if (styleValue.has_value()) {
    dyn.insert(propName, borderStyleToString(styleValue.value()));
  }
}

void packBorderStyles(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  const auto& borderStyles = get<CascadedBorderStyles>(animatedProp);

  packBorderStyleEdge(dyn, "borderLeftStyle", borderStyles.left);
  packBorderStyleEdge(dyn, "borderTopStyle", borderStyles.top);
  packBorderStyleEdge(dyn, "borderRightStyle", borderStyles.right);
  packBorderStyleEdge(dyn, "borderBottomStyle", borderStyles.bottom);
  packBorderStyleEdge(dyn, "borderStartStyle", borderStyles.start);
  packBorderStyleEdge(dyn, "borderEndStyle", borderStyles.end);

  if (borderStyles.all.has_value()) {
    dyn.insert("borderStyle", borderStyleToString(borderStyles.all.value()));
  }
}

void packPointerEvents(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  const auto& pointerEvents = get<PointerEventsMode>(animatedProp);
  std::string pointerEventsStr;
  switch (pointerEvents) {
    case PointerEventsMode::Auto:
      pointerEventsStr = "auto";
      break;
    case PointerEventsMode::None:
      pointerEventsStr = "none";
      break;
    case PointerEventsMode::BoxNone:
      pointerEventsStr = "box-none";
      break;
    case PointerEventsMode::BoxOnly:
      pointerEventsStr = "box-only";
      break;
    default:
      throw std::runtime_error("Unknown pointer events mode");
  }
  dyn.insert("pointerEvents", pointerEventsStr);
}

void packIsolation(folly::dynamic& dyn, const AnimatedPropBase& animatedProp) {
  const auto& isolation = get<Isolation>(animatedProp);
  std::string isolationStr;
  switch (isolation) {
    case Isolation::Auto:
      isolationStr = "auto";
      break;
    case Isolation::Isolate:
      isolationStr = "isolate";
      break;
    default:
      throw std::runtime_error("Unknown isolation mode");
  }
  dyn.insert("isolation", isolationStr);
}

void packCursor(folly::dynamic& dyn, const AnimatedPropBase& animatedProp) {
  const auto& cursor = get<Cursor>(animatedProp);
  std::string cursorStr;
  switch (cursor) {
    case Cursor::Auto:
      cursorStr = "auto";
      break;
    case Cursor::Alias:
      cursorStr = "alias";
      break;
    case Cursor::AllScroll:
      cursorStr = "all-scroll";
      break;
    case Cursor::Cell:
      cursorStr = "cell";
      break;
    case Cursor::ColResize:
      cursorStr = "col-resize";
      break;
    case Cursor::ContextMenu:
      cursorStr = "context-menu";
      break;
    case Cursor::Copy:
      cursorStr = "copy";
      break;
    case Cursor::Crosshair:
      cursorStr = "crosshair";
      break;
    case Cursor::Default:
      cursorStr = "default";
      break;
    case Cursor::EResize:
      cursorStr = "e-resize";
      break;
    case Cursor::EWResize:
      cursorStr = "ew-resize";
      break;
    case Cursor::Grab:
      cursorStr = "grab";
      break;
    case Cursor::Grabbing:
      cursorStr = "grabbing";
      break;
    case Cursor::Help:
      cursorStr = "help";
      break;
    case Cursor::Move:
      cursorStr = "move";
      break;
    case Cursor::NResize:
      cursorStr = "n-resize";
      break;
    case Cursor::NEResize:
      cursorStr = "ne-resize";
      break;
    case Cursor::NESWResize:
      cursorStr = "nesw-resize";
      break;
    case Cursor::NSResize:
      cursorStr = "ns-resize";
      break;
    case Cursor::NWResize:
      cursorStr = "nw-resize";
      break;
    case Cursor::NWSEResize:
      cursorStr = "nwse-resize";
      break;
    case Cursor::NoDrop:
      cursorStr = "no-drop";
      break;
    case Cursor::None:
      cursorStr = "none";
      break;
    case Cursor::NotAllowed:
      cursorStr = "not-allowed";
      break;
    case Cursor::Pointer:
      cursorStr = "pointer";
      break;
    case Cursor::Progress:
      cursorStr = "progress";
      break;
    case Cursor::RowResize:
      cursorStr = "row-resize";
      break;
    case Cursor::SResize:
      cursorStr = "s-resize";
      break;
    case Cursor::SEResize:
      cursorStr = "se-resize";
      break;
    case Cursor::SWResize:
      cursorStr = "sw-resize";
      break;
    case Cursor::Text:
      cursorStr = "text";
      break;
    case Cursor::Url:
      cursorStr = "url";
      break;
    case Cursor::VerticalText:
      cursorStr = "vertical-text";
      break;
    case Cursor::WResize:
      cursorStr = "w-resize";
      break;
    case Cursor::Wait:
      cursorStr = "wait";
      break;
    case Cursor::ZoomIn:
      cursorStr = "zoom-in";
      break;
    case Cursor::ZoomOut:
      cursorStr = "zoom-out";
      break;
    default:
      throw std::runtime_error("Unknown cursor type");
  }
  dyn.insert("cursor", cursorStr);
}

void packBoxShadow(folly::dynamic& dyn, const AnimatedPropBase& animatedProp) {
  const auto& boxShadows = get<std::vector<BoxShadow>>(animatedProp);
  auto shadowArray = folly::dynamic::array();
  for (const auto& shadow : boxShadows) {
    folly::dynamic shadowObj = folly::dynamic::object();
    shadowObj["offsetX"] = shadow.offsetX;
    shadowObj["offsetY"] = shadow.offsetY;
    shadowObj["blurRadius"] = shadow.blurRadius;
    shadowObj["spreadDistance"] = shadow.spreadDistance;
    shadowObj["inset"] = shadow.inset;
    if (shadow.color) {
      shadowObj["color"] = argbFromColor(shadow.color);
    }
    shadowArray.push_back(shadowObj);
  }
  dyn.insert("boxShadow", shadowArray);
}

void packMixBlendMode(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  const auto& mixBlendMode = get<BlendMode>(animatedProp);
  std::string blendModeStr;
  switch (mixBlendMode) {
    case BlendMode::Normal:
      blendModeStr = "normal";
      break;
    case BlendMode::Multiply:
      blendModeStr = "multiply";
      break;
    case BlendMode::Screen:
      blendModeStr = "screen";
      break;
    case BlendMode::Overlay:
      blendModeStr = "overlay";
      break;
    case BlendMode::Darken:
      blendModeStr = "darken";
      break;
    case BlendMode::Lighten:
      blendModeStr = "lighten";
      break;
    case BlendMode::ColorDodge:
      blendModeStr = "color-dodge";
      break;
    case BlendMode::ColorBurn:
      blendModeStr = "color-burn";
      break;
    case BlendMode::HardLight:
      blendModeStr = "hard-light";
      break;
    case BlendMode::SoftLight:
      blendModeStr = "soft-light";
      break;
    case BlendMode::Difference:
      blendModeStr = "difference";
      break;
    case BlendMode::Exclusion:
      blendModeStr = "exclusion";
      break;
    case BlendMode::Hue:
      blendModeStr = "hue";
      break;
    case BlendMode::Saturation:
      blendModeStr = "saturation";
      break;
    case BlendMode::Color:
      blendModeStr = "color";
      break;
    case BlendMode::Luminosity:
      blendModeStr = "luminosity";
      break;
    case BlendMode::PlusLighter:
      blendModeStr = "plus-lighter";
      break;
    default:
      throw std::runtime_error("Unknown blend mode");
  }
  dyn.insert("mixBlendMode", blendModeStr);
}

void packBackfaceVisibility(
    folly::dynamic& dyn,
    const AnimatedPropBase& animatedProp) {
  const auto& backfaceVisibility = get<BackfaceVisibility>(animatedProp);
  std::string visibilityStr;
  switch (backfaceVisibility) {
    case BackfaceVisibility::Auto:
      visibilityStr = "auto";
      break;
    case BackfaceVisibility::Visible:
      visibilityStr = "visible";
      break;
    case BackfaceVisibility::Hidden:
      visibilityStr = "hidden";
      break;
    default:
      throw std::runtime_error("Unknown backface visibility");
  }
  dyn.insert("backfaceVisibility", visibilityStr);
}

void packAnimatedProp(
    folly::dynamic& dyn,
    const std::unique_ptr<AnimatedPropBase>& animatedProp) {
  switch (animatedProp->propName) {
    case OPACITY:
      packOpacity(dyn, *animatedProp);
      break;

    case TRANSFORM:
      packTransform(dyn, *animatedProp);
      break;

    case TRANSFORM_ORIGIN:
      packTransformOrigin(dyn, *animatedProp);
      break;

    case BACKGROUND_COLOR:
      packBackgroundColor(dyn, *animatedProp);
      break;

    case BORDER_RADII:
      packBorderRadii(dyn, *animatedProp);
      break;

    case SHADOW_COLOR:
      packShadowColor(dyn, *animatedProp);
      break;

    case SHADOW_OFFSET:
      packShadowOffset(dyn, *animatedProp);
      break;

    case SHADOW_OPACITY:
      packShadowOpacity(dyn, *animatedProp);
      break;

    case SHADOW_RADIUS:
      packShadowRadius(dyn, *animatedProp);
      break;

    case BORDER_COLOR:
      packBorderColor(dyn, *animatedProp);
      break;

    case FILTER:
      packFilter(dyn, *animatedProp);
      break;

    case OUTLINE_COLOR:
      packOutlineColor(dyn, *animatedProp);
      break;

    case OUTLINE_OFFSET:
      packOutlineOffset(dyn, *animatedProp);
      break;

    case OUTLINE_STYLE:
      packOutlineStyle(dyn, *animatedProp);
      break;

    case OUTLINE_WIDTH:
      packOutlineWidth(dyn, *animatedProp);
      break;

    case BORDER_CURVES:
      packBorderCurves(dyn, *animatedProp);
      break;

    case BORDER_STYLES:
      packBorderStyles(dyn, *animatedProp);
      break;

    case POINTER_EVENTS:
      packPointerEvents(dyn, *animatedProp);
      break;

    case ISOLATION:
      packIsolation(dyn, *animatedProp);
      break;

    case CURSOR:
      packCursor(dyn, *animatedProp);
      break;

    case BOX_SHADOW:
      packBoxShadow(dyn, *animatedProp);
      break;

    case MIX_BLEND_MODE:
      packMixBlendMode(dyn, *animatedProp);
      break;

    case BACKFACE_VISIBILITY:
      packBackfaceVisibility(dyn, *animatedProp);
      break;

    case WIDTH:
    case HEIGHT:
    case FLEX:
    case PADDING:
    case MARGIN:
    case POSITION:
    case BORDER_WIDTH:
    case ALIGN_CONTENT:
    case ALIGN_ITEMS:
    case ALIGN_SELF:
    case ASPECT_RATIO:
    case BOX_SIZING:
    case DISPLAY:
    case FLEX_BASIS:
    case FLEX_DIRECTION:
    case ROW_GAP:
    case COLUMN_GAP:
    case FLEX_GROW:
    case FLEX_SHRINK:
    case FLEX_WRAP:
    case JUSTIFY_CONTENT:
    case MAX_HEIGHT:
    case MAX_WIDTH:
    case MIN_HEIGHT:
    case MIN_WIDTH:
    case STYLE_OVERFLOW:
    case POSITION_TYPE:
    case Z_INDEX:
    case DIRECTION:
      break;
    default:
      throw std::runtime_error("Unknown animated prop");
  }
}

folly::dynamic packValueUnit(const ValueUnit& valueUnit) {
  switch (valueUnit.unit) {
    case UnitType::Point:
      return valueUnit.value;
    case UnitType::Percent:
      return std::to_string(valueUnit.value) + "%";
    case UnitType::Undefined:
      return nullptr;
  }
  return nullptr;
}

void packColorValue(
    folly::dynamic& dyn,
    const char* propName,
    const SharedColor& color) {
  dyn.insert(
      propName,
      color ? folly::dynamic(static_cast<int32_t>(*color))
            : folly::dynamic(nullptr));
}

folly::dynamic packYogaSizeLength(const yoga::Style::SizeLength& length) {
  if (length.isPoints()) {
    return length.value().unwrap();
  }
  if (length.isPercent()) {
    return std::to_string(length.value().unwrap()) + "%";
  }
  if (length.isAuto()) {
    return "auto";
  }
  if (length.isMaxContent()) {
    return "max-content";
  }
  if (length.isFitContent()) {
    return "fit-content";
  }
  if (length.isStretch()) {
    return "stretch";
  }
  return nullptr;
}

folly::dynamic packYogaLength(const yoga::Style::Length& length) {
  if (length.isPoints()) {
    return length.value().unwrap();
  }
  if (length.isPercent()) {
    return std::to_string(length.value().unwrap()) + "%";
  }
  if (length.isAuto()) {
    return "auto";
  }
  return nullptr;
}

folly::dynamic packYogaFloatOptional(const yoga::FloatOptional& value) {
  return value.isDefined() ? folly::dynamic(value.unwrap())
                           : folly::dynamic(nullptr);
}

template <typename Getter>
void packYogaStyleEdges(
    folly::dynamic& dyn,
    const Getter& getEdge,
    const char* leftKey,
    const char* topKey,
    const char* rightKey,
    const char* bottomKey,
    const char* startKey,
    const char* endKey,
    const char* horizontalKey,
    const char* verticalKey,
    const char* allKey) {
  auto insertEdge = [&](const char* key, yoga::Edge edge) {
    auto value = getEdge(edge);
    if (!value.isUndefined()) {
      dyn.insert(key, packYogaLength(value));
    }
  };
  insertEdge(leftKey, yoga::Edge::Left);
  insertEdge(topKey, yoga::Edge::Top);
  insertEdge(rightKey, yoga::Edge::Right);
  insertEdge(bottomKey, yoga::Edge::Bottom);
  insertEdge(startKey, yoga::Edge::Start);
  insertEdge(endKey, yoga::Edge::End);
  insertEdge(horizontalKey, yoga::Edge::Horizontal);
  insertEdge(verticalKey, yoga::Edge::Vertical);
  insertEdge(allKey, yoga::Edge::All);
}

void packBorderRadiiForClone(
    folly::dynamic& dyn,
    const CascadedBorderRadii& borderRadii) {
  auto insertCorner = [&](const char* key,
                          const std::optional<ValueUnit>& corner) {
    dyn.insert(
        key,
        corner.has_value() ? packValueUnit(*corner) : folly::dynamic(nullptr));
  };
  insertCorner("borderTopRightRadius", borderRadii.topRight);
  insertCorner("borderTopLeftRadius", borderRadii.topLeft);
  insertCorner("borderBottomRightRadius", borderRadii.bottomRight);
  insertCorner("borderBottomLeftRadius", borderRadii.bottomLeft);
  insertCorner("borderTopStartRadius", borderRadii.topStart);
  insertCorner("borderTopEndRadius", borderRadii.topEnd);
  insertCorner("borderBottomStartRadius", borderRadii.bottomStart);
  insertCorner("borderBottomEndRadius", borderRadii.bottomEnd);
  insertCorner("borderStartStartRadius", borderRadii.startStart);
  insertCorner("borderStartEndRadius", borderRadii.startEnd);
  insertCorner("borderEndStartRadius", borderRadii.endStart);
  insertCorner("borderEndEndRadius", borderRadii.endEnd);
  insertCorner("borderRadius", borderRadii.all);
}

void packBorderColorsForClone(
    folly::dynamic& dyn,
    const CascadedBorderColors& borderColors) {
  auto insertEdge = [&](const char* key,
                        const std::optional<SharedColor>& color) {
    dyn.insert(
        key,
        color.has_value() && *color
            ? folly::dynamic(static_cast<int32_t>(**color))
            : folly::dynamic(nullptr));
  };
  insertEdge("borderLeftColor", borderColors.left);
  insertEdge("borderTopColor", borderColors.top);
  insertEdge("borderRightColor", borderColors.right);
  insertEdge("borderBottomColor", borderColors.bottom);
  insertEdge("borderStartColor", borderColors.start);
  insertEdge("borderEndColor", borderColors.end);
  insertEdge("borderHorizontalColor", borderColors.horizontal);
  insertEdge("borderVerticalColor", borderColors.vertical);
  insertEdge("borderBlockColor", borderColors.block);
  insertEdge("borderBlockStartColor", borderColors.blockStart);
  insertEdge("borderBlockEndColor", borderColors.blockEnd);
  insertEdge("borderInlineColor", borderColors.inline_);
  insertEdge("borderInlineStartColor", borderColors.inlineStart);
  insertEdge("borderInlineEndColor", borderColors.inlineEnd);
  insertEdge("borderColor", borderColors.all);
}

void packBorderCurvesForClone(
    folly::dynamic& dyn,
    const CascadedBorderCurves& borderCurves) {
  auto insertCorner = [&](const char* key,
                          const std::optional<BorderCurve>& curve) {
    if (curve.has_value()) {
      packBorderCurveEdge(dyn, key, curve);
    } else {
      dyn.insert(key, nullptr);
    }
  };
  insertCorner("borderTopLeftCurve", borderCurves.topLeft);
  insertCorner("borderTopRightCurve", borderCurves.topRight);
  insertCorner("borderBottomLeftCurve", borderCurves.bottomLeft);
  insertCorner("borderBottomRightCurve", borderCurves.bottomRight);
  insertCorner("borderTopStartCurve", borderCurves.topStart);
  insertCorner("borderTopEndCurve", borderCurves.topEnd);
  insertCorner("borderBottomStartCurve", borderCurves.bottomStart);
  insertCorner("borderBottomEndCurve", borderCurves.bottomEnd);
  insertCorner("borderStartStartCurve", borderCurves.startStart);
  insertCorner("borderStartEndCurve", borderCurves.startEnd);
  insertCorner("borderEndStartCurve", borderCurves.endStart);
  insertCorner("borderEndEndCurve", borderCurves.endEnd);
  insertCorner("borderCurve", borderCurves.all);
}

void packBorderStylesForClone(
    folly::dynamic& dyn,
    const CascadedBorderStyles& borderStyles) {
  auto insertEdge = [&](const char* key,
                        const std::optional<BorderStyle>& style) {
    dyn.insert(
        key,
        style.has_value() ? folly::dynamic(borderStyleToString(*style))
                          : folly::dynamic(nullptr));
  };
  insertEdge("borderLeftStyle", borderStyles.left);
  insertEdge("borderTopStyle", borderStyles.top);
  insertEdge("borderRightStyle", borderStyles.right);
  insertEdge("borderBottomStyle", borderStyles.bottom);
  insertEdge("borderStartStyle", borderStyles.start);
  insertEdge("borderEndStyle", borderStyles.end);
  insertEdge("borderHorizontalStyle", borderStyles.horizontal);
  insertEdge("borderVerticalStyle", borderStyles.vertical);
  insertEdge("borderBlockStyle", borderStyles.block);
  insertEdge("borderBlockStartStyle", borderStyles.blockStart);
  insertEdge("borderBlockEndStyle", borderStyles.blockEnd);
  insertEdge("borderInlineStyle", borderStyles.inline_);
  insertEdge("borderInlineStartStyle", borderStyles.inlineStart);
  insertEdge("borderInlineEndStyle", borderStyles.inlineEnd);
  insertEdge("borderStyle", borderStyles.all);
}

void packTransformOriginForClone(
    folly::dynamic& dyn,
    const TransformOrigin& transformOrigin) {
  if (transformOrigin.xy[0].unit == UnitType::Undefined &&
      transformOrigin.xy[1].unit == UnitType::Undefined) {
    dyn.insert("transformOrigin", nullptr);
    return;
  }
  dyn.insert(
      "transformOrigin",
      folly::dynamic::array(
          packValueUnit(transformOrigin.xy[0]),
          packValueUnit(transformOrigin.xy[1]),
          transformOrigin.z));
}

void packPropsForClone(
    folly::dynamic& dyn,
    const BaseViewProps& viewProps,
    const std::unordered_set<PropName>& propNames) {
  for (const auto& propName : propNames) {
    switch (propName) {
      case OPACITY:
        dyn.insert("opacity", viewProps.opacity);
        break;
      case WIDTH:
        dyn.insert(
            "width",
            packYogaSizeLength(
                viewProps.yogaStyle.dimension(yoga::Dimension::Width)));
        break;
      case HEIGHT:
        dyn.insert(
            "height",
            packYogaSizeLength(
                viewProps.yogaStyle.dimension(yoga::Dimension::Height)));
        break;
      case BORDER_RADII:
        packBorderRadiiForClone(dyn, viewProps.borderRadii);
        break;
      case BORDER_WIDTH:
        packYogaStyleEdges(
            dyn,
            [&](yoga::Edge edge) { return viewProps.yogaStyle.border(edge); },
            "borderLeftWidth",
            "borderTopWidth",
            "borderRightWidth",
            "borderBottomWidth",
            "borderStartWidth",
            "borderEndWidth",
            "borderHorizontalWidth",
            "borderVerticalWidth",
            "borderWidth");
        break;
      case BORDER_COLOR:
        packBorderColorsForClone(dyn, viewProps.borderColors);
        break;
      case MARGIN:
        packYogaStyleEdges(
            dyn,
            [&](yoga::Edge edge) { return viewProps.yogaStyle.margin(edge); },
            "marginLeft",
            "marginTop",
            "marginRight",
            "marginBottom",
            "marginStart",
            "marginEnd",
            "marginHorizontal",
            "marginVertical",
            "margin");
        break;
      case PADDING:
        packYogaStyleEdges(
            dyn,
            [&](yoga::Edge edge) { return viewProps.yogaStyle.padding(edge); },
            "paddingLeft",
            "paddingTop",
            "paddingRight",
            "paddingBottom",
            "paddingStart",
            "paddingEnd",
            "paddingHorizontal",
            "paddingVertical",
            "padding");
        break;
      case POSITION:
        packYogaStyleEdges(
            dyn,
            [&](yoga::Edge edge) { return viewProps.yogaStyle.position(edge); },
            "left",
            "top",
            "right",
            "bottom",
            "start",
            "end",
            "insetInline",
            "insetBlock",
            "inset");
        break;
      case FLEX:
        dyn.insert("flex", packYogaFloatOptional(viewProps.yogaStyle.flex()));
        break;
      case TRANSFORM:
        if (viewProps.transform.operations.empty() &&
            viewProps.transform != Transform::Identity()) {
          dyn.insert(
              "transform",
              folly::dynamic::array(
                  folly::dynamic::object("matrix", viewProps.transform)));
        } else {
          packTransform(
              dyn, AnimatedProp<Transform>(TRANSFORM, viewProps.transform));
        }
        break;
      case TRANSFORM_ORIGIN:
        packTransformOriginForClone(dyn, viewProps.transformOrigin);
        break;
      case BACKGROUND_COLOR:
        packColorValue(dyn, "backgroundColor", viewProps.backgroundColor);
        break;
      case SHADOW_COLOR:
        packColorValue(dyn, "shadowColor", viewProps.shadowColor);
        break;
      case SHADOW_OFFSET:
        packShadowOffset(
            dyn, AnimatedProp<Size>(SHADOW_OFFSET, viewProps.shadowOffset));
        break;
      case SHADOW_OPACITY:
        dyn.insert("shadowOpacity", viewProps.shadowOpacity);
        break;
      case SHADOW_RADIUS:
        dyn.insert("shadowRadius", viewProps.shadowRadius);
        break;
      case FILTER:
        packFilter(
            dyn,
            AnimatedProp<std::vector<FilterFunction>>(
                FILTER, viewProps.filter));
        break;
      case OUTLINE_COLOR:
        packColorValue(dyn, "outlineColor", viewProps.outlineColor);
        break;
      case OUTLINE_OFFSET:
        dyn.insert("outlineOffset", viewProps.outlineOffset);
        break;
      case OUTLINE_STYLE:
        packOutlineStyle(
            dyn,
            AnimatedProp<OutlineStyle>(OUTLINE_STYLE, viewProps.outlineStyle));
        break;
      case OUTLINE_WIDTH:
        dyn.insert("outlineWidth", viewProps.outlineWidth);
        break;
      case ALIGN_CONTENT:
        dyn.insert(
            "alignContent", yoga::toString(viewProps.yogaStyle.alignContent()));
        break;
      case ALIGN_ITEMS:
        dyn.insert(
            "alignItems", yoga::toString(viewProps.yogaStyle.alignItems()));
        break;
      case ALIGN_SELF:
        dyn.insert(
            "alignSelf", yoga::toString(viewProps.yogaStyle.alignSelf()));
        break;
      case ASPECT_RATIO:
        dyn.insert(
            "aspectRatio",
            packYogaFloatOptional(viewProps.yogaStyle.aspectRatio()));
        break;
      case BOX_SIZING:
        dyn.insert(
            "boxSizing", yoga::toString(viewProps.yogaStyle.boxSizing()));
        break;
      case DISPLAY:
        dyn.insert("display", yoga::toString(viewProps.yogaStyle.display()));
        break;
      case FLEX_BASIS:
        dyn.insert(
            "flexBasis", packYogaSizeLength(viewProps.yogaStyle.flexBasis()));
        break;
      case FLEX_DIRECTION:
        dyn.insert(
            "flexDirection",
            yoga::toString(viewProps.yogaStyle.flexDirection()));
        break;
      case ROW_GAP:
        dyn.insert(
            "rowGap",
            packYogaLength(viewProps.yogaStyle.gap(yoga::Gutter::Row)));
        break;
      case COLUMN_GAP:
        dyn.insert(
            "columnGap",
            packYogaLength(viewProps.yogaStyle.gap(yoga::Gutter::Column)));
        break;
      case FLEX_GROW:
        dyn.insert(
            "flexGrow", packYogaFloatOptional(viewProps.yogaStyle.flexGrow()));
        break;
      case FLEX_SHRINK:
        dyn.insert(
            "flexShrink",
            packYogaFloatOptional(viewProps.yogaStyle.flexShrink()));
        break;
      case FLEX_WRAP:
        dyn.insert(
            "flexWrap",
            viewProps.yogaStyle.flexWrap() == yoga::Wrap::NoWrap
                ? "nowrap"
                : yoga::toString(viewProps.yogaStyle.flexWrap()));
        break;
      case JUSTIFY_CONTENT:
        dyn.insert(
            "justifyContent",
            yoga::toString(viewProps.yogaStyle.justifyContent()));
        break;
      case MAX_HEIGHT:
        dyn.insert(
            "maxHeight",
            packYogaSizeLength(
                viewProps.yogaStyle.maxDimension(yoga::Dimension::Height)));
        break;
      case MAX_WIDTH:
        dyn.insert(
            "maxWidth",
            packYogaSizeLength(
                viewProps.yogaStyle.maxDimension(yoga::Dimension::Width)));
        break;
      case MIN_HEIGHT:
        dyn.insert(
            "minHeight",
            packYogaSizeLength(
                viewProps.yogaStyle.minDimension(yoga::Dimension::Height)));
        break;
      case MIN_WIDTH:
        dyn.insert(
            "minWidth",
            packYogaSizeLength(
                viewProps.yogaStyle.minDimension(yoga::Dimension::Width)));
        break;
      case STYLE_OVERFLOW:
        dyn.insert("overflow", yoga::toString(viewProps.yogaStyle.overflow()));
        break;
      case POSITION_TYPE:
        dyn.insert(
            "position", yoga::toString(viewProps.yogaStyle.positionType()));
        break;
      case Z_INDEX:
        dyn.insert(
            "zIndex",
            viewProps.zIndex.has_value() ? folly::dynamic(*viewProps.zIndex)
                                         : folly::dynamic(nullptr));
        break;
      case DIRECTION:
        dyn.insert(
            "direction", yoga::toString(viewProps.yogaStyle.direction()));
        break;
      case BORDER_CURVES:
        packBorderCurvesForClone(dyn, viewProps.borderCurves);
        break;
      case BORDER_STYLES:
        packBorderStylesForClone(dyn, viewProps.borderStyles);
        break;
      case POINTER_EVENTS:
        packPointerEvents(
            dyn,
            AnimatedProp<PointerEventsMode>(
                POINTER_EVENTS, viewProps.pointerEvents));
        break;
      case ISOLATION:
        packIsolation(
            dyn, AnimatedProp<Isolation>(ISOLATION, viewProps.isolation));
        break;
      case CURSOR:
        packCursor(dyn, AnimatedProp<Cursor>(CURSOR, viewProps.cursor));
        break;
      case BOX_SHADOW:
        packBoxShadow(
            dyn,
            AnimatedProp<std::vector<BoxShadow>>(
                BOX_SHADOW, viewProps.boxShadow));
        break;
      case MIX_BLEND_MODE:
        packMixBlendMode(
            dyn,
            AnimatedProp<BlendMode>(MIX_BLEND_MODE, viewProps.mixBlendMode));
        break;
      case BACKFACE_VISIBILITY:
        packBackfaceVisibility(
            dyn,
            AnimatedProp<BackfaceVisibility>(
                BACKFACE_VISIBILITY, viewProps.backfaceVisibility));
        break;
      default:
        throw std::runtime_error("Unknown animated prop");
    }
  }
}

} // namespace

namespace animationbackend {

folly::dynamic synchronousMountOverrideProps(const folly::dynamic& props) {
  folly::dynamic result = folly::dynamic::object();
  if (!props.isObject()) {
    return result;
  }
  static const std::unordered_set<std::string> overrideProps{
      "opacity",
      "transform",
  };
  for (const auto& prop : props.items()) {
    if (overrideProps.contains(prop.first.asString())) {
      result[prop.first] = prop.second;
    }
  }
  return result;
}

folly::dynamic packAnimatedProps(const AnimatedProps& animatedProps) {
  auto dyn = animatedProps.rawProps ? animatedProps.rawProps->toDynamic()
                                    : folly::dynamic::object();

  for (auto& animatedProp : animatedProps.props) {
    packAnimatedProp(dyn, animatedProp);
  }

  return dyn;
}

folly::dynamic packAnimatedPropsForClone(const AnimatedProps& animatedProps) {
  auto dyn = animatedProps.rawProps ? animatedProps.rawProps->toDynamic()
                                    : folly::dynamic::object();
  if (!dyn.isObject()) {
    dyn = folly::dynamic::object();
  }
  if (!animatedProps.props.empty()) {
    BaseViewProps viewProps;
    std::unordered_set<PropName> propNames;
    for (const auto& animatedProp : animatedProps.props) {
      propNames.insert(animatedProp->propName);
      cloneProp(viewProps, *animatedProp);
    }
    packPropsForClone(dyn, viewProps, propNames);
  }
  return dyn;
}

folly::dynamic packPropsSnapshotForClone(const PropsSnapshot& snapshot) {
  auto dyn = snapshot.rawProps && snapshot.rawProps->isObject()
      ? *snapshot.rawProps
      : folly::dynamic::object();
  if (snapshot.props) {
    packPropsForClone(dyn, *snapshot.props, snapshot.propNames);
  }
  return dyn;
}

} // namespace animationbackend

} // namespace facebook::react
