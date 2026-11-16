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
#include <optional>
#include <span>
#include <string_view>
#include <unordered_map>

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
  OnLoadStart = 527,
  OnProgress = 528,
  OnLoad = 529,
  OnLoadEnd = 530,
  OnError = 531,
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

inline constexpr std::array<std::string_view, 20> imagePropNames{{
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
    "onLoadStart",
    "onProgress",
    "onLoad",
    "onLoadEnd",
    "onError",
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

extern const std::array<std::string_view, 2> backgroundSizeValues;

/*
 * The keywords of a Yoga length, which is otherwise a Float, a Percent or null.
 */
enum class YogaKeyword : int32_t { Auto, MaxContent, FitContent, Stretch };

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

constexpr std::string_view propName(ViewPropId id)
{
  return viewPropNames[static_cast<size_t>(id) - 1];
}

/*
 * The structs of the View props. The read functions in
 * BaseViewManagerBinaryProps.kt mirror these tables.
 */
enum class NativeDrawableField : int32_t { Attribute, Type, RippleRadius, Color, Alpha, Borderless };
enum class PlatformColorField : int32_t { ResourcePaths, Fallback };

enum class AccessibilityStateField : int32_t { Disabled, Selected, Busy, Expanded, Checked };

enum class AccessibilityValueField : int32_t { Min, Max, Now, Text };

enum class AccessibilityActionField : int32_t { Name, Label };

enum class BoxShadowField : int32_t { OffsetX, OffsetY, BlurRadius, SpreadDistance, Color, Inset };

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

enum class BackgroundImageField : int32_t {
  Type,
  Direction,
  ColorStops,
  Shape,
  Size,
  Position,
  From,
  Uri,
  IntrinsicWidth,
  IntrinsicHeight
};
enum class GradientDirectionField : int32_t { Type, Value };
enum class ColorStopField : int32_t { Color, Position };

/*
 * A background size is a keyword, or a struct whose fields are "auto" or a
 * length.
 */
enum class BackgroundSizeField : int32_t { X, Y };

enum class BackgroundRepeatField : int32_t { X, Y };

/*
 * The layouts of the structs, for their binaryStructDescriptor overloads.
 */
extern const BinaryStructDescriptor platformColorLayout;

extern const BinaryStructDescriptor nativeDrawableLayout;
extern const BinaryStructDescriptor accessibilityStateLayout;
extern const BinaryStructDescriptor accessibilityValueLayout;
extern const BinaryStructDescriptor accessibilityActionLayout;
extern const BinaryStructDescriptor boxShadowLayout;
extern const BinaryStructDescriptor dropShadowLayout;
extern const BinaryStructDescriptor filterLayout;
extern const BinaryStructDescriptor colorStopLayout;
extern const BinaryStructDescriptor gradientDirectionLayout;
extern const BinaryStructDescriptor radialDimensionsLayout;
extern const BinaryStructDescriptor backgroundPositionLayout;
extern const BinaryStructDescriptor backgroundImageLayout;
extern const BinaryStructDescriptor backgroundSizeLayout;
extern const BinaryStructDescriptor backgroundRepeatLayout;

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

/*
 * An image source. Its headers are a map.
 */
enum class ImageSourceField : int32_t { Type, Uri, Bundle, Scale, Width, Height, Body, Method, Cache, Headers };

enum class MaintainVisibleContentPositionField : int32_t { MinIndexForVisible, AutoscrollToTopThreshold };

extern const BinaryStructDescriptor imageSourceLayout;
inline constexpr BinaryValueDescriptor imageSourceValue{BinaryValueKind::Struct, &imageSourceLayout};

extern const BinaryStructDescriptor maintainVisibleContentPositionLayout;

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
 * The props a component sends, for the binary record reader.
 */
std::optional<ViewPropId> viewPropId(std::string_view name);

BinaryPropName viewPropName(int32_t propId);

/*
 * The View props among a component's prop names, found at compile time.
 */
template <size_t N>
struct ViewPropIds {
  std::array<int32_t, N> ids{};
  size_t size{};

  constexpr std::span<const int32_t> span() const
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
        result.ids[result.size++] = static_cast<int32_t>(i + 1);
      }
    }
  }
  return result;
}

/*
 * The props of a component whose props BinaryPropsWriter writes, or nullptr
 * for the other components.
 */
BinaryPropNames binaryPropNames(std::string_view componentName);

} // namespace facebook::react
