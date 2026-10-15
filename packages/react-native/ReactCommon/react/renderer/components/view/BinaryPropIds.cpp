/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "BinaryPropIds.h"

#include <unordered_map>

namespace facebook::react {

/*
 * The strings of the enum props, which BinaryPropsWriter::setEnum writes as
 * the index of their string. BinaryPropIds.kt mirrors these tables.
 */
constexpr std::array<std::string_view, 65> roleValues{
    {"alert",        "alertdialog", "application",   "article",
     "banner",       "button",      "cell",          "checkbox",
     "columnheader", "combobox",    "complementary", "contentinfo",
     "definition",   "dialog",      "directory",     "document",
     "feed",         "figure",      "form",          "grid",
     "group",        "heading",     "img",           "link",
     "list",         "listitem",    "log",           "main",
     "marquee",      "math",        "menu",          "menubar",
     "menuitem",     "meter",       "navigation",    "none",
     "note",         "option",      "presentation",  "progressbar",
     "radio",        "radiogroup",  "region",        "row",
     "rowgroup",     "rowheader",   "scrollbar",     "searchbox",
     "separator",    "slider",      "spinbutton",    "status",
     "summary",      "switch",      "tab",           "table",
     "tablist",      "tabpanel",    "term",          "timer",
     "toolbar",      "tooltip",     "tree",          "treegrid",
     "treeitem"}};
constexpr std::array<std::string_view, 3> borderStyleValues{
    {"solid", "dotted", "dashed"}};
constexpr std::array<std::string_view, 17> mixBlendModeValues{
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
constexpr std::array<std::string_view, 4> pointerEventsValues{
    {"auto", "none", "box-none", "box-only"}};
constexpr std::array<std::string_view, 3> overflowValues{
    {"visible", "hidden", "scroll"}};
constexpr std::array<std::string_view, 3> backfaceVisibilityValues{
    {"auto", "visible", "hidden"}};
constexpr std::array<std::string_view, 3> accessibilityLiveRegionValues{
    {"none", "polite", "assertive"}};
constexpr std::array<std::string_view, 4> importantForAccessibilityValues{
    {"auto", "yes", "no", "no-hide-descendants"}};
constexpr std::array<std::string_view, 2> backgroundSizeValues{
    {"cover", "contain"}};

static constexpr std::span<const std::string_view> viewPropValues(
    int32_t propId) {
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
constexpr std::array<std::string_view, 2> nativeDrawableTypeValues{
    {"RippleAndroid", "ThemeAttrAndroid"}};
constexpr std::array<std::string_view, 2> accessibilityCheckedValues{
    {"mixed", "none"}};
constexpr std::array<std::string_view, 4> backgroundImageTypeValues{
    {"linear-gradient", "radial-gradient", "conic-gradient", "url"}};
constexpr std::array<std::string_view, 2> gradientDirectionTypeValues{
    {"angle", "keyword"}};
constexpr std::array<std::string_view, 4> gradientKeywordValues{
    {"to top right", "to bottom right", "to top left", "to bottom left"}};
constexpr std::array<std::string_view, 2> radialGradientShapeValues{
    {"circle", "ellipse"}};
constexpr std::array<std::string_view, 4> radialGradientSizeValues{
    {"closest-side", "farthest-side", "closest-corner", "farthest-corner"}};
constexpr std::array<std::string_view, 1> autoValues{{"auto"}};
constexpr std::array<std::string_view, 4> backgroundRepeatValues{
    {"repeat", "space", "round", "no-repeat"}};

constexpr BinaryValueDescriptor binaryStrings{
    BinaryValueKind::Array,
    nullptr,
    &binaryString};
constexpr std::array<BinaryStructField, 2> platformColorLayoutFields{{
    {0, "resource_paths", binaryStrings, false},
    {1, "fallback", binaryString, true},
}};
constexpr BinaryStructDescriptor platformColorLayout =
    makeBinaryStructDescriptor<platformColorLayoutFields>();
constexpr BinaryValueDescriptor platformColorValue{
    BinaryValueKind::Struct,
    &platformColorLayout};
constexpr std::array<BinaryValueDescriptor, 2> nativeDrawableColorArms{
    {binaryInt32, platformColorValue}};
constexpr BinaryValueDescriptor nativeDrawableColor{
    BinaryValueKind::Union,
    nullptr,
    nullptr,
    nativeDrawableColorArms};
constexpr BinaryValueDescriptor nativeDrawableType{
    BinaryValueKind::Enum,
    nullptr,
    nullptr,
    {},
    nativeDrawableTypeValues};
constexpr std::array<BinaryStructField, 6> nativeDrawableLayoutFields{{
    {0, "attribute", binaryString, false},
    {1, "type", nativeDrawableType, false},
    {2, "rippleRadius", binaryFloat32, true},
    {3, "color", nativeDrawableColor, true},
    {4, "alpha", binaryFloat32, true},
    {5, "borderless", binaryBool, false},
}};
constexpr BinaryStructDescriptor nativeDrawableLayout =
    makeBinaryStructDescriptor<nativeDrawableLayoutFields>();
constexpr BinaryValueDescriptor nativeDrawableValue{
    BinaryValueKind::Struct,
    &nativeDrawableLayout};
constexpr BinaryValueDescriptor accessibilityCheckedKeyword{
    BinaryValueKind::Enum,
    nullptr,
    nullptr,
    {},
    accessibilityCheckedValues};
constexpr std::array<BinaryValueDescriptor, 2> accessibilityCheckedArms{
    {binaryBool, accessibilityCheckedKeyword}};
constexpr BinaryValueDescriptor accessibilityChecked{
    BinaryValueKind::Union,
    nullptr,
    nullptr,
    accessibilityCheckedArms};
constexpr std::array<BinaryStructField, 5> accessibilityStateLayoutFields{{
    {0, "disabled", binaryBool, true},
    {1, "selected", binaryBool, true},
    {4, "checked", accessibilityChecked, true},
    {2, "busy", binaryBool, true},
    {3, "expanded", binaryBool, true},
}};
constexpr BinaryStructDescriptor accessibilityStateLayout =
    makeBinaryStructDescriptor<accessibilityStateLayoutFields>();
constexpr BinaryValueDescriptor accessibilityStateValue{
    BinaryValueKind::Struct,
    &accessibilityStateLayout};
constexpr std::array<BinaryStructField, 4> accessibilityValueLayoutFields{{
    {0, "min", binaryInt32, true},
    {1, "max", binaryInt32, true},
    {2, "now", binaryInt32, true},
    {3, "text", binaryString, true},
}};
constexpr BinaryStructDescriptor accessibilityValueLayout =
    makeBinaryStructDescriptor<accessibilityValueLayoutFields>();
constexpr BinaryValueDescriptor accessibilityValueDescriptor{
    BinaryValueKind::Struct,
    &accessibilityValueLayout};
constexpr std::array<BinaryStructField, 2> accessibilityActionLayoutFields{{
    {0, "name", binaryString, false},
    {1, "label", binaryString, true},
}};
constexpr BinaryStructDescriptor accessibilityActionLayout =
    makeBinaryStructDescriptor<accessibilityActionLayoutFields>();
constexpr BinaryValueDescriptor accessibilityActionValue{
    BinaryValueKind::Struct,
    &accessibilityActionLayout};
constexpr BinaryValueDescriptor accessibilityActionsValue{
    BinaryValueKind::Array,
    nullptr,
    &accessibilityActionValue};
constexpr std::array<BinaryStructField, 6> boxShadowLayoutFields{{
    {0, "offsetX", binaryFloat32, false},
    {1, "offsetY", binaryFloat32, false},
    {2, "blurRadius", binaryFloat32, false},
    {3, "spreadDistance", binaryFloat32, false},
    {4, "color", binaryInt32, true},
    {5, "inset", binaryBool, false},
}};
constexpr BinaryStructDescriptor boxShadowLayout =
    makeBinaryStructDescriptor<boxShadowLayoutFields>();
constexpr BinaryValueDescriptor boxShadowValue{
    BinaryValueKind::Struct,
    &boxShadowLayout};
constexpr BinaryValueDescriptor boxShadowsValue{
    BinaryValueKind::Array,
    nullptr,
    &boxShadowValue};
constexpr std::array<BinaryStructField, 4> dropShadowLayoutFields{{
    {0, "offsetX", binaryFloat32, false},
    {1, "offsetY", binaryFloat32, false},
    {2, "standardDeviation", binaryFloat32, false},
    {3, "color", binaryInt32, true},
}};
constexpr BinaryStructDescriptor dropShadowLayout =
    makeBinaryStructDescriptor<dropShadowLayoutFields>();
constexpr BinaryValueDescriptor dropShadowValue{
    BinaryValueKind::Struct,
    &dropShadowLayout};
constexpr std::array<BinaryStructField, 10> filterLayoutFields{{
    {0, "blur", binaryFloat32, true},
    {1, "brightness", binaryFloat32, true},
    {2, "contrast", binaryFloat32, true},
    {3, "grayscale", binaryFloat32, true},
    {4, "hueRotate", binaryFloat32, true},
    {5, "invert", binaryFloat32, true},
    {6, "opacity", binaryFloat32, true},
    {7, "saturate", binaryFloat32, true},
    {8, "sepia", binaryFloat32, true},
    {9, "dropShadow", dropShadowValue, true},
}};
constexpr BinaryStructDescriptor filterLayout =
    makeBinaryStructDescriptor<filterLayoutFields>();
constexpr BinaryValueDescriptor filterValue{
    BinaryValueKind::Struct,
    &filterLayout};
constexpr BinaryValueDescriptor filtersValue{
    BinaryValueKind::Array,
    nullptr,
    &filterValue};
constexpr std::array<BinaryValueDescriptor, 3> binaryLengthArms{
    {binaryNull, binaryFloat32, binaryPercent}};
constexpr BinaryValueDescriptor binaryLength{
    BinaryValueKind::Union,
    nullptr,
    nullptr,
    binaryLengthArms};
constexpr std::array<BinaryValueDescriptor, 2> nullableColorArms{
    {binaryNull, binaryInt32}};
constexpr BinaryValueDescriptor nullableColor{
    BinaryValueKind::Union,
    nullptr,
    nullptr,
    nullableColorArms};
constexpr std::array<BinaryStructField, 2> colorStopLayoutFields{{
    {0, "color", nullableColor, false},
    {1, "position", binaryLength, false},
}};
constexpr BinaryStructDescriptor colorStopLayout =
    makeBinaryStructDescriptor<colorStopLayoutFields>();
constexpr BinaryValueDescriptor colorStopValue{
    BinaryValueKind::Struct,
    &colorStopLayout};
constexpr BinaryValueDescriptor colorStopsValue{
    BinaryValueKind::Array,
    nullptr,
    &colorStopValue};
constexpr BinaryValueDescriptor gradientDirectionType{
    BinaryValueKind::Enum,
    nullptr,
    nullptr,
    {},
    gradientDirectionTypeValues};
constexpr BinaryValueDescriptor gradientKeyword{
    BinaryValueKind::Enum,
    nullptr,
    nullptr,
    {},
    gradientKeywordValues};
constexpr std::array<BinaryValueDescriptor, 2> gradientDirectionParameterArms{
    {binaryFloat32, gradientKeyword}};
constexpr BinaryValueDescriptor gradientDirectionParameter{
    BinaryValueKind::Union,
    nullptr,
    nullptr,
    gradientDirectionParameterArms};
constexpr std::array<BinaryStructField, 2> gradientDirectionLayoutFields{{
    {0, "type", gradientDirectionType, false},
    {1, "value", gradientDirectionParameter, false},
}};
constexpr BinaryStructDescriptor gradientDirectionLayout =
    makeBinaryStructDescriptor<gradientDirectionLayoutFields>();
constexpr BinaryValueDescriptor gradientDirectionValue{
    BinaryValueKind::Struct,
    &gradientDirectionLayout};
constexpr std::array<BinaryStructField, 2> radialDimensionsLayoutFields{{
    {0, "x", binaryLength, false},
    {1, "y", binaryLength, false},
}};
constexpr BinaryStructDescriptor radialDimensionsLayout =
    makeBinaryStructDescriptor<radialDimensionsLayoutFields>();
constexpr BinaryValueDescriptor radialDimensionsValue{
    BinaryValueKind::Struct,
    &radialDimensionsLayout};
constexpr std::array<BinaryStructField, 4> backgroundPositionLayoutFields{{
    {0, "left", binaryLength, true},
    {1, "top", binaryLength, true},
    {2, "right", binaryLength, true},
    {3, "bottom", binaryLength, true},
}};
constexpr BinaryStructDescriptor backgroundPositionLayout =
    makeBinaryStructDescriptor<backgroundPositionLayoutFields>();
constexpr BinaryValueDescriptor backgroundPositionValue{
    BinaryValueKind::Struct,
    &backgroundPositionLayout};
constexpr BinaryValueDescriptor radialSizeKeyword{
    BinaryValueKind::Enum,
    nullptr,
    nullptr,
    {},
    radialGradientSizeValues};
constexpr std::array<BinaryValueDescriptor, 3> radialSizeArms{
    {binaryNull, radialSizeKeyword, radialDimensionsValue}};
constexpr BinaryValueDescriptor radialSize{
    BinaryValueKind::Union,
    nullptr,
    nullptr,
    radialSizeArms};
constexpr BinaryValueDescriptor backgroundImageType{
    BinaryValueKind::Enum,
    nullptr,
    nullptr,
    {},
    backgroundImageTypeValues};
constexpr BinaryValueDescriptor radialShape{
    BinaryValueKind::Enum,
    nullptr,
    nullptr,
    {},
    radialGradientShapeValues};
constexpr std::array<BinaryStructField, 10> backgroundImageLayoutFields{{
    {0, "type", backgroundImageType, false},
    {1, "direction", gradientDirectionValue, true},
    {2, "colorStops", colorStopsValue, true},
    {3, "shape", radialShape, true},
    {4, "size", radialSize, true},
    {5, "position", backgroundPositionValue, true},
    {6, "from", binaryFloat32, true},
    {7, "uri", binaryString, true},
    {8, "intrinsicWidth", binaryFloat32, true},
    {9, "intrinsicHeight", binaryFloat32, true},
}};
constexpr BinaryStructDescriptor backgroundImageLayout =
    makeBinaryStructDescriptor<backgroundImageLayoutFields>();
constexpr BinaryValueDescriptor backgroundImageValue{
    BinaryValueKind::Struct,
    &backgroundImageLayout};
constexpr BinaryValueDescriptor backgroundImagesValue{
    BinaryValueKind::Array,
    nullptr,
    &backgroundImageValue};
constexpr BinaryValueDescriptor binaryAuto{
    BinaryValueKind::Enum,
    nullptr,
    nullptr,
    {},
    autoValues};
constexpr std::array<BinaryValueDescriptor, 4> binaryLengthOrAutoArms{
    {binaryNull, binaryFloat32, binaryPercent, binaryAuto}};
constexpr BinaryValueDescriptor binaryLengthOrAuto{
    BinaryValueKind::Union,
    nullptr,
    nullptr,
    binaryLengthOrAutoArms};
constexpr std::array<BinaryStructField, 2> backgroundSizeLayoutFields{{
    {0, "x", binaryLengthOrAuto, false},
    {1, "y", binaryLengthOrAuto, false},
}};
constexpr BinaryStructDescriptor backgroundSizeLayout =
    makeBinaryStructDescriptor<backgroundSizeLayoutFields>();
constexpr BinaryValueDescriptor backgroundSizeValue{
    BinaryValueKind::Struct,
    &backgroundSizeLayout};
constexpr BinaryValueDescriptor backgroundSizeKeyword{
    BinaryValueKind::Enum,
    nullptr,
    nullptr,
    {},
    backgroundSizeValues};
constexpr std::array<BinaryValueDescriptor, 2> backgroundSizeElementArms{
    {backgroundSizeKeyword, backgroundSizeValue}};
constexpr BinaryValueDescriptor backgroundSizeElement{
    BinaryValueKind::Union,
    nullptr,
    nullptr,
    backgroundSizeElementArms};
constexpr BinaryValueDescriptor backgroundSizesValue{
    BinaryValueKind::Array,
    nullptr,
    &backgroundSizeElement};
constexpr BinaryValueDescriptor backgroundRepeatKeyword{
    BinaryValueKind::Enum,
    nullptr,
    nullptr,
    {},
    backgroundRepeatValues};
constexpr std::array<BinaryStructField, 2> backgroundRepeatLayoutFields{{
    {0, "x", backgroundRepeatKeyword, false},
    {1, "y", backgroundRepeatKeyword, false},
}};
constexpr BinaryStructDescriptor backgroundRepeatLayout =
    makeBinaryStructDescriptor<backgroundRepeatLayoutFields>();
constexpr BinaryValueDescriptor backgroundRepeatValue{
    BinaryValueKind::Struct,
    &backgroundRepeatLayout};
constexpr BinaryValueDescriptor backgroundRepeatsValue{
    BinaryValueKind::Array,
    nullptr,
    &backgroundRepeatValue};
constexpr BinaryValueDescriptor backgroundPositionsValue{
    BinaryValueKind::Array,
    nullptr,
    &backgroundPositionValue};

std::optional<ViewPropId> viewPropId(std::string_view name) {
  static const auto ids = [] {
    std::unordered_map<std::string_view, ViewPropId> result;
    result.reserve(viewPropNames.size());
    for (size_t i = 0; i < viewPropNames.size(); ++i)
      result.emplace(viewPropNames[i], static_cast<ViewPropId>(i + 1));
    return result;
  }();
  auto entry = ids.find(name);
  if (entry == ids.end())
    return std::nullopt;
  return entry->second;
}

static const BinaryValueDescriptor* viewPropLayout(int32_t propId) {
  switch (static_cast<ViewPropId>(propId)) {
    case ViewPropId::HitSlop:
      return &edgeInsetsValue;
    case ViewPropId::NativeBackgroundAndroid:
      return &nativeDrawableValue;
    case ViewPropId::NativeForegroundAndroid:
      return &nativeDrawableValue;
    case ViewPropId::AccessibilityState:
      return &accessibilityStateValue;
    case ViewPropId::AccessibilityValue:
      return &accessibilityValueDescriptor;
    case ViewPropId::AccessibilityActions:
      return &accessibilityActionsValue;
    case ViewPropId::BoxShadow:
      return &boxShadowsValue;
    case ViewPropId::Filter:
      return &filtersValue;
    case ViewPropId::BackgroundImage:
      return &backgroundImagesValue;
    case ViewPropId::BackgroundSize:
      return &backgroundSizesValue;
    case ViewPropId::BackgroundPosition:
      return &backgroundPositionsValue;
    case ViewPropId::BackgroundRepeat:
      return &backgroundRepeatsValue;
    default:
      return nullptr;
  }
}

BinaryPropName viewPropName(int32_t propId) {
  return {
      componentPropName(std::array<std::string_view, 0>{}, propId),
      viewPropValues(propId),
      viewPropLayout(propId)};
}

BinaryPropNames binaryPropNames(std::string_view componentName) {
  if (componentName == "View") {
    return viewPropName;
  }
  return nullptr;
}

} // namespace facebook::react
