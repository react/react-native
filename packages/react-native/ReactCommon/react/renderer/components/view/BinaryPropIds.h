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

enum class ParagraphPropId : int32_t {
  Color = 512,
  FontFamily = 513,
  FontSize = 514,
  FontSizeMultiplier = 515,
  FontWeight = 516,
  FontStyle = 517,
  FontVariant = 518,
  FontVariationSettings = 519,
  AllowFontScaling = 520,
  MaxFontSizeMultiplier = 521,
  DynamicTypeRamp = 522,
  LetterSpacing = 523,
  TextTransform = 524,
  LineHeight = 525,
  TextAlign = 526,
  BaseWritingDirection = 527,
  LineBreakStrategyIOS = 528,
  LineBreakModeIOS = 529,
  TextDecorationColor = 530,
  TextDecorationLine = 531,
  TextDecorationStyle = 532,
  TextShadowOffset = 533,
  TextShadowRadius = 534,
  TextShadowColor = 535,
  IsHighlighted = 536,
  IsPressable = 537,
  NumberOfLines = 538,
  EllipsizeMode = 539,
  TextBreakStrategy = 540,
  AdjustsFontSizeToFit = 541,
  MinimumFontScale = 542,
  MinimumFontSize = 543,
  IncludeFontPadding = 544,
  AndroidHyphenationFrequency = 545,
  TextAlignVertical = 546,
  Selectable = 547,
  OnTextLayout = 548,
  Disabled = 549,
  SelectionColor = 550,
  DataDetectorType = 551,
  LineBreak = 552,
  WordBreak = 553,
};

enum class ImagePropId : int32_t {
  Source = 512,
  Headers = 513,
  DefaultSource = 514,
  LoadingIndicatorSrc = 515,
  ResizeMode = 516,
  BlurRadius = 517,
  CapInsets = 518,
  TintColor = 519,
  InternalAnalyticTag = 520,
  ResizeMethod = 521,
  ResizeMultiplier = 522,
  ShouldNotifyLoadEvents = 523,
  OverlayColor = 524,
  FadeDuration = 525,
  ProgressiveRenderingEnabled = 526,
};

enum class ScrollViewPropId : int32_t {
  AlwaysBounceHorizontal = 512,
  AlwaysBounceVertical = 513,
  Bounces = 514,
  BouncesZoom = 515,
  CanCancelContentTouches = 516,
  CenterContent = 517,
  AutomaticallyAdjustContentInsets = 518,
  AutomaticallyAdjustsScrollIndicatorInsets = 519,
  AutomaticallyAdjustKeyboardInsets = 520,
  DecelerationRate = 521,
  EndDraggingSensitivityMultiplier = 522,
  DirectionalLockEnabled = 523,
  IndicatorStyle = 524,
  KeyboardDismissMode = 525,
  MaintainVisibleContentPosition = 526,
  MaximumZoomScale = 527,
  MinimumZoomScale = 528,
  ScrollEnabled = 529,
  PagingEnabled = 530,
  PinchGestureEnabled = 531,
  ScrollsToTop = 532,
  ShowsHorizontalScrollIndicator = 533,
  ShowsVerticalScrollIndicator = 534,
  PersistentScrollbar = 535,
  Horizontal = 536,
  ScrollEventThrottle = 537,
  ZoomScale = 538,
  ContentInset = 539,
  ContentOffset = 540,
  ScrollIndicatorInsets = 541,
  SnapToInterval = 542,
  SnapToAlignment = 543,
  DisableIntervalMomentum = 544,
  SnapToOffsets = 545,
  SnapToStart = 546,
  SnapToEnd = 547,
  ContentInsetAdjustmentBehavior = 548,
  ScrollToOverflowEnabled = 549,
  IsInvertedVirtualizedList = 550,
  SendMomentumEvents = 551,
  NestedScrollEnabled = 552,
  FadingEdgeLength = 553,
  OverScrollMode = 554,
  EndFillColor = 555,
  ScrollsChildToFocus = 556,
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


inline constexpr std::array<std::string_view, 42> paragraphPropNames{{
    "color",
    "fontFamily",
    "fontSize",
    "fontSizeMultiplier",
    "fontWeight",
    "fontStyle",
    "fontVariant",
    "fontVariationSettings",
    "allowFontScaling",
    "maxFontSizeMultiplier",
    "dynamicTypeRamp",
    "letterSpacing",
    "textTransform",
    "lineHeight",
    "textAlign",
    "baseWritingDirection",
    "lineBreakStrategyIOS",
    "lineBreakModeIOS",
    "textDecorationColor",
    "textDecorationLine",
    "textDecorationStyle",
    "textShadowOffset",
    "textShadowRadius",
    "textShadowColor",
    "isHighlighted",
    "isPressable",
    "numberOfLines",
    "ellipsizeMode",
    "textBreakStrategy",
    "adjustsFontSizeToFit",
    "minimumFontScale",
    "minimumFontSize",
    "includeFontPadding",
    "android_hyphenationFrequency",
    "textAlignVertical",
    "selectable",
    "onTextLayout",
    "disabled",
    "selectionColor",
    "dataDetectorType",
    "lineBreak",
    "wordBreak",
}};

inline constexpr std::array<std::string_view, 15> imagePropNames{{
    "source",
    "headers",
    "defaultSource",
    "loadingIndicatorSrc",
    "resizeMode",
    "blurRadius",
    "capInsets",
    "tintColor",
    "internal_analyticTag",
    "resizeMethod",
    "resizeMultiplier",
    "shouldNotifyLoadEvents",
    "overlayColor",
    "fadeDuration",
    "progressiveRenderingEnabled",
}};

inline constexpr std::array<std::string_view, 45> scrollViewPropNames{{
    "alwaysBounceHorizontal",
    "alwaysBounceVertical",
    "bounces",
    "bouncesZoom",
    "canCancelContentTouches",
    "centerContent",
    "automaticallyAdjustContentInsets",
    "automaticallyAdjustsScrollIndicatorInsets",
    "automaticallyAdjustKeyboardInsets",
    "decelerationRate",
    "endDraggingSensitivityMultiplier",
    "directionalLockEnabled",
    "indicatorStyle",
    "keyboardDismissMode",
    "maintainVisibleContentPosition",
    "maximumZoomScale",
    "minimumZoomScale",
    "scrollEnabled",
    "pagingEnabled",
    "pinchGestureEnabled",
    "scrollsToTop",
    "showsHorizontalScrollIndicator",
    "showsVerticalScrollIndicator",
    "persistentScrollbar",
    "horizontal",
    "scrollEventThrottle",
    "zoomScale",
    "contentInset",
    "contentOffset",
    "scrollIndicatorInsets",
    "snapToInterval",
    "snapToAlignment",
    "disableIntervalMomentum",
    "snapToOffsets",
    "snapToStart",
    "snapToEnd",
    "contentInsetAdjustmentBehavior",
    "scrollToOverflowEnabled",
    "isInvertedVirtualizedList",
    "sendMomentumEvents",
    "nestedScrollEnabled",
    "fadingEdgeLength",
    "overScrollMode",
    "endFillColor",
    "scrollsChildToFocus",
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
inline constexpr std::array<std::string_view, 40> accessibilityRoleValues{
    {"none",        "button",    "dropdownlist", "togglebutton",  "link",     "search",      "image",
     "keyboardkey", "text",      "adjustable",   "imagebutton",   "header",   "summary",     "alert",
     "checkbox",    "combobox",  "menu",         "menubar",       "menuitem", "progressbar", "radio",
     "radiogroup",  "scrollbar", "spinbutton",   "switch",        "tab",      "tabbar",      "tablist",
     "timer",       "list",      "toolbar",      "grid",          "pager",    "scrollview",  "horizontalscrollview",
     "viewgroup",   "webview",   "drawerlayout", "slidingdrawer", "iconmenu"}};
inline constexpr std::array<std::string_view, 2> backgroundSizeValues{{"cover", "contain"}};
inline constexpr std::array<std::string_view, 2> isolationValues{{"auto", "isolate"}};
inline constexpr std::array<std::string_view, 36> cursorValues{
    {"auto",        "alias",    "all-scroll", "cell",      "col-resize",  "context-menu", "copy", "crosshair",
     "default",     "e-resize", "ew-resize",  "grab",      "grabbing",    "help",         "move", "ne-resize",
     "nesw-resize", "n-resize", "ns-resize",  "nw-resize", "nwse-resize", "no-drop",      "none", "not-allowed",
     "pointer",     "progress", "row-resize", "s-resize",  "se-resize",   "sw-resize",    "text", "url",
     "w-resize",    "wait",     "zoom-in",    "zoom-out"}};
inline constexpr std::array<std::string_view, 11> alignValues{
    {"auto",
     "flex-start",
     "center",
     "flex-end",
     "stretch",
     "baseline",
     "space-between",
     "space-around",
     "space-evenly",
     "start",
     "end"}};
inline constexpr std::array<std::string_view, 2> boxSizingValues{{"border-box", "content-box"}};
inline constexpr std::array<std::string_view, 4> displayValues{{"flex", "none", "contents", "grid"}};
inline constexpr std::array<std::string_view, 4> flexDirectionValues{
    {"column", "column-reverse", "row", "row-reverse"}};
inline constexpr std::array<std::string_view, 3> flexWrapValues{{"nowrap", "wrap", "wrap-reverse"}};
inline constexpr std::array<std::string_view, 10> justifyContentValues{
    {"auto",
     "flex-start",
     "center",
     "flex-end",
     "space-between",
     "space-around",
     "space-evenly",
     "stretch",
     "start",
     "end"}};
inline constexpr std::array<std::string_view, 3> positionValues{{"static", "relative", "absolute"}};
inline constexpr std::array<std::string_view, 3> directionValues{{"inherit", "ltr", "rtl"}};
inline constexpr std::array<std::string_view, 2> borderCurveValues{{"circular", "continuous"}};

/*
 * The keywords of a Yoga length, which is otherwise a Float, a Percent or null.
 */
enum class YogaKeyword : int32_t { Auto, MaxContent, FitContent, Stretch };
inline constexpr std::array<std::string_view, 4> yogaKeywordValues{{"auto", "max-content", "fit-content", "stretch"}};

constexpr std::span<const std::string_view> viewPropValues(int32_t propId)
{
  switch (static_cast<ViewPropId>(propId)) {
    case ViewPropId::Role:
      return roleValues;
    case ViewPropId::OutlineStyle:
    case ViewPropId::BorderStyle:
    case ViewPropId::BorderLeftStyle:
    case ViewPropId::BorderRightStyle:
    case ViewPropId::BorderTopStyle:
    case ViewPropId::BorderBottomStyle:
    case ViewPropId::BorderEndStyle:
    case ViewPropId::BorderStartStyle:
    case ViewPropId::BorderBlockStyle:
    case ViewPropId::BorderBlockEndStyle:
    case ViewPropId::BorderBlockStartStyle:
    case ViewPropId::BorderHorizontalStyle:
    case ViewPropId::BorderVerticalStyle:
      return borderStyleValues;
    case ViewPropId::MixBlendMode:
      return mixBlendModeValues;
    case ViewPropId::PointerEvents:
      return pointerEventsValues;
    case ViewPropId::Overflow:
    case ViewPropId::Scroll:
    case ViewPropId::StyleOverflow:
      return overflowValues;
    case ViewPropId::BackfaceVisibility:
      return backfaceVisibilityValues;
    case ViewPropId::AccessibilityLiveRegion:
      return accessibilityLiveRegionValues;
    case ViewPropId::ImportantForAccessibility:
      return importantForAccessibilityValues;
    case ViewPropId::BackgroundSize:
      return backgroundSizeValues;
    case ViewPropId::AccessibilityRole:
      return accessibilityRoleValues;
    case ViewPropId::Isolation:
      return isolationValues;
    case ViewPropId::Cursor:
      return cursorValues;
    case ViewPropId::AlignContent:
    case ViewPropId::AlignItems:
    case ViewPropId::AlignSelf:
      return alignValues;
    case ViewPropId::BoxSizing:
      return boxSizingValues;
    case ViewPropId::Display:
      return displayValues;
    case ViewPropId::FlexDirection:
      return flexDirectionValues;
    case ViewPropId::FlexWrap:
      return flexWrapValues;
    case ViewPropId::JustifyContent:
      return justifyContentValues;
    case ViewPropId::PositionType:
      return positionValues;
    case ViewPropId::Direction:
      return directionValues;
    case ViewPropId::BorderCurve:
    case ViewPropId::BorderTopLeftCurve:
    case ViewPropId::BorderTopRightCurve:
    case ViewPropId::BorderBottomRightCurve:
    case ViewPropId::BorderBottomLeftCurve:
    case ViewPropId::BorderTopStartCurve:
    case ViewPropId::BorderTopEndCurve:
    case ViewPropId::BorderBottomStartCurve:
    case ViewPropId::BorderBottomEndCurve:
    case ViewPropId::BorderEndEndCurve:
    case ViewPropId::BorderEndStartCurve:
    case ViewPropId::BorderStartEndCurve:
    case ViewPropId::BorderStartStartCurve:
      return borderCurveValues;
    case ViewPropId::Width:
    case ViewPropId::Height:
    case ViewPropId::MinWidth:
    case ViewPropId::MinHeight:
    case ViewPropId::MaxWidth:
    case ViewPropId::MaxHeight:
    case ViewPropId::FlexBasis:
    case ViewPropId::RowGap:
    case ViewPropId::ColumnGap:
    case ViewPropId::Margin:
    case ViewPropId::MarginLeft:
    case ViewPropId::MarginTop:
    case ViewPropId::MarginRight:
    case ViewPropId::MarginBottom:
    case ViewPropId::MarginStart:
    case ViewPropId::MarginEnd:
    case ViewPropId::MarginHorizontal:
    case ViewPropId::MarginVertical:
    case ViewPropId::Padding:
    case ViewPropId::PaddingLeft:
    case ViewPropId::PaddingTop:
    case ViewPropId::PaddingRight:
    case ViewPropId::PaddingBottom:
    case ViewPropId::PaddingStart:
    case ViewPropId::PaddingEnd:
    case ViewPropId::PaddingHorizontal:
    case ViewPropId::PaddingVertical:
    case ViewPropId::Left:
    case ViewPropId::Top:
    case ViewPropId::Right:
    case ViewPropId::Bottom:
    case ViewPropId::Start:
    case ViewPropId::End:
    case ViewPropId::Inset:
    case ViewPropId::InsetBlock:
    case ViewPropId::InsetInline:
      return yogaKeywordValues;
    default:
      return {};
  }
}

inline constexpr std::array<std::string_view, 9> fontWeightValues{
    {"100", "200", "300", "400", "500", "600", "700", "800", "900"}};
inline constexpr std::array<std::string_view, 3> fontStyleValues{{"normal", "italic", "oblique"}};
inline constexpr std::array<std::string_view, 11> dynamicTypeRampValues{
    {"caption2",
     "caption1",
     "footnote",
     "subheadline",
     "callout",
     "body",
     "headline",
     "title3",
     "title2",
     "title1",
     "largeTitle"}};
inline constexpr std::array<std::string_view, 5> textTransformValues{
    {"none", "uppercase", "lowercase", "capitalize", "unset"}};
inline constexpr std::array<std::string_view, 7> textAlignValues{
    {"auto", "left", "center", "right", "justified", "start", "end"}};
inline constexpr std::array<std::string_view, 3> baseWritingDirectionValues{{"auto", "ltr", "rtl"}};
inline constexpr std::array<std::string_view, 4> lineBreakStrategyValues{
    {"none", "push-out", "hangul-word", "standard"}};
inline constexpr std::array<std::string_view, 6> lineBreakModeValues{
    {"wordWrapping", "char", "clip", "head", "middle", "tail"}};
inline constexpr std::array<std::string_view, 4> textDecorationLineValues{
    {"none", "underline", "strikethrough", "underline-strikethrough"}};
inline constexpr std::array<std::string_view, 5> textDecorationStyleValues{
    {"solid", "double", "dotted", "dashed", "wavy"}};
inline constexpr std::array<std::string_view, 4> ellipsizeModeValues{{"clip", "head", "tail", "middle"}};
inline constexpr std::array<std::string_view, 3> textBreakStrategyValues{{"simple", "highQuality", "balanced"}};
inline constexpr std::array<std::string_view, 3> hyphenationFrequencyValues{{"none", "normal", "full"}};
inline constexpr std::array<std::string_view, 4> lineBreakValues{{"auto", "loose", "normal", "strict"}};
inline constexpr std::array<std::string_view, 2> wordBreakValues{{"normal", "auto-phrase"}};
inline constexpr std::array<std::string_view, 4> textAlignVerticalValues{{"auto", "top", "bottom", "center"}};
inline constexpr std::array<std::string_view, 5> dataDetectorTypeValues{
    {"all", "email", "link", "none", "phoneNumber"}};

constexpr std::span<const std::string_view> paragraphPropValues(int32_t propId)
{
  switch (static_cast<ParagraphPropId>(propId)) {
    case ParagraphPropId::FontWeight:
      return fontWeightValues;
    case ParagraphPropId::FontStyle:
      return fontStyleValues;
    case ParagraphPropId::DynamicTypeRamp:
      return dynamicTypeRampValues;
    case ParagraphPropId::TextTransform:
      return textTransformValues;
    case ParagraphPropId::TextAlign:
      return textAlignValues;
    case ParagraphPropId::BaseWritingDirection:
      return baseWritingDirectionValues;
    case ParagraphPropId::LineBreakStrategyIOS:
      return lineBreakStrategyValues;
    case ParagraphPropId::LineBreakModeIOS:
      return lineBreakModeValues;
    case ParagraphPropId::TextDecorationLine:
      return textDecorationLineValues;
    case ParagraphPropId::TextDecorationStyle:
      return textDecorationStyleValues;
    case ParagraphPropId::EllipsizeMode:
      return ellipsizeModeValues;
    case ParagraphPropId::TextBreakStrategy:
      return textBreakStrategyValues;
    case ParagraphPropId::AndroidHyphenationFrequency:
      return hyphenationFrequencyValues;
    case ParagraphPropId::LineBreak:
      return lineBreakValues;
    case ParagraphPropId::WordBreak:
      return wordBreakValues;
    case ParagraphPropId::TextAlignVertical:
      return textAlignVerticalValues;
    case ParagraphPropId::DataDetectorType:
      return dataDetectorTypeValues;
    default:
      return {};
  }
}

inline constexpr std::array<std::string_view, 6> resizeModeValues{
    {"cover", "contain", "stretch", "center", "repeat", "none"}};

constexpr std::span<const std::string_view> imagePropValues(int32_t propId)
{
  switch (static_cast<ImagePropId>(propId)) {
    case ImagePropId::ResizeMode:
      return resizeModeValues;
    default:
      return {};
  }
}

inline constexpr std::array<std::string_view, 3> indicatorStyleValues{{"default", "black", "white"}};
inline constexpr std::array<std::string_view, 3> keyboardDismissModeValues{{"none", "on-drag", "interactive"}};
inline constexpr std::array<std::string_view, 3> snapToAlignmentValues{{"start", "center", "end"}};
inline constexpr std::array<std::string_view, 4> contentInsetAdjustmentBehaviorValues{
    {"never", "automatic", "scrollableAxes", "always"}};

constexpr std::span<const std::string_view> scrollViewPropValues(int32_t propId)
{
  switch (static_cast<ScrollViewPropId>(propId)) {
    case ScrollViewPropId::IndicatorStyle:
      return indicatorStyleValues;
    case ScrollViewPropId::KeyboardDismissMode:
      return keyboardDismissModeValues;
    case ScrollViewPropId::SnapToAlignment:
      return snapToAlignmentValues;
    case ScrollViewPropId::ContentInsetAdjustmentBehavior:
      return contentInsetAdjustmentBehaviorValues;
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
    case ViewPropId::ShadowOffset:
      return sizeFields;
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

constexpr std::string_view propName(ParagraphPropId id)
{
  return paragraphPropNames[static_cast<size_t>(id) - 512];
}

constexpr std::string_view propName(ImagePropId id)
{
  return imagePropNames[static_cast<size_t>(id) - 512];
}

constexpr std::string_view propName(ScrollViewPropId id)
{
  return scrollViewPropNames[static_cast<size_t>(id) - 512];
}

constexpr BinaryPropFields paragraphPropFields(int32_t propId)
{
  return static_cast<ParagraphPropId>(propId) == ParagraphPropId::TextShadowOffset ? BinaryPropFields{sizeFields}
                                                                                   : BinaryPropFields{};
}

/*
 * An image source. Its headers are a map.
 */
enum class ImageSourceField : int32_t { Type, Uri, Bundle, Scale, Width, Height, Body, Method, Cache, Headers };
inline constexpr std::array<std::string_view, 3> imageSourceTypeValues{{"invalid", "remote", "local"}};
inline constexpr std::array<std::string_view, 4> imageSourceCacheValues{
    {"default", "reload", "force-cache", "only-if-cached"}};
inline constexpr std::array<BinaryPropName, 10> imageSourceFields{
    {{"type", imageSourceTypeValues},
     {"uri"},
     {"bundle"},
     {"scale"},
     {"width"},
     {"height"},
     {"body"},
     {"method"},
     {"cache", imageSourceCacheValues},
     {"headers"}}};
constexpr const BinaryPropName &binaryField(ImageSourceField field)
{
  return imageSourceFields[static_cast<size_t>(field)];
}

constexpr BinaryPropFields imagePropFields(int32_t propId)
{
  switch (static_cast<ImagePropId>(propId)) {
    case ImagePropId::Source:
    case ImagePropId::DefaultSource:
    case ImagePropId::LoadingIndicatorSrc:
      return imageSourceFields;
    case ImagePropId::CapInsets:
      return edgeInsetsFields;
    default:
      return {};
  }
}

enum class MaintainVisibleContentPositionField : int32_t { MinIndexForVisible, AutoscrollToTopThreshold };
inline constexpr std::array<BinaryPropName, 2> maintainVisibleContentPositionFields{
    {{"minIndexForVisible"}, {"autoscrollToTopThreshold"}}};
constexpr const BinaryPropName &binaryField(MaintainVisibleContentPositionField field)
{
  return maintainVisibleContentPositionFields[static_cast<size_t>(field)];
}

constexpr BinaryPropFields scrollViewPropFields(int32_t propId)
{
  switch (static_cast<ScrollViewPropId>(propId)) {
    case ScrollViewPropId::MaintainVisibleContentPosition:
      return maintainVisibleContentPositionFields;
    case ScrollViewPropId::ContentInset:
    case ScrollViewPropId::ScrollIndicatorInsets:
      return edgeInsetsFields;
    case ScrollViewPropId::ContentOffset:
      return pointFields;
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

inline BinaryPropName paragraphPropName(int32_t propId)
{
  if (propId < 512) {
    return viewPropName(propId);
  }
  return {componentPropName(paragraphPropNames, propId), paragraphPropValues(propId), paragraphPropFields(propId)};
}

inline BinaryPropName imagePropName(int32_t propId)
{
  if (propId < 512) {
    return viewPropName(propId);
  }
  return {componentPropName(imagePropNames, propId), imagePropValues(propId), imagePropFields(propId)};
}

inline BinaryPropName scrollViewPropName(int32_t propId)
{
  if (propId < 512) {
    return viewPropName(propId);
  }
  return {componentPropName(scrollViewPropNames, propId), scrollViewPropValues(propId), scrollViewPropFields(propId)};
}

/*
 * The View props among a component's prop names, found at compile time.
 */
template <size_t N>
struct ViewPropIds {
  std::array<ViewPropId, N> ids{};
  size_t size{};

  constexpr std::span<const ViewPropId> span() const
  {
    return {ids.data(), size};
  }
};

template <size_t N>
consteval ViewPropIds<N> viewPropIds(const std::array<std::string_view, N> &names)
{
  ViewPropIds<N> result;
  for (auto name : names) {
    for (size_t i = 0; i < viewPropNames.size(); i++) {
      if (viewPropNames[i] == name) {
        result.ids[result.size++] = static_cast<ViewPropId>(i + 1);
      }
    }
  }
  return result;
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
  if (componentName == "Paragraph") {
    return paragraphPropName;
  }
  if (componentName == "Image") {
    return imagePropName;
  }
  if (componentName == "ScrollView") {
    return scrollViewPropName;
  }
  return nullptr;
}

} // namespace facebook::react
