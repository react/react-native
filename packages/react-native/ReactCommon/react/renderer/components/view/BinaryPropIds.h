/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/renderer/core/BinaryPropNames.h>
#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace facebook::react {

/*
 * The id of a Raw record that holds a component's own section. No prop has
 * it: generated delegates and the map fallback skip it.
 */
inline constexpr int32_t binaryComponentSectionId = 0;

/*
 * Ids of the props in the Props 2.0 payloads of the core components that
 * BinaryPropsWriter sends: View from 1, and the props each other component adds
 * from 512. Text attributes named like a View prop reuse the View id.
 * BinaryPropIds.kt mirrors these tables, which only ever grow at the end.
 */
enum class ViewPropId : int32_t {
  Elevation = 1,
  Focusable = 2,
  NeedsOffscreenAlphaCompositing = 3,
  RenderToHardwareTextureAndroid = 4,
  ScreenReaderFocusable = 5,
  AccessibilityCollection = 6,
  AccessibilityCollectionItem = 7,
  Role = 8,
  Opacity = 9,
  BackgroundColor = 10,
  OutlineColor = 11,
  OutlineOffset = 12,
  OutlineStyle = 13,
  OutlineWidth = 14,
  ShadowColor = 15,
  ShadowOpacity = 16,
  ShadowRadius = 17,
  ShouldRasterize = 18,
  Collapsable = 19,
  RemoveClippedSubviews = 20,
  CollapsableChildren = 21,
  OnLayout = 22,
  ZIndex = 23,
  BoxShadow = 24,
  Filter = 25,
  BackgroundImage = 26,
  BackgroundSize = 27,
  BackgroundPosition = 28,
  BackgroundRepeat = 29,
  MixBlendMode = 30,
  PointerEvents = 31,
  HitSlop = 32,
  NativeId = 33,
  TestId = 34,
  Accessible = 35,
  Overflow = 36,
  Scroll = 37,
  BackfaceVisibility = 38,
  NativeBackgroundAndroid = 39,
  NativeForegroundAndroid = 40,
  OnPointerEnter = 41,
  OnPointerEnterCapture = 42,
  OnPointerMove = 43,
  OnPointerMoveCapture = 44,
  OnPointerLeave = 45,
  OnPointerLeaveCapture = 46,
  OnPointerOver = 47,
  OnPointerOverCapture = 48,
  OnPointerOut = 49,
  OnPointerOutCapture = 50,
  OnClick = 51,
  OnClickCapture = 52,
  OnMoveShouldSetResponder = 53,
  OnMoveShouldSetResponderCapture = 54,
  OnStartShouldSetResponder = 55,
  OnStartShouldSetResponderCapture = 56,
  OnResponderGrant = 57,
  OnResponderReject = 58,
  OnResponderStart = 59,
  OnResponderEnd = 60,
  OnResponderRelease = 61,
  OnResponderMove = 62,
  OnResponderTerminate = 63,
  OnResponderTerminationRequest = 64,
  OnShouldBlockNativeResponder = 65,
  OnTouchStart = 66,
  OnTouchMove = 67,
  OnTouchEnd = 68,
  OnTouchCancel = 69,
  BorderWidth = 70,
  BorderTopWidth = 71,
  BorderLeftWidth = 72,
  BorderStartWidth = 73,
  BorderEndWidth = 74,
  BorderRightWidth = 75,
  BorderBottomWidth = 76,
  BorderStyle = 77,
  BorderColor = 78,
  BorderLeftColor = 79,
  BorderRightColor = 80,
  BorderTopColor = 81,
  BorderBottomColor = 82,
  BorderEndColor = 83,
  BorderStartColor = 84,
  BorderBlockColor = 85,
  BorderBlockEndColor = 86,
  BorderBlockStartColor = 87,
  BorderRadius = 88,
  BorderTopLeftRadius = 89,
  BorderTopRightRadius = 90,
  BorderBottomRightRadius = 91,
  BorderBottomLeftRadius = 92,
  BorderTopStartRadius = 93,
  BorderTopEndRadius = 94,
  BorderBottomStartRadius = 95,
  BorderBottomEndRadius = 96,
  BorderEndEndRadius = 97,
  BorderEndStartRadius = 98,
  BorderStartEndRadius = 99,
  BorderStartStartRadius = 100,
  Transform = 101,
  TransformOrigin = 102,
  AccessibilityState = 103,
  AccessibilityLabel = 104,
  AccessibilityLabelledBy = 105,
  AccessibilityOrder = 106,
  AccessibilityLiveRegion = 107,
  AccessibilityHint = 108,
  AccessibilityRole = 109,
  AccessibilityLanguage = 110,
  AccessibilityValue = 111,
  AccessibilityActions = 112,
  AccessibilityViewIsModal = 113,
  AccessibilityElementsHidden = 114,
  AccessibilityIgnoresInvertColors = 115,
  OnAccessibilityTap = 116,
  OnAccessibilityMagicTap = 117,
  OnAccessibilityEscape = 118,
  OnAccessibilityAction = 119,
  ImportantForAccessibility = 120,
  NextFocusDown = 121,
  NextFocusForward = 122,
  NextFocusLeft = 123,
  NextFocusRight = 124,
  NextFocusUp = 125,
  OnSafeAreaInsetsChange = 126,
  ShadowOffset = 127,
  Isolation = 128,
  Cursor = 129,
  Width = 130,
  Height = 131,
  Flex = 132,
  AlignContent = 133,
  AlignItems = 134,
  AlignSelf = 135,
  AspectRatio = 136,
  BoxSizing = 137,
  Display = 138,
  FlexBasis = 139,
  FlexDirection = 140,
  RowGap = 141,
  ColumnGap = 142,
  FlexGrow = 143,
  FlexShrink = 144,
  FlexWrap = 145,
  JustifyContent = 146,
  MaxHeight = 147,
  MaxWidth = 148,
  MinHeight = 149,
  MinWidth = 150,
  StyleOverflow = 151,
  PositionType = 152,
  Direction = 153,
  BorderCurve = 154,
  BorderTopLeftCurve = 155,
  BorderTopRightCurve = 156,
  BorderBottomRightCurve = 157,
  BorderBottomLeftCurve = 158,
  BorderTopStartCurve = 159,
  BorderTopEndCurve = 160,
  BorderBottomStartCurve = 161,
  BorderBottomEndCurve = 162,
  BorderEndEndCurve = 163,
  BorderEndStartCurve = 164,
  BorderStartEndCurve = 165,
  BorderStartStartCurve = 166,
  BorderLeftStyle = 167,
  BorderRightStyle = 168,
  BorderTopStyle = 169,
  BorderBottomStyle = 170,
  BorderEndStyle = 171,
  BorderStartStyle = 172,
  BorderBlockStyle = 173,
  BorderBlockEndStyle = 174,
  BorderBlockStartStyle = 175,
  BorderHorizontalWidth = 176,
  BorderVerticalWidth = 177,
  MarginLeft = 178,
  MarginTop = 179,
  MarginRight = 180,
  MarginBottom = 181,
  MarginStart = 182,
  MarginEnd = 183,
  MarginHorizontal = 184,
  MarginVertical = 185,
  Margin = 186,
  PaddingLeft = 187,
  PaddingTop = 188,
  PaddingRight = 189,
  PaddingBottom = 190,
  PaddingStart = 191,
  PaddingEnd = 192,
  PaddingHorizontal = 193,
  PaddingVertical = 194,
  Padding = 195,
  Left = 196,
  Top = 197,
  Right = 198,
  Bottom = 199,
  Start = 200,
  End = 201,
  InsetInline = 202,
  InsetBlock = 203,
  Inset = 204,
  BorderHorizontalColor = 205,
  BorderVerticalColor = 206,
  BorderHorizontalStyle = 207,
  BorderVerticalStyle = 208,
  BorderBlockWidth = 209,
  BorderInlineWidth = 210,
  BorderInlineColor = 211,
  BorderInlineEndColor = 212,
  BorderInlineStartColor = 213,
};

inline constexpr std::array<std::string_view, 213> viewPropNames{{
    "elevation",
    "focusable",
    "needsOffscreenAlphaCompositing",
    "renderToHardwareTextureAndroid",
    "screenReaderFocusable",
    "accessibilityCollection",
    "accessibilityCollectionItem",
    "role",
    "opacity",
    "backgroundColor",
    "outlineColor",
    "outlineOffset",
    "outlineStyle",
    "outlineWidth",
    "shadowColor",
    "shadowOpacity",
    "shadowRadius",
    "shouldRasterize",
    "collapsable",
    "removeClippedSubviews",
    "collapsableChildren",
    "onLayout",
    "zIndex",
    "boxShadow",
    "filter",
    "backgroundImage",
    "backgroundSize",
    "backgroundPosition",
    "backgroundRepeat",
    "mixBlendMode",
    "pointerEvents",
    "hitSlop",
    "nativeID",
    "testID",
    "accessible",
    "overflow",
    "scroll",
    "backfaceVisibility",
    "nativeBackgroundAndroid",
    "nativeForegroundAndroid",
    "onPointerEnter",
    "onPointerEnterCapture",
    "onPointerMove",
    "onPointerMoveCapture",
    "onPointerLeave",
    "onPointerLeaveCapture",
    "onPointerOver",
    "onPointerOverCapture",
    "onPointerOut",
    "onPointerOutCapture",
    "onClick",
    "onClickCapture",
    "onMoveShouldSetResponder",
    "onMoveShouldSetResponderCapture",
    "onStartShouldSetResponder",
    "onStartShouldSetResponderCapture",
    "onResponderGrant",
    "onResponderReject",
    "onResponderStart",
    "onResponderEnd",
    "onResponderRelease",
    "onResponderMove",
    "onResponderTerminate",
    "onResponderTerminationRequest",
    "onShouldBlockNativeResponder",
    "onTouchStart",
    "onTouchMove",
    "onTouchEnd",
    "onTouchCancel",
    "borderWidth",
    "borderTopWidth",
    "borderLeftWidth",
    "borderStartWidth",
    "borderEndWidth",
    "borderRightWidth",
    "borderBottomWidth",
    "borderStyle",
    "borderColor",
    "borderLeftColor",
    "borderRightColor",
    "borderTopColor",
    "borderBottomColor",
    "borderEndColor",
    "borderStartColor",
    "borderBlockColor",
    "borderBlockEndColor",
    "borderBlockStartColor",
    "borderRadius",
    "borderTopLeftRadius",
    "borderTopRightRadius",
    "borderBottomRightRadius",
    "borderBottomLeftRadius",
    "borderTopStartRadius",
    "borderTopEndRadius",
    "borderBottomStartRadius",
    "borderBottomEndRadius",
    "borderEndEndRadius",
    "borderEndStartRadius",
    "borderStartEndRadius",
    "borderStartStartRadius",
    "transform",
    "transformOrigin",
    "accessibilityState",
    "accessibilityLabel",
    "accessibilityLabelledBy",
    "experimental_accessibilityOrder",
    "accessibilityLiveRegion",
    "accessibilityHint",
    "accessibilityRole",
    "accessibilityLanguage",
    "accessibilityValue",
    "accessibilityActions",
    "accessibilityViewIsModal",
    "accessibilityElementsHidden",
    "accessibilityIgnoresInvertColors",
    "onAccessibilityTap",
    "onAccessibilityMagicTap",
    "onAccessibilityEscape",
    "onAccessibilityAction",
    "importantForAccessibility",
    "nextFocusDown",
    "nextFocusForward",
    "nextFocusLeft",
    "nextFocusRight",
    "nextFocusUp",
    "experimental_onSafeAreaInsetsChange",
    "shadowOffset",
    "isolation",
    "cursor",
    "width",
    "height",
    "flex",
    "alignContent",
    "alignItems",
    "alignSelf",
    "aspectRatio",
    "boxSizing",
    "display",
    "flexBasis",
    "flexDirection",
    "rowGap",
    "columnGap",
    "flexGrow",
    "flexShrink",
    "flexWrap",
    "justifyContent",
    "maxHeight",
    "maxWidth",
    "minHeight",
    "minWidth",
    "overflow",
    "position",
    "direction",
    "borderCurve",
    "borderTopLeftCurve",
    "borderTopRightCurve",
    "borderBottomRightCurve",
    "borderBottomLeftCurve",
    "borderTopStartCurve",
    "borderTopEndCurve",
    "borderBottomStartCurve",
    "borderBottomEndCurve",
    "borderEndEndCurve",
    "borderEndStartCurve",
    "borderStartEndCurve",
    "borderStartStartCurve",
    "borderLeftStyle",
    "borderRightStyle",
    "borderTopStyle",
    "borderBottomStyle",
    "borderEndStyle",
    "borderStartStyle",
    "borderBlockStyle",
    "borderBlockEndStyle",
    "borderBlockStartStyle",
    "borderHorizontalWidth",
    "borderVerticalWidth",
    "marginLeft",
    "marginTop",
    "marginRight",
    "marginBottom",
    "marginStart",
    "marginEnd",
    "marginHorizontal",
    "marginVertical",
    "margin",
    "paddingLeft",
    "paddingTop",
    "paddingRight",
    "paddingBottom",
    "paddingStart",
    "paddingEnd",
    "paddingHorizontal",
    "paddingVertical",
    "padding",
    "left",
    "top",
    "right",
    "bottom",
    "start",
    "end",
    "insetInline",
    "insetBlock",
    "inset",
    "borderHorizontalColor",
    "borderVerticalColor",
    "borderHorizontalStyle",
    "borderVerticalStyle",
    "borderBlockWidth",
    "borderInlineWidth",
    "borderInlineColor",
    "borderInlineEndColor",
    "borderInlineStartColor",
}};




/*
 * The strings of the enum props, which BinaryPropsWriter::setEnum writes as
 * the index of their string. BinaryPropIds.kt mirrors these tables.
 */
inline constexpr std::array<std::string_view, 65> roleValues{
    {"alert",     "alertdialog",  "application", "article",       "banner",      "button",     "cell",
     "checkbox",  "columnheader", "combobox",    "complementary", "contentinfo", "definition", "dialog",
     "directory", "document",     "feed",        "figure",        "form",        "grid",       "group",
     "heading",   "img",          "link",        "list",          "listitem",    "log",        "main",
     "marquee",   "math",         "menu",        "menubar",       "menuitem",    "meter",      "navigation",
     "none",      "note",         "option",      "presentation",  "progressbar", "radio",      "radiogroup",
     "region",    "row",          "rowgroup",    "rowheader",     "scrollbar",   "searchbox",  "separator",
     "slider",    "spinbutton",   "status",      "summary",       "switch",      "tab",        "table",
     "tablist",   "tabpanel",     "term",        "timer",         "toolbar",     "tooltip",    "tree",
     "treegrid",  "treeitem"}};
inline constexpr std::array<std::string_view, 3> borderStyleValues{{"solid", "dotted", "dashed"}};
inline constexpr std::array<std::string_view, 17> mixBlendModeValues{
    {"normal",
     "multiply",
     "screen",
     "overlay",
     "darken",
     "lighten",
     "color-dodge",
     "color-burn",
     "hard-light",
     "soft-light",
     "difference",
     "exclusion",
     "hue",
     "saturation",
     "color",
     "luminosity",
     "plus-lighter"}};
inline constexpr std::array<std::string_view, 4> pointerEventsValues{{"auto", "none", "box-none", "box-only"}};
inline constexpr std::array<std::string_view, 3> overflowValues{{"visible", "hidden", "scroll"}};
inline constexpr std::array<std::string_view, 3> backfaceVisibilityValues{{"auto", "visible", "hidden"}};
inline constexpr std::array<std::string_view, 3> accessibilityLiveRegionValues{{"none", "polite", "assertive"}};
inline constexpr std::array<std::string_view, 4> importantForAccessibilityValues{
    {"auto", "yes", "no", "no-hide-descendants"}};
inline constexpr std::array<std::string_view, 2> backgroundSizeValues{{"cover", "contain"}};

constexpr std::span<const std::string_view> viewPropValues(int32_t propId)
{
  switch (static_cast<ViewPropId>(propId)) {
    case ViewPropId::Role:
      return roleValues;
    case ViewPropId::OutlineStyle:
    case ViewPropId::BorderStyle:
      return borderStyleValues;
    case ViewPropId::MixBlendMode:
      return mixBlendModeValues;
    case ViewPropId::PointerEvents:
      return pointerEventsValues;
    case ViewPropId::Overflow:
    case ViewPropId::Scroll:
      return overflowValues;
    case ViewPropId::BackfaceVisibility:
      return backfaceVisibilityValues;
    case ViewPropId::AccessibilityLiveRegion:
      return accessibilityLiveRegionValues;
    case ViewPropId::ImportantForAccessibility:
      return importantForAccessibilityValues;
    case ViewPropId::BackgroundSize:
      return backgroundSizeValues;
    default:
      return {};
  }
}

/*
 * The operations of a transform record, an array of an Int operation followed
 * by its value per operation.
 */
enum class TransformOperationId : int32_t {
  TranslateX,
  TranslateY,
  TranslateZ,
  ScaleX,
  ScaleY,
  ScaleZ,
  RotateX,
  RotateY,
  RotateZ,
  SkewX,
  SkewY,
  SkewZ,
  Scale,
  Perspective,
  Matrix,
};

inline constexpr std::array<std::string_view, 15> transformOperationNames{{
    "translateX",
    "translateY",
    "translateZ",
    "scaleX",
    "scaleY",
    "scaleZ",
    "rotateX",
    "rotateY",
    "rotateZ",
    "skewX",
    "skewY",
    "skewZ",
    "scale",
    "perspective",
    "matrix",
}};

constexpr std::string_view propName(ViewPropId id)
{
  return viewPropNames[static_cast<size_t>(id) - 1];
}

/*
 * The fields of a struct, by field id. Each field enum has a `binaryField`
 * overload that gives the field's entry in its struct's table.
 */
template <typename Field>
  requires requires(Field field) { binaryField(field); }
constexpr std::string_view propName(Field field)
{
  return binaryField(field).name;
}

enum class EdgeInsetsField : int32_t { Left, Top, Right, Bottom };
inline constexpr std::array<BinaryPropName, 4> edgeInsetsFields{{{"left"}, {"top"}, {"right"}, {"bottom"}}};
constexpr const BinaryPropName &binaryField(EdgeInsetsField field)
{
  return edgeInsetsFields[static_cast<size_t>(field)];
}

enum class PointField : int32_t { X, Y };
inline constexpr std::array<BinaryPropName, 2> pointFields{{{"x"}, {"y"}}};
constexpr const BinaryPropName &binaryField(PointField field)
{
  return pointFields[static_cast<size_t>(field)];
}

enum class SizeField : int32_t { Width, Height };
inline constexpr std::array<BinaryPropName, 2> sizeFields{{{"width"}, {"height"}}};
constexpr const BinaryPropName &binaryField(SizeField field)
{
  return sizeFields[static_cast<size_t>(field)];
}

/*
 * The structs of the View props. The read functions in
 * BaseViewManagerBinaryProps.kt mirror these tables.
 */
enum class NativeDrawableField : int32_t { Attribute, Type, RippleRadius, Color, Alpha, Borderless };
enum class PlatformColorField : int32_t { ResourcePaths, Fallback };
inline constexpr std::array<std::string_view, 2> nativeDrawableTypeValues{{"RippleAndroid", "ThemeAttrAndroid"}};
inline constexpr std::array<BinaryPropName, 2> platformColorFields{{{"resource_paths"}, {"fallback"}}};
inline constexpr std::array<BinaryPropName, 6> nativeDrawableFields{
    {{"attribute"},
     {"type", nativeDrawableTypeValues},
     {"rippleRadius"},
     {"color", {}, platformColorFields},
     {"alpha"},
     {"borderless"}}};
constexpr const BinaryPropName &binaryField(NativeDrawableField field)
{
  return nativeDrawableFields[static_cast<size_t>(field)];
}
constexpr const BinaryPropName &binaryField(PlatformColorField field)
{
  return platformColorFields[static_cast<size_t>(field)];
}

enum class AccessibilityStateField : int32_t { Disabled, Selected, Busy, Expanded, Checked };
inline constexpr std::array<std::string_view, 2> accessibilityCheckedValues{{"mixed", "none"}};
inline constexpr std::array<BinaryPropName, 5> accessibilityStateFields{
    {{"disabled"}, {"selected"}, {"busy"}, {"expanded"}, {"checked", accessibilityCheckedValues}}};
constexpr const BinaryPropName &binaryField(AccessibilityStateField field)
{
  return accessibilityStateFields[static_cast<size_t>(field)];
}

enum class AccessibilityValueField : int32_t { Min, Max, Now, Text };
inline constexpr std::array<BinaryPropName, 4> accessibilityValueFields{{{"min"}, {"max"}, {"now"}, {"text"}}};
constexpr const BinaryPropName &binaryField(AccessibilityValueField field)
{
  return accessibilityValueFields[static_cast<size_t>(field)];
}

enum class AccessibilityActionField : int32_t { Name, Label };
inline constexpr std::array<BinaryPropName, 2> accessibilityActionFields{{{"name"}, {"label"}}};
constexpr const BinaryPropName &binaryField(AccessibilityActionField field)
{
  return accessibilityActionFields[static_cast<size_t>(field)];
}

enum class BoxShadowField : int32_t { OffsetX, OffsetY, BlurRadius, SpreadDistance, Color, Inset };
inline constexpr std::array<BinaryPropName, 6> boxShadowFields{
    {{"offsetX"}, {"offsetY"}, {"blurRadius"}, {"spreadDistance"}, {"color"}, {"inset"}}};
constexpr const BinaryPropName &binaryField(BoxShadowField field)
{
  return boxShadowFields[static_cast<size_t>(field)];
}

/*
 * A filter is a struct with one field: its function, in FilterType order.
 */
enum class FilterField : int32_t {
  Blur,
  Brightness,
  Contrast,
  Grayscale,
  HueRotate,
  Invert,
  Opacity,
  Saturate,
  Sepia,
  DropShadow
};
enum class DropShadowField : int32_t { OffsetX, OffsetY, StandardDeviation, Color };
inline constexpr std::array<BinaryPropName, 4> dropShadowFields{
    {{"offsetX"}, {"offsetY"}, {"standardDeviation"}, {"color"}}};
inline constexpr std::array<BinaryPropName, 10> filterFields{
    {{"blur"},
     {"brightness"},
     {"contrast"},
     {"grayscale"},
     {"hueRotate"},
     {"invert"},
     {"opacity"},
     {"saturate"},
     {"sepia"},
     {"dropShadow", {}, dropShadowFields}}};
constexpr const BinaryPropName &binaryField(DropShadowField field)
{
  return dropShadowFields[static_cast<size_t>(field)];
}
constexpr const BinaryPropName &binaryField(FilterField field)
{
  return filterFields[static_cast<size_t>(field)];
}

/*
 * Linear and radial gradients share one struct. A radial size is a keyword or
 * a Point struct, a radial position an EdgeInsets struct.
 */
enum class BackgroundImageField : int32_t { Type, Direction, ColorStops, Shape, Size, Position };
enum class GradientDirectionField : int32_t { Type, Value };
enum class ColorStopField : int32_t { Color, Position };
inline constexpr std::array<std::string_view, 2> backgroundImageTypeValues{{"linear-gradient", "radial-gradient"}};
inline constexpr std::array<std::string_view, 2> gradientDirectionTypeValues{{"angle", "keyword"}};
inline constexpr std::array<std::string_view, 4> gradientKeywordValues{
    {"to top right", "to bottom right", "to top left", "to bottom left"}};
inline constexpr std::array<std::string_view, 2> radialGradientShapeValues{{"circle", "ellipse"}};
inline constexpr std::array<std::string_view, 4> radialGradientSizeValues{
    {"closest-side", "farthest-side", "closest-corner", "farthest-corner"}};
inline constexpr std::array<BinaryPropName, 2> gradientDirectionFields{
    {{"type", gradientDirectionTypeValues}, {"value", gradientKeywordValues}}};
inline constexpr std::array<BinaryPropName, 2> colorStopFields{{{"color"}, {"position"}}};
inline constexpr std::array<BinaryPropName, 6> backgroundImageFields{
    {{"type", backgroundImageTypeValues},
     {"direction", {}, gradientDirectionFields},
     {"colorStops", {}, colorStopFields},
     {"shape", radialGradientShapeValues},
     {"size", radialGradientSizeValues, pointFields},
     {"position", {}, edgeInsetsFields}}};
constexpr const BinaryPropName &binaryField(BackgroundImageField field)
{
  return backgroundImageFields[static_cast<size_t>(field)];
}
constexpr const BinaryPropName &binaryField(GradientDirectionField field)
{
  return gradientDirectionFields[static_cast<size_t>(field)];
}
constexpr const BinaryPropName &binaryField(ColorStopField field)
{
  return colorStopFields[static_cast<size_t>(field)];
}

/*
 * A background size is a keyword, or a struct whose fields are "auto" or a
 * length.
 */
enum class BackgroundSizeField : int32_t { X, Y };
inline constexpr std::array<std::string_view, 1> autoValues{{"auto"}};
inline constexpr std::array<BinaryPropName, 2> backgroundSizeFields{{{"x", autoValues}, {"y", autoValues}}};
constexpr const BinaryPropName &binaryField(BackgroundSizeField field)
{
  return backgroundSizeFields[static_cast<size_t>(field)];
}

enum class BackgroundRepeatField : int32_t { X, Y };
inline constexpr std::array<std::string_view, 4> backgroundRepeatValues{{"repeat", "space", "round", "no-repeat"}};
inline constexpr std::array<BinaryPropName, 2> backgroundRepeatFields{
    {{"x", backgroundRepeatValues}, {"y", backgroundRepeatValues}}};
constexpr const BinaryPropName &binaryField(BackgroundRepeatField field)
{
  return backgroundRepeatFields[static_cast<size_t>(field)];
}

constexpr BinaryPropFields viewPropFields(int32_t propId)
{
  switch (static_cast<ViewPropId>(propId)) {
    case ViewPropId::HitSlop:
      return edgeInsetsFields;
    case ViewPropId::NativeBackgroundAndroid:
    case ViewPropId::NativeForegroundAndroid:
      return nativeDrawableFields;
    case ViewPropId::AccessibilityState:
      return accessibilityStateFields;
    case ViewPropId::AccessibilityValue:
      return accessibilityValueFields;
    case ViewPropId::AccessibilityActions:
      return accessibilityActionFields;
    case ViewPropId::BoxShadow:
      return boxShadowFields;
    case ViewPropId::Filter:
      return filterFields;
    case ViewPropId::BackgroundImage:
      return backgroundImageFields;
    case ViewPropId::BackgroundSize:
      return backgroundSizeFields;
    case ViewPropId::BackgroundPosition:
      return edgeInsetsFields;
    case ViewPropId::BackgroundRepeat:
      return backgroundRepeatFields;
    default:
      return {};
  }
}

template <size_t N>
constexpr std::string_view componentPropName(const std::array<std::string_view, N> &names, int32_t propId)
{
  if (propId < 512) {
    return propId >= 1 && propId <= static_cast<int32_t>(viewPropNames.size()) ? viewPropNames[propId - 1]
                                                                               : std::string_view{};
  }
  return propId - 512 < static_cast<int32_t>(N) ? names[propId - 512] : std::string_view{};
}

/*
 * The props a component sends, for BinaryPropsWriter::encodes.
 */
inline BinaryPropName viewPropName(int32_t propId)
{
  return {componentPropName(std::array<std::string_view, 0>{}, propId), viewPropValues(propId), viewPropFields(propId)};
}

/*
 * The props of a component whose props BinaryPropsWriter writes, or nullptr
 * for the other components.
 */
inline BinaryPropNames binaryPropNames(std::string_view componentName)
{
  if (componentName == "View") {
    return viewPropName;
  }
  return nullptr;
}

} // namespace facebook::react
