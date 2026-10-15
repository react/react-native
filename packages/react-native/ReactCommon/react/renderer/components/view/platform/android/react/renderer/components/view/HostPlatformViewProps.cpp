/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "HostPlatformViewProps.h"

#include <algorithm>
#include <typeinfo>

#include <react/renderer/components/view/DynamicPropsSink.h>
#include <react/renderer/components/view/accessibilityPropsConversions.h>
#include <react/renderer/components/view/conversions.h>
#include <react/renderer/components/view/propsConversions.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#include <react/renderer/core/graphicsConversions.h>
#include <react/renderer/core/propsConversions.h>
#include <react/renderer/graphics/TransformUtils.h>

namespace facebook::react {

HostPlatformViewProps::HostPlatformViewProps(
    const PropsParserContext& context,
    const HostPlatformViewProps& sourceProps,
    const RawProps& rawProps,
    const std::function<bool(const std::string&)>& filterObjectKeys)
    : BaseViewProps(context, sourceProps, rawProps, filterObjectKeys),
      elevation(convertRawProp(
          context,
          rawProps,
          "elevation",
          sourceProps.elevation,
          {})),
      nativeBackground(convertRawProp(
          context,
          rawProps,
          "nativeBackgroundAndroid",
          sourceProps.nativeBackground,
          {})),
      nativeForeground(convertRawProp(
          context,
          rawProps,
          "nativeForegroundAndroid",
          sourceProps.nativeForeground,
          {})),
      focusable(convertRawProp(
          context,
          rawProps,
          "focusable",
          sourceProps.focusable,
          {})),
      needsOffscreenAlphaCompositing(convertRawProp(
          context,
          rawProps,
          "needsOffscreenAlphaCompositing",
          sourceProps.needsOffscreenAlphaCompositing,
          {})),
      renderToHardwareTextureAndroid(convertRawProp(
          context,
          rawProps,
          "renderToHardwareTextureAndroid",
          sourceProps.renderToHardwareTextureAndroid,
          {})),
      screenReaderFocusable(convertRawProp(
          context,
          rawProps,
          "screenReaderFocusable",
          sourceProps.screenReaderFocusable,
          {})),
      nextFocusDown(convertRawProp(
          context,
          rawProps,
          "nextFocusDown",
          sourceProps.nextFocusDown,
          {})),
      nextFocusForward(convertRawProp(
          context,
          rawProps,
          "nextFocusForward",
          sourceProps.nextFocusForward,
          {})),
      nextFocusLeft(convertRawProp(
          context,
          rawProps,
          "nextFocusLeft",
          sourceProps.nextFocusLeft,
          {})),
      nextFocusRight(convertRawProp(
          context,
          rawProps,
          "nextFocusRight",
          sourceProps.nextFocusRight,
          {})),
      nextFocusUp(convertRawProp(
          context,
          rawProps,
          "nextFocusUp",
          sourceProps.nextFocusUp,
          {})) {}

void HostPlatformViewProps::setProp(
    const PropsParserContext& context,
    RawPropsPropNameHash hash,
    const char* propName,
    const RawValue& value) {
  // All Props structs setProp methods must always, unconditionally,
  // call all super::setProp methods, since multiple structs may
  // reuse the same values.
  BaseViewProps::setProp(context, hash, propName, value);

  static auto defaults = HostPlatformViewProps{};

  switch (hash) {
    RAW_SET_PROP_SWITCH_CASE_BASIC(elevation);
    RAW_SET_PROP_SWITCH_CASE(nativeBackground, "nativeBackgroundAndroid");
    RAW_SET_PROP_SWITCH_CASE(nativeForeground, "nativeForegroundAndroid");
    RAW_SET_PROP_SWITCH_CASE_BASIC(focusable);
    RAW_SET_PROP_SWITCH_CASE_BASIC(needsOffscreenAlphaCompositing);
    RAW_SET_PROP_SWITCH_CASE_BASIC(renderToHardwareTextureAndroid);
    RAW_SET_PROP_SWITCH_CASE_BASIC(screenReaderFocusable);
    RAW_SET_PROP_SWITCH_CASE_BASIC(nextFocusDown);
    RAW_SET_PROP_SWITCH_CASE_BASIC(nextFocusForward);
    RAW_SET_PROP_SWITCH_CASE_BASIC(nextFocusLeft);
    RAW_SET_PROP_SWITCH_CASE_BASIC(nextFocusRight);
    RAW_SET_PROP_SWITCH_CASE_BASIC(nextFocusUp);
  }
}

bool HostPlatformViewProps::getProbablyMoreHorizontalThanVertical_DEPRECATED()
    const {
  return yogaStyle.flexDirection() == yoga::FlexDirection::Row;
}

#if RN_DEBUG_STRING_CONVERTIBLE
SharedDebugStringConvertibleList HostPlatformViewProps::getDebugProps() const {
  return BaseViewProps::getDebugProps();
}
#endif

#ifdef RN_SERIALIZABLE_STATE

// Outside the anonymous namespace, where DynamicPropsSink::setEnum finds them.
static const char* toString(BorderStyle borderStyle) {
  switch (borderStyle) {
    case BorderStyle::Solid:
      return "solid";
    case BorderStyle::Dotted:
      return "dotted";
    case BorderStyle::Dashed:
      return "dashed";
  }
  return "solid";
}

static const char* toString(OutlineStyle outlineStyle) {
  switch (outlineStyle) {
    case OutlineStyle::Solid:
      return "solid";
    case OutlineStyle::Dotted:
      return "dotted";
    case OutlineStyle::Dashed:
      return "dashed";
  }
  return "solid";
}

static const char* toString(BackfaceVisibility backfaceVisibility) {
  switch (backfaceVisibility) {
    case BackfaceVisibility::Auto:
      return "auto";
    case BackfaceVisibility::Visible:
      return "visible";
    case BackfaceVisibility::Hidden:
      return "hidden";
  }
  return "auto";
}

namespace {

// The transform as Props 2.0 sends it: an array of single-key operation
// objects, see updateTransformProps.
struct TransformOperations {
  const Transform& transform;
};

// accessibilityState sends an empty object when it is unset.
struct AccessibilityStatePayload {
  const std::optional<AccessibilityState>& state;
};

// The ripple color of a native drawable given as a platform color.
struct PlatformColorPayload {
  const std::vector<std::string>& resourcePaths;
  const std::optional<std::string>& fallback;
};

enum class CheckedKeyword { Mixed, None };
enum class GradientType { Linear, Radial, Conic, URL };
enum class GradientDirectionKind { Angle, Keyword };
enum class LengthKeyword { Auto };

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<PlatformColorPayload>) {
  return platformColorLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<AccessibilityStatePayload>) {
  return accessibilityStateLayout;
}

template <typename Sink>
void writeFields(Sink& sink, const PlatformColorPayload& color) {
  sink.set(PlatformColorField::ResourcePaths, color.resourcePaths);
  if (color.fallback.has_value()) {
    sink.set(PlatformColorField::Fallback, *color.fallback);
  }
}

// Omitting `selected` when it is unset is what tells the platform the
// component is not selectable: BaseViewManager#setViewState falls back to
// `setSelected(false)` for an absent key.
template <typename Sink>
void writeFields(Sink& sink, const AccessibilityStatePayload& payload) {
  if (!payload.state.has_value()) {
    return;
  }
  const auto& state = *payload.state;
  sink.set(AccessibilityStateField::Disabled, state.disabled);
  if (state.selected.has_value()) {
    sink.set(AccessibilityStateField::Selected, *state.selected);
  }
  switch (state.checked) {
    case AccessibilityState::Unchecked:
    case AccessibilityState::Checked:
      sink.set(
          AccessibilityStateField::Checked,
          state.checked == AccessibilityState::Checked);
      break;
    case AccessibilityState::Mixed:
      sink.setEnum(AccessibilityStateField::Checked, CheckedKeyword::Mixed);
      break;
    case AccessibilityState::None:
      sink.setEnum(AccessibilityStateField::Checked, CheckedKeyword::None);
      break;
  }
  sink.set(AccessibilityStateField::Busy, state.busy);
  if (state.expanded.has_value()) {
    sink.set(AccessibilityStateField::Expanded, *state.expanded);
  }
}

} // namespace

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<NativeDrawable>) {
  return nativeDrawableLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<AccessibilityValue>) {
  return accessibilityValueLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<AccessibilityAction>) {
  return accessibilityActionLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<BoxShadow>) {
  return boxShadowLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<DropShadowParams>) {
  return dropShadowLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<FilterFunction>) {
  return filterLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<ColorStop>) {
  return colorStopLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<GradientDirection>) {
  return gradientDirectionLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<RadialGradientSize::Dimensions>) {
  return radialDimensionsLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<RadialGradientPosition>) {
  return backgroundPositionLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<BackgroundImage>) {
  return backgroundImageLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<BackgroundSizeLengthPercentage>) {
  return backgroundSizeLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<BackgroundPosition>) {
  return backgroundPositionLayout;
}

constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<BackgroundRepeat>) {
  return backgroundRepeatLayout;
}

template <typename Sink>
static void writeFields(Sink& sink, const NativeDrawable& nativeDrawable) {
  sink.set(NativeDrawableField::Attribute, nativeDrawable.themeAttr);
  sink.setEnum(NativeDrawableField::Type, nativeDrawable.kind);
  const auto& ripple = nativeDrawable.ripple;
  if (ripple.rippleRadius.has_value()) {
    sink.set(NativeDrawableField::RippleRadius, *ripple.rippleRadius);
  }
  if (ripple.colorResourcePaths.has_value()) {
    sink.set(
        NativeDrawableField::Color,
        PlatformColorPayload{*ripple.colorResourcePaths, ripple.colorFallback});
  } else if (ripple.color.has_value()) {
    sink.set(NativeDrawableField::Color, toAndroidRepr(*ripple.color));
  }
  if ((ripple.color.has_value() || ripple.colorResourcePaths.has_value()) &&
      ripple.alpha.has_value()) {
    sink.set(NativeDrawableField::Alpha, *ripple.alpha);
  }
  sink.set(NativeDrawableField::Borderless, ripple.borderless);
}

static bool isEmpty(const AccessibilityValue& value) {
  return !value.min.has_value() && !value.max.has_value() &&
      !value.now.has_value() && !value.text.has_value();
}

template <typename Sink>
static void writeFields(Sink& sink, const AccessibilityValue& value) {
  if (value.min.has_value()) {
    sink.set(AccessibilityValueField::Min, *value.min);
  }
  if (value.max.has_value()) {
    sink.set(AccessibilityValueField::Max, *value.max);
  }
  if (value.now.has_value()) {
    sink.set(AccessibilityValueField::Now, *value.now);
  }
  if (value.text.has_value()) {
    sink.set(AccessibilityValueField::Text, *value.text);
  }
}

template <typename Sink>
static void writeFields(Sink& sink, const AccessibilityAction& action) {
  sink.set(AccessibilityActionField::Name, action.name);
  if (action.label.has_value()) {
    sink.set(AccessibilityActionField::Label, *action.label);
  }
}

namespace {

folly::dynamic toDynamic(const TransformOperations& operations) {
  folly::dynamic result = folly::dynamic::array();
  for (const auto& operation : operations.transform.operations) {
    updateTransformProps(operations.transform, operation, result);
  }
  return result;
}

} // namespace

static void writeTransformOperationValue(
    BinaryPropsWriter& writer,
    TransformOperationId id,
    const ValueUnit& value) {
  writer.integer(static_cast<int32_t>(id));
  if (value.unit == UnitType::Percent) {
    writer.percent(value.value);
  } else {
    writer.number(value.value);
  }
}

static void writeTransformAxes(
    BinaryPropsWriter& writer,
    const TransformOperation& operation,
    TransformOperationId x,
    TransformOperationId y,
    TransformOperationId z,
    float defaultValue) {
  if (operation.x.value != defaultValue) {
    writeTransformOperationValue(writer, x, operation.x);
  }
  if (operation.y.value != defaultValue) {
    writeTransformOperationValue(writer, y, operation.y);
  }
  if (operation.z.value != defaultValue) {
    writeTransformOperationValue(writer, z, operation.z);
  }
}

// The binary counterpart of updateTransformProps.
namespace {

void writeValue(
    BinaryPropsWriter& writer,
    const TransformOperations& operations) {
  auto array = writer.beginArray();
  for (const auto& operation : operations.transform.operations) {
    switch (operation.type) {
      case TransformOperationType::Scale:
        if (operation.x == operation.y && operation.x == operation.z) {
          writeTransformOperationValue(
              writer, TransformOperationId::Scale, operation.x);
        } else {
          writeTransformAxes(
              writer,
              operation,
              TransformOperationId::ScaleX,
              TransformOperationId::ScaleY,
              TransformOperationId::ScaleZ,
              1.0f);
        }
        break;
      case TransformOperationType::Translate:
        writeTransformAxes(
            writer,
            operation,
            TransformOperationId::TranslateX,
            TransformOperationId::TranslateY,
            TransformOperationId::TranslateZ,
            0);
        break;
      case TransformOperationType::Rotate:
        writeTransformAxes(
            writer,
            operation,
            TransformOperationId::RotateX,
            TransformOperationId::RotateY,
            TransformOperationId::RotateZ,
            0);
        break;
      case TransformOperationType::Perspective:
        writeTransformOperationValue(
            writer, TransformOperationId::Perspective, operation.x);
        break;
      case TransformOperationType::Arbitrary: {
        writer.integer(static_cast<int32_t>(TransformOperationId::Matrix));
        auto matrix = writer.beginArray();
        for (auto value : operations.transform.matrix) {
          writer.number(value);
        }
        writer.end(matrix);
        break;
      }
      case TransformOperationType::Skew:
        writeTransformAxes(
            writer,
            operation,
            TransformOperationId::SkewX,
            TransformOperationId::SkewY,
            TransformOperationId::SkewZ,
            0);
        break;
      case TransformOperationType::Identity:
        break;
    }
  }
  writer.end(array);
}

} // namespace

static void writeValue(
    BinaryPropsWriter& writer,
    const TransformOrigin& transformOrigin) {
  auto array = writer.beginArray();
  writeValue(writer, transformOrigin.xy[0]);
  writeValue(writer, transformOrigin.xy[1]);
  writer.number(transformOrigin.z);
  writer.end(array);
}

template <typename Sink>
static void writeFields(Sink& sink, const BoxShadow& boxShadow) {
  sink.set(BoxShadowField::OffsetX, boxShadow.offsetX);
  sink.set(BoxShadowField::OffsetY, boxShadow.offsetY);
  sink.set(BoxShadowField::BlurRadius, boxShadow.blurRadius);
  sink.set(BoxShadowField::SpreadDistance, boxShadow.spreadDistance);
  if (boxShadow.color) {
    sink.set(BoxShadowField::Color, toAndroidRepr(*boxShadow.color));
  }
  sink.set(BoxShadowField::Inset, boxShadow.inset);
}

template <typename Sink>
static void writeFields(Sink& sink, const DropShadowParams& dropShadow) {
  sink.set(DropShadowField::OffsetX, dropShadow.offsetX);
  sink.set(DropShadowField::OffsetY, dropShadow.offsetY);
  sink.set(DropShadowField::StandardDeviation, dropShadow.standardDeviation);
  if (dropShadow.color) {
    sink.set(DropShadowField::Color, toAndroidRepr(*dropShadow.color));
  }
}

template <typename Sink>
static void writeFields(Sink& sink, const FilterFunction& filterFunction) {
  auto field = static_cast<FilterField>(filterFunction.type);
  if (const auto* amount = std::get_if<Float>(&filterFunction.parameters)) {
    sink.set(field, *amount);
  } else {
    sink.set(field, std::get<DropShadowParams>(filterFunction.parameters));
  }
}

template <typename Sink>
static void writeFields(Sink& sink, const ColorStop& colorStop) {
  if (colorStop.color) {
    sink.set(ColorStopField::Color, toAndroidRepr(*colorStop.color));
  } else {
    sink.set(ColorStopField::Color, nullptr);
  }
  sink.set(ColorStopField::Position, colorStop.position);
}

template <typename Sink>
static void writeFields(Sink& sink, const GradientDirection& direction) {
  if (const auto* angle = std::get_if<Float>(&direction)) {
    sink.setEnum(GradientDirectionField::Type, GradientDirectionKind::Angle);
    sink.set(GradientDirectionField::Value, *angle);
  } else {
    sink.setEnum(GradientDirectionField::Type, GradientDirectionKind::Keyword);
    sink.setEnum(
        GradientDirectionField::Value, std::get<GradientKeyword>(direction));
  }
}

template <typename Sink>
static void writeFields(
    Sink& sink,
    const RadialGradientSize::Dimensions& dimensions) {
  sink.set(PointField::X, dimensions.x);
  sink.set(PointField::Y, dimensions.y);
}

template <typename Sink>
static void writeFields(Sink& sink, const RadialGradientPosition& position) {
  if (position.left.has_value()) {
    sink.set(EdgeInsetsField::Left, *position.left);
  }
  if (position.top.has_value()) {
    sink.set(EdgeInsetsField::Top, *position.top);
  }
  if (position.right.has_value()) {
    sink.set(EdgeInsetsField::Right, *position.right);
  }
  if (position.bottom.has_value()) {
    sink.set(EdgeInsetsField::Bottom, *position.bottom);
  }
}

template <typename Sink>
static void writeFields(Sink& sink, const BackgroundImage& backgroundImage) {
  if (const auto* linear = std::get_if<LinearGradient>(&backgroundImage)) {
    sink.setEnum(BackgroundImageField::Type, GradientType::Linear);
    sink.set(BackgroundImageField::Direction, linear->direction);
    sink.set(BackgroundImageField::ColorStops, linear->colorStops);
    return;
  }
  if (const auto* conic = std::get_if<ConicGradient>(&backgroundImage)) {
    sink.setEnum(BackgroundImageField::Type, GradientType::Conic);
    sink.set(BackgroundImageField::ColorStops, conic->colorStops);
    sink.set(BackgroundImageField::Position, conic->position);
    sink.set(BackgroundImageField::From, conic->from);
    return;
  }
  if (const auto* image = std::get_if<URLBackgroundImage>(&backgroundImage)) {
    sink.setEnum(BackgroundImageField::Type, GradientType::URL);
    sink.set(BackgroundImageField::Uri, image->uri);
    if (image->intrinsicWidth > 0) {
      sink.set(BackgroundImageField::IntrinsicWidth, image->intrinsicWidth);
    }
    if (image->intrinsicHeight > 0) {
      sink.set(BackgroundImageField::IntrinsicHeight, image->intrinsicHeight);
    }
    return;
  }
  const auto& radial = std::get<RadialGradient>(backgroundImage);
  sink.setEnum(BackgroundImageField::Type, GradientType::Radial);
  sink.set(BackgroundImageField::ColorStops, radial.colorStops);
  sink.setEnum(BackgroundImageField::Shape, radial.shape);
  if (const auto* keyword =
          std::get_if<RadialGradientSize::SizeKeyword>(&radial.size.value)) {
    sink.setEnum(BackgroundImageField::Size, *keyword);
  } else if (
      const auto* dimensions =
          std::get_if<RadialGradientSize::Dimensions>(&radial.size.value)) {
    sink.set(BackgroundImageField::Size, *dimensions);
  } else {
    sink.set(BackgroundImageField::Size, nullptr);
  }
  sink.set(BackgroundImageField::Position, radial.position);
}

template <typename Sink>
static void writeLengthOrAuto(
    Sink& sink,
    BackgroundSizeField field,
    const std::variant<std::monostate, ValueUnit>& lengthPercentageOrAuto) {
  if (const auto* valueUnit = std::get_if<ValueUnit>(&lengthPercentageOrAuto)) {
    sink.set(field, *valueUnit);
  } else {
    sink.setEnum(field, LengthKeyword::Auto);
  }
}

template <typename Sink>
static void writeFields(
    Sink& sink,
    const BackgroundSizeLengthPercentage& backgroundSize) {
  writeLengthOrAuto(sink, BackgroundSizeField::X, backgroundSize.x);
  writeLengthOrAuto(sink, BackgroundSizeField::Y, backgroundSize.y);
}

// A background size keyword is not a struct, so both payloads write it here.
static void writeValue(
    BinaryPropsWriter& writer,
    const BackgroundSize& backgroundSize) {
  if (const auto* keyword =
          std::get_if<BackgroundSizeKeyword>(&backgroundSize)) {
    writer.integer(binaryEnumValue(*keyword));
  } else {
    writeValue(
        writer, std::get<BackgroundSizeLengthPercentage>(backgroundSize));
  }
}

static folly::dynamic toDynamic(const BackgroundSize& backgroundSize) {
  if (const auto* keyword =
          std::get_if<BackgroundSizeKeyword>(&backgroundSize)) {
    return std::string(backgroundSizeValues[binaryEnumValue(*keyword)]);
  }
  folly::dynamic result = folly::dynamic::object();
  DynamicPropsSink sink{result, &backgroundSizeLayout};
  writeFields(sink, std::get<BackgroundSizeLengthPercentage>(backgroundSize));
  return result;
}

// JS sends one edge per axis, but the parser keeps the default top and left
// next to a bottom or right.
template <typename Sink>
static void writeFields(
    Sink& sink,
    const BackgroundPosition& backgroundPosition) {
  bool right = backgroundPosition.right.has_value();
  bool bottom = backgroundPosition.bottom.has_value();
  if (!right && backgroundPosition.left.has_value()) {
    sink.set(EdgeInsetsField::Left, *backgroundPosition.left);
  }
  if (!bottom && backgroundPosition.top.has_value()) {
    sink.set(EdgeInsetsField::Top, *backgroundPosition.top);
  }
  if (right) {
    sink.set(EdgeInsetsField::Right, *backgroundPosition.right);
  }
  if (bottom) {
    sink.set(EdgeInsetsField::Bottom, *backgroundPosition.bottom);
  }
}

template <typename Sink>
static void writeFields(Sink& sink, const BackgroundRepeat& backgroundRepeat) {
  sink.setEnum(BackgroundRepeatField::X, backgroundRepeat.x);
  sink.setEnum(BackgroundRepeatField::Y, backgroundRepeat.y);
}

template <typename Sink>
static void diffEvent(
    Sink& sink,
    ViewPropId propId,
    const ViewEvents& newEvents,
    const ViewEvents& oldEvents,
    ViewEvents::Offset offset) {
  if (newEvents[offset] != oldEvents[offset]) {
    sink.set(propId, static_cast<bool>(newEvents[offset]));
  }
}

template <typename Sink, typename T>
static void diffOptional(
    Sink& sink,
    ViewPropId propId,
    const std::optional<T>& newValue,
    const std::optional<T>& oldValue) {
  if (newValue != oldValue) {
    sink.set(propId, newValue);
  }
}

template <typename Sink>
static void diffBorderColor(
    Sink& sink,
    ViewPropId propId,
    const std::optional<SharedColor>& newColor,
    const std::optional<SharedColor>& oldColor) {
  if (newColor != oldColor) {
    if (newColor.has_value()) {
      sink.set(propId, *newColor.value());
    } else {
      sink.set(propId, nullptr);
    }
  }
}

template <typename Sink>
static void diffBorderRadius(
    Sink& sink,
    ViewPropId propId,
    const std::optional<ValueUnit>& newValue,
    const std::optional<ValueUnit>& oldValue) {
  if (newValue == oldValue) {
    return;
  }
  if (!newValue.has_value()) {
    sink.set(propId, -1);
  } else if (newValue->unit == UnitType::Percent) {
    sink.setPercent(propId, newValue->value);
  } else {
    sink.set(propId, newValue->value);
  }
}

ComponentName HostPlatformViewProps::getDiffPropsImplementationTarget() const {
  return "View";
}

static const HostPlatformViewProps* viewPropsOrDefaults(const Props* props) {
  static const auto defaultProps = HostPlatformViewProps();
  return props == nullptr ? &defaultProps
                          : static_cast<const HostPlatformViewProps*>(props);
}

folly::dynamic HostPlatformViewProps::getDiffProps(
    const Props* prevProps) const {
  folly::dynamic result = folly::dynamic::object();
  const auto* oldProps = viewPropsOrDefaults(prevProps);
  if (this != oldProps) {
    DynamicPropsSink sink{result};
    diffProps(sink, *oldProps);
  }
  return result;
}

void HostPlatformViewProps::writeViewBinaryDiffProps(
    BinaryPropsWriter& writer,
    const Props* prevProps) const {
  const auto* oldProps = viewPropsOrDefaults(prevProps);
  if (this != oldProps) {
    diffProps(writer, *oldProps);
  }
}

bool HostPlatformViewProps::getBinaryDiffProps(
    BinaryPropsWriter& writer,
    const Props* prevProps) const {
  if (typeid(*this) != typeid(HostPlatformViewProps)) {
    return false;
  }
  writeViewBinaryDiffProps(writer, prevProps);
  return true;
}

template <typename Sink>
void HostPlatformViewProps::diffProps(
    Sink& sink,
    const HostPlatformViewProps& oldProps) const {
  if (elevation != oldProps.elevation) {
    sink.set(ViewPropId::Elevation, elevation);
  }

  if (focusable != oldProps.focusable) {
    sink.set(ViewPropId::Focusable, focusable);
  }

  if (needsOffscreenAlphaCompositing !=
      oldProps.needsOffscreenAlphaCompositing) {
    sink.set(
        ViewPropId::NeedsOffscreenAlphaCompositing,
        needsOffscreenAlphaCompositing);
  }

  if (renderToHardwareTextureAndroid !=
      oldProps.renderToHardwareTextureAndroid) {
    sink.set(
        ViewPropId::RenderToHardwareTextureAndroid,
        renderToHardwareTextureAndroid);
  }

  if (screenReaderFocusable != oldProps.screenReaderFocusable) {
    sink.set(ViewPropId::ScreenReaderFocusable, screenReaderFocusable);
  }

  if (role != oldProps.role) {
    sink.setEnum(ViewPropId::Role, role);
  }

  if (opacity != oldProps.opacity) {
    sink.set(ViewPropId::Opacity, opacity);
  }

  if (backgroundColor != oldProps.backgroundColor) {
    sink.set(ViewPropId::BackgroundColor, *backgroundColor);
  }

  if (outlineColor != oldProps.outlineColor) {
    sink.set(ViewPropId::OutlineColor, *outlineColor);
  }

  if (outlineOffset != oldProps.outlineOffset) {
    sink.set(ViewPropId::OutlineOffset, outlineOffset);
  }

  if (outlineStyle != oldProps.outlineStyle) {
    sink.setEnum(ViewPropId::OutlineStyle, outlineStyle);
  }

  if (outlineWidth != oldProps.outlineWidth) {
    sink.set(ViewPropId::OutlineWidth, outlineWidth);
  }

  if (shadowColor != oldProps.shadowColor) {
    if (shadowColor) {
      sink.set(ViewPropId::ShadowColor, *shadowColor);
    } else {
      sink.set(ViewPropId::ShadowColor, nullptr);
    }
  }

  if (shadowOpacity != oldProps.shadowOpacity) {
    sink.set(ViewPropId::ShadowOpacity, shadowOpacity);
  }

  if (shadowRadius != oldProps.shadowRadius) {
    sink.set(ViewPropId::ShadowRadius, shadowRadius);
  }

  if (shouldRasterize != oldProps.shouldRasterize) {
    sink.set(ViewPropId::ShouldRasterize, shouldRasterize);
  }

  if (collapsable != oldProps.collapsable) {
    sink.set(ViewPropId::Collapsable, collapsable);
  }

  if (removeClippedSubviews != oldProps.removeClippedSubviews) {
    sink.set(ViewPropId::RemoveClippedSubviews, removeClippedSubviews);
  }

  if (collapsableChildren != oldProps.collapsableChildren) {
    sink.set(ViewPropId::CollapsableChildren, collapsableChildren);
  }

  if (onLayout != oldProps.onLayout) {
    sink.set(ViewPropId::OnLayout, onLayout);
  }

  if (onSafeAreaInsetsChange != oldProps.onSafeAreaInsetsChange) {
    sink.set(ViewPropId::OnSafeAreaInsetsChange, onSafeAreaInsetsChange);
  }

  diffOptional(sink, ViewPropId::ZIndex, zIndex, oldProps.zIndex);

  if (boxShadow != oldProps.boxShadow) {
    sink.set(ViewPropId::BoxShadow, boxShadow);
  }

  if (filter != oldProps.filter) {
    sink.set(ViewPropId::Filter, filter);
  }

  if (backgroundImage != oldProps.backgroundImage) {
    sink.set(ViewPropId::BackgroundImage, backgroundImage);
  }

  if (backgroundSize != oldProps.backgroundSize) {
    sink.set(ViewPropId::BackgroundSize, backgroundSize);
  }

  if (backgroundPosition != oldProps.backgroundPosition) {
    sink.set(ViewPropId::BackgroundPosition, backgroundPosition);
  }

  if (backgroundRepeat != oldProps.backgroundRepeat) {
    sink.set(ViewPropId::BackgroundRepeat, backgroundRepeat);
  }

  if (mixBlendMode != oldProps.mixBlendMode) {
    sink.setEnum(ViewPropId::MixBlendMode, mixBlendMode);
  }

  if (pointerEvents != oldProps.pointerEvents) {
    sink.setEnum(ViewPropId::PointerEvents, pointerEvents);
  }

  if (hitSlop != oldProps.hitSlop) {
    sink.set(ViewPropId::HitSlop, hitSlop);
  }

  if (nativeId != oldProps.nativeId) {
    sink.set(ViewPropId::NativeId, nativeId);
  }

  if (testId != oldProps.testId) {
    sink.set(ViewPropId::TestId, testId);
  }

  if (accessible != oldProps.accessible) {
    sink.set(ViewPropId::Accessible, accessible);
  }

  if (getClipsContentToBounds() != oldProps.getClipsContentToBounds()) {
    auto overflow = getClipsContentToBounds() ? yoga::Overflow::Hidden
                                              : yoga::Overflow::Visible;
    sink.setEnum(ViewPropId::Overflow, overflow);
    sink.setEnum(ViewPropId::Scroll, overflow);
  }

  if (backfaceVisibility != oldProps.backfaceVisibility) {
    sink.setEnum(ViewPropId::BackfaceVisibility, backfaceVisibility);
  }

  if (nativeBackground != oldProps.nativeBackground) {
    sink.set(ViewPropId::NativeBackgroundAndroid, nativeBackground);
  }

  if (nativeForeground != oldProps.nativeForeground) {
    sink.set(ViewPropId::NativeForegroundAndroid, nativeForeground);
  }

  // Events
  // TODO T212662692: pass events as std::bitset<64> to java
  if (events != oldProps.events) {
    using Offset = ViewEvents::Offset;
    const auto& oldEvents = oldProps.events;
    diffEvent(
        sink,
        ViewPropId::OnPointerEnter,
        events,
        oldEvents,
        Offset::PointerEnter);
    diffEvent(
        sink,
        ViewPropId::OnPointerEnterCapture,
        events,
        oldEvents,
        Offset::PointerEnterCapture);
    diffEvent(
        sink,
        ViewPropId::OnPointerMove,
        events,
        oldEvents,
        Offset::PointerMove);
    diffEvent(
        sink,
        ViewPropId::OnPointerMoveCapture,
        events,
        oldEvents,
        Offset::PointerMoveCapture);
    diffEvent(
        sink,
        ViewPropId::OnPointerLeave,
        events,
        oldEvents,
        Offset::PointerLeave);
    diffEvent(
        sink,
        ViewPropId::OnPointerLeaveCapture,
        events,
        oldEvents,
        Offset::PointerLeaveCapture);
    diffEvent(
        sink,
        ViewPropId::OnPointerOver,
        events,
        oldEvents,
        Offset::PointerOver);
    diffEvent(
        sink,
        ViewPropId::OnPointerOverCapture,
        events,
        oldEvents,
        Offset::PointerOverCapture);
    diffEvent(
        sink, ViewPropId::OnPointerOut, events, oldEvents, Offset::PointerOut);
    diffEvent(
        sink,
        ViewPropId::OnPointerOutCapture,
        events,
        oldEvents,
        Offset::PointerOutCapture);
    diffEvent(sink, ViewPropId::OnClick, events, oldEvents, Offset::Click);
    diffEvent(
        sink,
        ViewPropId::OnClickCapture,
        events,
        oldEvents,
        Offset::ClickCapture);
    diffEvent(
        sink,
        ViewPropId::OnMoveShouldSetResponder,
        events,
        oldEvents,
        Offset::MoveShouldSetResponder);
    diffEvent(
        sink,
        ViewPropId::OnMoveShouldSetResponderCapture,
        events,
        oldEvents,
        Offset::MoveShouldSetResponderCapture);
    diffEvent(
        sink,
        ViewPropId::OnStartShouldSetResponder,
        events,
        oldEvents,
        Offset::StartShouldSetResponder);
    diffEvent(
        sink,
        ViewPropId::OnStartShouldSetResponderCapture,
        events,
        oldEvents,
        Offset::StartShouldSetResponderCapture);
    diffEvent(
        sink,
        ViewPropId::OnResponderGrant,
        events,
        oldEvents,
        Offset::ResponderGrant);
    diffEvent(
        sink,
        ViewPropId::OnResponderReject,
        events,
        oldEvents,
        Offset::ResponderReject);
    diffEvent(
        sink,
        ViewPropId::OnResponderStart,
        events,
        oldEvents,
        Offset::ResponderStart);
    diffEvent(
        sink,
        ViewPropId::OnResponderEnd,
        events,
        oldEvents,
        Offset::ResponderEnd);
    diffEvent(
        sink,
        ViewPropId::OnResponderRelease,
        events,
        oldEvents,
        Offset::ResponderRelease);
    diffEvent(
        sink,
        ViewPropId::OnResponderMove,
        events,
        oldEvents,
        Offset::ResponderMove);
    diffEvent(
        sink,
        ViewPropId::OnResponderTerminate,
        events,
        oldEvents,
        Offset::ResponderTerminate);
    diffEvent(
        sink,
        ViewPropId::OnResponderTerminationRequest,
        events,
        oldEvents,
        Offset::ResponderTerminationRequest);
    diffEvent(
        sink,
        ViewPropId::OnShouldBlockNativeResponder,
        events,
        oldEvents,
        Offset::ShouldBlockNativeResponder);
    diffEvent(
        sink, ViewPropId::OnTouchStart, events, oldEvents, Offset::TouchStart);
    diffEvent(
        sink, ViewPropId::OnTouchMove, events, oldEvents, Offset::TouchMove);
    diffEvent(
        sink, ViewPropId::OnTouchEnd, events, oldEvents, Offset::TouchEnd);
    diffEvent(
        sink,
        ViewPropId::OnTouchCancel,
        events,
        oldEvents,
        Offset::TouchCancel);
  }

  // Borders
  auto borderWidths = getBorderWidths();
  auto oldBorderWidths = oldProps.getBorderWidths();
  if (borderWidths != oldBorderWidths) {
    diffOptional(
        sink, ViewPropId::BorderWidth, borderWidths.all, oldBorderWidths.all);
    diffOptional(
        sink,
        ViewPropId::BorderTopWidth,
        borderWidths.top,
        oldBorderWidths.top);
    diffOptional(
        sink,
        ViewPropId::BorderLeftWidth,
        borderWidths.left,
        oldBorderWidths.left);
    diffOptional(
        sink,
        ViewPropId::BorderStartWidth,
        borderWidths.start,
        oldBorderWidths.start);
    diffOptional(
        sink,
        ViewPropId::BorderEndWidth,
        borderWidths.end,
        oldBorderWidths.end);
    diffOptional(
        sink,
        ViewPropId::BorderRightWidth,
        borderWidths.right,
        oldBorderWidths.right);
    diffOptional(
        sink,
        ViewPropId::BorderBottomWidth,
        borderWidths.bottom,
        oldBorderWidths.bottom);
    diffOptional(
        sink,
        ViewPropId::BorderBlockWidth,
        borderWidths.vertical,
        oldBorderWidths.vertical);
    diffOptional(
        sink,
        ViewPropId::BorderInlineWidth,
        borderWidths.horizontal,
        oldBorderWidths.horizontal);
  }

  if (borderStyles.all != oldProps.borderStyles.all) {
    sink.setEnum(ViewPropId::BorderStyle, borderStyles.all);
  }

  if (borderColors != oldProps.borderColors) {
    const auto& oldColors = oldProps.borderColors;
    diffBorderColor(
        sink, ViewPropId::BorderColor, borderColors.all, oldColors.all);
    diffBorderColor(
        sink, ViewPropId::BorderLeftColor, borderColors.left, oldColors.left);
    diffBorderColor(
        sink,
        ViewPropId::BorderRightColor,
        borderColors.right,
        oldColors.right);
    diffBorderColor(
        sink, ViewPropId::BorderTopColor, borderColors.top, oldColors.top);
    diffBorderColor(
        sink,
        ViewPropId::BorderBottomColor,
        borderColors.bottom,
        oldColors.bottom);
    diffBorderColor(
        sink, ViewPropId::BorderEndColor, borderColors.end, oldColors.end);
    diffBorderColor(
        sink,
        ViewPropId::BorderStartColor,
        borderColors.start,
        oldColors.start);
    diffBorderColor(
        sink,
        ViewPropId::BorderBlockColor,
        borderColors.block,
        oldColors.block);
    diffBorderColor(
        sink,
        ViewPropId::BorderBlockEndColor,
        borderColors.blockEnd,
        oldColors.blockEnd);
    diffBorderColor(
        sink,
        ViewPropId::BorderBlockStartColor,
        borderColors.blockStart,
        oldColors.blockStart);
    diffBorderColor(
        sink,
        ViewPropId::BorderInlineColor,
        borderColors.inline_,
        oldColors.inline_);
    diffBorderColor(
        sink,
        ViewPropId::BorderInlineEndColor,
        borderColors.inlineEnd,
        oldColors.inlineEnd);
    diffBorderColor(
        sink,
        ViewPropId::BorderInlineStartColor,
        borderColors.inlineStart,
        oldColors.inlineStart);
  }

  if (borderRadii != oldProps.borderRadii) {
    const auto& oldRadii = oldProps.borderRadii;
    diffBorderRadius(
        sink, ViewPropId::BorderRadius, borderRadii.all, oldRadii.all);
    diffBorderRadius(
        sink,
        ViewPropId::BorderTopLeftRadius,
        borderRadii.topLeft,
        oldRadii.topLeft);
    diffBorderRadius(
        sink,
        ViewPropId::BorderTopRightRadius,
        borderRadii.topRight,
        oldRadii.topRight);
    diffBorderRadius(
        sink,
        ViewPropId::BorderBottomRightRadius,
        borderRadii.bottomRight,
        oldRadii.bottomRight);
    diffBorderRadius(
        sink,
        ViewPropId::BorderBottomLeftRadius,
        borderRadii.bottomLeft,
        oldRadii.bottomLeft);
    diffBorderRadius(
        sink,
        ViewPropId::BorderTopStartRadius,
        borderRadii.topStart,
        oldRadii.topStart);
    diffBorderRadius(
        sink,
        ViewPropId::BorderTopEndRadius,
        borderRadii.topEnd,
        oldRadii.topEnd);
    diffBorderRadius(
        sink,
        ViewPropId::BorderBottomStartRadius,
        borderRadii.bottomStart,
        oldRadii.bottomStart);
    diffBorderRadius(
        sink,
        ViewPropId::BorderBottomEndRadius,
        borderRadii.bottomEnd,
        oldRadii.bottomEnd);
    diffBorderRadius(
        sink,
        ViewPropId::BorderEndEndRadius,
        borderRadii.endEnd,
        oldRadii.endEnd);
    diffBorderRadius(
        sink,
        ViewPropId::BorderEndStartRadius,
        borderRadii.endStart,
        oldRadii.endStart);
    diffBorderRadius(
        sink,
        ViewPropId::BorderStartEndRadius,
        borderRadii.startEnd,
        oldRadii.startEnd);
    diffBorderRadius(
        sink,
        ViewPropId::BorderStartStartRadius,
        borderRadii.startStart,
        oldRadii.startStart);
  }

  // Transforms
  if (transform != oldProps.transform ||
      transformOrigin != oldProps.transformOrigin) {
    sink.set(ViewPropId::Transform, TransformOperations{transform});
  }

  if (transformOrigin != oldProps.transformOrigin) {
    sink.set(ViewPropId::TransformOrigin, transformOrigin);
  }

  // Accessibility

  if (accessibilityState != oldProps.accessibilityState) {
    sink.set(
        ViewPropId::AccessibilityState,
        AccessibilityStatePayload{accessibilityState});
  }

  if (accessibilityLabel != oldProps.accessibilityLabel) {
    sink.set(ViewPropId::AccessibilityLabel, accessibilityLabel);
  }

  if (accessibilityLabelledBy != oldProps.accessibilityLabelledBy) {
    sink.set(
        ViewPropId::AccessibilityLabelledBy, accessibilityLabelledBy.value);
  }

  if (accessibilityOrder != oldProps.accessibilityOrder) {
    sink.set(ViewPropId::AccessibilityOrder, accessibilityOrder);
  }

  if (accessibilityLiveRegion != oldProps.accessibilityLiveRegion) {
    sink.setEnum(ViewPropId::AccessibilityLiveRegion, accessibilityLiveRegion);
  }

  if (accessibilityHint != oldProps.accessibilityHint) {
    sink.set(ViewPropId::AccessibilityHint, accessibilityHint);
  }

  if (accessibilityRole != oldProps.accessibilityRole) {
    if (accessibilityRole.empty()) {
      sink.set(ViewPropId::AccessibilityRole, nullptr);
    } else {
      sink.set(ViewPropId::AccessibilityRole, accessibilityRole);
    }
  }

  if (accessibilityLanguage != oldProps.accessibilityLanguage) {
    sink.set(ViewPropId::AccessibilityLanguage, accessibilityLanguage);
  }

  if (accessibilityValue != oldProps.accessibilityValue) {
    if (isEmpty(accessibilityValue)) {
      sink.set(ViewPropId::AccessibilityValue, nullptr);
    } else {
      sink.set(ViewPropId::AccessibilityValue, accessibilityValue);
    }
  }

  if (accessibilityActions != oldProps.accessibilityActions) {
    sink.set(ViewPropId::AccessibilityActions, accessibilityActions);
  }

  if (accessibilityViewIsModal != oldProps.accessibilityViewIsModal) {
    sink.set(ViewPropId::AccessibilityViewIsModal, accessibilityViewIsModal);
  }

  if (accessibilityElementsHidden != oldProps.accessibilityElementsHidden) {
    sink.set(
        ViewPropId::AccessibilityElementsHidden, accessibilityElementsHidden);
  }

  if (accessibilityIgnoresInvertColors !=
      oldProps.accessibilityIgnoresInvertColors) {
    sink.set(
        ViewPropId::AccessibilityIgnoresInvertColors,
        accessibilityIgnoresInvertColors);
  }

  if (onAccessibilityTap != oldProps.onAccessibilityTap) {
    sink.set(ViewPropId::OnAccessibilityTap, onAccessibilityTap);
  }

  if (onAccessibilityMagicTap != oldProps.onAccessibilityMagicTap) {
    sink.set(ViewPropId::OnAccessibilityMagicTap, onAccessibilityMagicTap);
  }

  if (onAccessibilityEscape != oldProps.onAccessibilityEscape) {
    sink.set(ViewPropId::OnAccessibilityEscape, onAccessibilityEscape);
  }

  if (onAccessibilityAction != oldProps.onAccessibilityAction) {
    sink.set(ViewPropId::OnAccessibilityAction, onAccessibilityAction);
  }

  if (importantForAccessibility != oldProps.importantForAccessibility) {
    sink.setEnum(
        ViewPropId::ImportantForAccessibility, importantForAccessibility);
  }

  diffOptional(
      sink, ViewPropId::NextFocusDown, nextFocusDown, oldProps.nextFocusDown);
  diffOptional(
      sink,
      ViewPropId::NextFocusForward,
      nextFocusForward,
      oldProps.nextFocusForward);
  diffOptional(
      sink, ViewPropId::NextFocusLeft, nextFocusLeft, oldProps.nextFocusLeft);
  diffOptional(
      sink,
      ViewPropId::NextFocusRight,
      nextFocusRight,
      oldProps.nextFocusRight);
  diffOptional(
      sink, ViewPropId::NextFocusUp, nextFocusUp, oldProps.nextFocusUp);
}

template void HostPlatformViewProps::diffProps(
    DynamicPropsSink& sink,
    const HostPlatformViewProps& oldProps) const;
template void HostPlatformViewProps::diffProps(
    BinaryPropsWriter& sink,
    const HostPlatformViewProps& oldProps) const;

#endif

} // namespace facebook::react
