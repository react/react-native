/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "AnimatedPropBufferEncoder.h"

#include <folly/Conv.h>
#include <react/renderer/animationbackend/AnimatedPropsSerializer.h>
#include <react/renderer/graphics/Transform.h>
#include <react/renderer/graphics/ValueUnit.h>
#include <array>
#include <numbers>
#include <optional>
#include <span>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace facebook::react {

namespace {

// A view is START_OF_VIEW, tag, its props, END_OF_VIEW. Props take their values
// from the int and double buffers in order. A view with a prop that has no
// command is RAW_PROPS instead, taking the next map of the raw props buffer.
// Keep in sync with BatchedAnimatedPropsMountItem.kt on the Java side.

constexpr int CMD_START_OF_VIEW = 1;
constexpr int CMD_START_OF_TRANSFORM = 2;
constexpr int CMD_END_OF_TRANSFORM = 3;
constexpr int CMD_END_OF_VIEW = 4;
constexpr int CMD_RAW_PROPS = 5;

constexpr int CMD_OPACITY = 10;
constexpr int CMD_ELEVATION = 11;
constexpr int CMD_Z_INDEX = 12;
constexpr int CMD_SHADOW_OPACITY = 13;
constexpr int CMD_SHADOW_RADIUS = 14;

constexpr int CMD_BACKGROUND_COLOR = 15;
constexpr int CMD_COLOR = 16;
constexpr int CMD_TINT_COLOR = 17;
constexpr int CMD_PLACEHOLDER_TEXT_COLOR = 18;
constexpr int CMD_SHADOW_COLOR = 19;

constexpr int CMD_BORDER_RADIUS = 20;
constexpr int CMD_BORDER_TOP_LEFT_RADIUS = 21;
constexpr int CMD_BORDER_TOP_RIGHT_RADIUS = 22;
constexpr int CMD_BORDER_TOP_START_RADIUS = 23;
constexpr int CMD_BORDER_TOP_END_RADIUS = 24;
constexpr int CMD_BORDER_BOTTOM_LEFT_RADIUS = 25;
constexpr int CMD_BORDER_BOTTOM_RIGHT_RADIUS = 26;
constexpr int CMD_BORDER_BOTTOM_START_RADIUS = 27;
constexpr int CMD_BORDER_BOTTOM_END_RADIUS = 28;
constexpr int CMD_BORDER_START_START_RADIUS = 29;
constexpr int CMD_BORDER_START_END_RADIUS = 30;
constexpr int CMD_BORDER_END_START_RADIUS = 31;
constexpr int CMD_BORDER_END_END_RADIUS = 32;

constexpr int CMD_BORDER_COLOR = 40;
constexpr int CMD_BORDER_TOP_COLOR = 41;
constexpr int CMD_BORDER_BOTTOM_COLOR = 42;
constexpr int CMD_BORDER_LEFT_COLOR = 43;
constexpr int CMD_BORDER_RIGHT_COLOR = 44;
constexpr int CMD_BORDER_START_COLOR = 45;
constexpr int CMD_BORDER_END_COLOR = 46;
constexpr int CMD_BORDER_BLOCK_COLOR = 47;
constexpr int CMD_BORDER_BLOCK_START_COLOR = 48;
constexpr int CMD_BORDER_BLOCK_END_COLOR = 49;

constexpr int CMD_OUTLINE_COLOR = 50;
constexpr int CMD_OUTLINE_OFFSET = 51;
constexpr int CMD_OUTLINE_WIDTH = 52;

constexpr int CMD_TRANSFORM_TRANSLATE_X = 100;
constexpr int CMD_TRANSFORM_TRANSLATE_Y = 101;
constexpr int CMD_TRANSFORM_SCALE = 102;
constexpr int CMD_TRANSFORM_SCALE_X = 103;
constexpr int CMD_TRANSFORM_SCALE_Y = 104;
constexpr int CMD_TRANSFORM_ROTATE = 105;
constexpr int CMD_TRANSFORM_ROTATE_X = 106;
constexpr int CMD_TRANSFORM_ROTATE_Y = 107;
constexpr int CMD_TRANSFORM_ROTATE_Z = 108;
constexpr int CMD_TRANSFORM_SKEW_X = 109;
constexpr int CMD_TRANSFORM_SKEW_Y = 110;
constexpr int CMD_TRANSFORM_MATRIX = 111;
constexpr int CMD_TRANSFORM_PERSPECTIVE = 112;

constexpr int CMD_UNIT_PX = 202;
constexpr int CMD_UNIT_PERCENT = 203;

using CommandEntry = std::pair<std::string_view, int>;

// Group by name length so lookup only scans a small set of candidates.
template <size_t MaxLength>
constexpr auto indexCommandLengths(std::span<const CommandEntry> entries) {
  std::array<std::span<const CommandEntry>, MaxLength + 1> index{};
  size_t start = 0;
  for (size_t length = 0; length < index.size(); ++length) {
    auto end = start;
    while (end < entries.size() && entries[end].first.size() == length) {
      ++end;
    }
    index[length] = entries.subspan(start, end - start);
    start = end;
  }
  return index;
}

std::optional<int> findCommand(
    std::string_view name,
    std::span<const std::span<const CommandEntry>> index) {
  if (name.size() >= index.size()) {
    return std::nullopt;
  }
  for (const auto& [key, command] : index[name.size()]) {
    if (key == name) {
      return command;
    }
  }
  return std::nullopt;
}

std::optional<int> propNameToCommand(const std::string& name) {
  static constexpr std::array<CommandEntry, 37> kMap{{
      {"color", CMD_COLOR},
      {"zIndex", CMD_Z_INDEX},
      {"opacity", CMD_OPACITY},
      {"elevation", CMD_ELEVATION},
      {"tintColor", CMD_TINT_COLOR},
      {"transform", CMD_START_OF_TRANSFORM},
      {"borderColor", CMD_BORDER_COLOR},
      {"shadowColor", CMD_SHADOW_COLOR},
      {"borderRadius", CMD_BORDER_RADIUS},
      {"outlineColor", CMD_OUTLINE_COLOR},
      {"outlineWidth", CMD_OUTLINE_WIDTH},
      {"shadowRadius", CMD_SHADOW_RADIUS},
      {"outlineOffset", CMD_OUTLINE_OFFSET},
      {"shadowOpacity", CMD_SHADOW_OPACITY},
      {"borderEndColor", CMD_BORDER_END_COLOR},
      {"borderTopColor", CMD_BORDER_TOP_COLOR},
      {"backgroundColor", CMD_BACKGROUND_COLOR},
      {"borderLeftColor", CMD_BORDER_LEFT_COLOR},
      {"borderBlockColor", CMD_BORDER_BLOCK_COLOR},
      {"borderRightColor", CMD_BORDER_RIGHT_COLOR},
      {"borderStartColor", CMD_BORDER_START_COLOR},
      {"borderBottomColor", CMD_BORDER_BOTTOM_COLOR},
      {"borderEndEndRadius", CMD_BORDER_END_END_RADIUS},
      {"borderTopEndRadius", CMD_BORDER_TOP_END_RADIUS},
      {"borderBlockEndColor", CMD_BORDER_BLOCK_END_COLOR},
      {"borderTopLeftRadius", CMD_BORDER_TOP_LEFT_RADIUS},
      {"borderEndStartRadius", CMD_BORDER_END_START_RADIUS},
      {"borderStartEndRadius", CMD_BORDER_START_END_RADIUS},
      {"borderTopRightRadius", CMD_BORDER_TOP_RIGHT_RADIUS},
      {"borderTopStartRadius", CMD_BORDER_TOP_START_RADIUS},
      {"placeholderTextColor", CMD_PLACEHOLDER_TEXT_COLOR},
      {"borderBlockStartColor", CMD_BORDER_BLOCK_START_COLOR},
      {"borderBottomEndRadius", CMD_BORDER_BOTTOM_END_RADIUS},
      {"borderBottomLeftRadius", CMD_BORDER_BOTTOM_LEFT_RADIUS},
      {"borderStartStartRadius", CMD_BORDER_START_START_RADIUS},
      {"borderBottomRightRadius", CMD_BORDER_BOTTOM_RIGHT_RADIUS},
      {"borderBottomStartRadius", CMD_BORDER_BOTTOM_START_RADIUS},
  }};
  static constexpr auto kIndex =
      indexCommandLengths<kMap.back().first.size()>(kMap);
  static_assert(
      kIndex.back().data() ==
          std::span<const CommandEntry>{kMap}.last(kIndex.back().size()).data(),
      "Command entries must be sorted by name length");
  return findCommand(name, kIndex);
}

std::optional<int> transformNameToCommand(const std::string& name) {
  static constexpr std::array<CommandEntry, 13> kMap{{
      {"scale", CMD_TRANSFORM_SCALE},
      {"skewX", CMD_TRANSFORM_SKEW_X},
      {"skewY", CMD_TRANSFORM_SKEW_Y},
      {"matrix", CMD_TRANSFORM_MATRIX},
      {"rotate", CMD_TRANSFORM_ROTATE},
      {"scaleX", CMD_TRANSFORM_SCALE_X},
      {"scaleY", CMD_TRANSFORM_SCALE_Y},
      {"rotateX", CMD_TRANSFORM_ROTATE_X},
      {"rotateY", CMD_TRANSFORM_ROTATE_Y},
      {"rotateZ", CMD_TRANSFORM_ROTATE_Z},
      {"translateX", CMD_TRANSFORM_TRANSLATE_X},
      {"translateY", CMD_TRANSFORM_TRANSLATE_Y},
      {"perspective", CMD_TRANSFORM_PERSPECTIVE},
  }};
  static constexpr auto kIndex =
      indexCommandLengths<kMap.back().first.size()>(kMap);
  static_assert(
      kIndex.back().data() ==
          std::span<const CommandEntry>{kMap}.last(kIndex.back().size()).data(),
      "Command entries must be sorted by name length");
  return findCommand(name, kIndex);
}

bool packLength(
    const folly::dynamic& value,
    std::vector<int>& intBuffer,
    std::vector<double>& doubleBuffer) {
  if (value.isNumber()) {
    intBuffer.push_back(CMD_UNIT_PX);
    doubleBuffer.push_back(value.asDouble());
    return true;
  }
  if (!value.isString() || !value.getString().ends_with("%")) {
    return false;
  }
  const auto& text = value.getString();
  auto percent = folly::tryTo<double>(text.substr(0, text.size() - 1));
  if (!percent.hasValue()) {
    return false;
  }
  intBuffer.push_back(CMD_UNIT_PERCENT);
  doubleBuffer.push_back(percent.value());
  return true;
}

std::optional<double> toRadians(const folly::dynamic& value) {
  if (value.isNumber()) {
    return value.asDouble();
  }
  if (!value.isString()) {
    return std::nullopt;
  }
  const auto& text = value.getString();
  bool isDegrees = text.ends_with("deg");
  if (!isDegrees && !text.ends_with("rad")) {
    return std::nullopt;
  }
  auto angle = folly::tryTo<double>(text.substr(0, text.size() - 3));
  if (!angle.hasValue()) {
    return std::nullopt;
  }
  return isDegrees ? angle.value() * std::numbers::pi / 180 : angle.value();
}

bool packTransformToBuffers(
    const folly::dynamic& transform,
    std::vector<int>& intBuffer,
    std::vector<double>& doubleBuffer) {
  if (!transform.isArray()) {
    return false;
  }
  intBuffer.push_back(CMD_START_OF_TRANSFORM);
  for (const auto& item : transform) {
    if (!item.isObject() || item.size() != 1) {
      return false;
    }
    const auto& [name, value] = *item.items().begin();
    auto cmd = transformNameToCommand(name.getString());
    if (!cmd.has_value()) {
      return false;
    }
    intBuffer.push_back(cmd.value());
    switch (cmd.value()) {
      case CMD_TRANSFORM_SCALE:
      case CMD_TRANSFORM_SCALE_X:
      case CMD_TRANSFORM_SCALE_Y:
      case CMD_TRANSFORM_PERSPECTIVE:
        if (!value.isNumber()) {
          return false;
        }
        doubleBuffer.push_back(value.asDouble());
        break;
      case CMD_TRANSFORM_TRANSLATE_X:
      case CMD_TRANSFORM_TRANSLATE_Y:
        if (!packLength(value, intBuffer, doubleBuffer)) {
          return false;
        }
        break;
      case CMD_TRANSFORM_ROTATE:
      case CMD_TRANSFORM_ROTATE_X:
      case CMD_TRANSFORM_ROTATE_Y:
      case CMD_TRANSFORM_ROTATE_Z:
      case CMD_TRANSFORM_SKEW_X:
      case CMD_TRANSFORM_SKEW_Y: {
        auto radians = toRadians(value);
        if (!radians.has_value()) {
          return false;
        }
        doubleBuffer.push_back(radians.value());
        break;
      }
      case CMD_TRANSFORM_MATRIX:
        if (!value.isArray() || value.size() != 16) {
          return false;
        }
        for (const auto& element : value) {
          if (!element.isNumber()) {
            return false;
          }
          doubleBuffer.push_back(element.asDouble());
        }
        break;
      default:
        return false;
    }
  }
  intBuffer.push_back(CMD_END_OF_TRANSFORM);
  return true;
}

bool packDynamicEntryToBuffers(
    const std::string& key,
    const folly::dynamic& value,
    std::vector<int>& intBuffer,
    std::vector<double>& doubleBuffer) {
  auto cmd = propNameToCommand(key);
  if (!cmd.has_value()) {
    return false;
  }

  switch (cmd.value()) {
    case CMD_OPACITY:
    case CMD_ELEVATION:
    case CMD_Z_INDEX:
    case CMD_SHADOW_OPACITY:
    case CMD_SHADOW_RADIUS:
    case CMD_OUTLINE_OFFSET:
    case CMD_OUTLINE_WIDTH:
      if (!value.isNumber()) {
        return false;
      }
      intBuffer.push_back(cmd.value());
      doubleBuffer.push_back(value.asDouble());
      return true;

    case CMD_BACKGROUND_COLOR:
    case CMD_COLOR:
    case CMD_TINT_COLOR:
    case CMD_PLACEHOLDER_TEXT_COLOR:
    case CMD_SHADOW_COLOR:
    case CMD_BORDER_COLOR:
    case CMD_BORDER_TOP_COLOR:
    case CMD_BORDER_BOTTOM_COLOR:
    case CMD_BORDER_LEFT_COLOR:
    case CMD_BORDER_RIGHT_COLOR:
    case CMD_BORDER_START_COLOR:
    case CMD_BORDER_END_COLOR:
    case CMD_BORDER_BLOCK_COLOR:
    case CMD_BORDER_BLOCK_START_COLOR:
    case CMD_BORDER_BLOCK_END_COLOR:
    case CMD_OUTLINE_COLOR: {
      if (!value.isNumber()) {
        return false;
      }
      auto color = value.isInt() ? folly::tryTo<int64_t>(value.getInt())
                                 : folly::tryTo<int64_t>(value.getDouble());
      if (!color.hasValue() ||
          color.value() < std::numeric_limits<int32_t>::min() ||
          color.value() > std::numeric_limits<uint32_t>::max()) {
        return false;
      }
      intBuffer.push_back(cmd.value());
      intBuffer.push_back(static_cast<int32_t>(color.value()));
      return true;
    }

    case CMD_BORDER_RADIUS:
    case CMD_BORDER_TOP_LEFT_RADIUS:
    case CMD_BORDER_TOP_RIGHT_RADIUS:
    case CMD_BORDER_TOP_START_RADIUS:
    case CMD_BORDER_TOP_END_RADIUS:
    case CMD_BORDER_BOTTOM_LEFT_RADIUS:
    case CMD_BORDER_BOTTOM_RIGHT_RADIUS:
    case CMD_BORDER_BOTTOM_START_RADIUS:
    case CMD_BORDER_BOTTOM_END_RADIUS:
    case CMD_BORDER_START_START_RADIUS:
    case CMD_BORDER_START_END_RADIUS:
    case CMD_BORDER_END_START_RADIUS:
    case CMD_BORDER_END_END_RADIUS:
      intBuffer.push_back(cmd.value());
      return packLength(value, intBuffer, doubleBuffer);

    case CMD_START_OF_TRANSFORM:
      return packTransformToBuffers(value, intBuffer, doubleBuffer);

    default:
      return false;
  }
}

template <typename T>
const T& getPropValue(const AnimatedPropBase& animatedProp) {
  return static_cast<const AnimatedProp<T>&>(animatedProp).value;
}

bool packValueUnit(
    const ValueUnit& valueUnit,
    std::vector<int>& intBuffer,
    std::vector<double>& doubleBuffer) {
  switch (valueUnit.unit) {
    case UnitType::Point:
      intBuffer.push_back(CMD_UNIT_PX);
      doubleBuffer.push_back(static_cast<double>(valueUnit.value));
      return true;
    case UnitType::Percent:
      intBuffer.push_back(CMD_UNIT_PERCENT);
      doubleBuffer.push_back(static_cast<double>(valueUnit.value));
      return true;
    case UnitType::Undefined:
      return false;
  }
  return false;
}

bool packTypedTransformScalar(
    int command,
    const ValueUnit& valueUnit,
    std::vector<int>& intBuffer,
    std::vector<double>& doubleBuffer) {
  if (valueUnit.unit != UnitType::Point) {
    return false;
  }
  intBuffer.push_back(command);
  doubleBuffer.push_back(static_cast<double>(valueUnit.value));
  return true;
}

bool packTypedTransformOperation(
    const TransformOperation& operation,
    std::vector<int>& intBuffer,
    std::vector<double>& doubleBuffer) {
  switch (operation.type) {
    case TransformOperationType::Identity:
      return true;

    case TransformOperationType::Perspective:
      return packTypedTransformScalar(
          CMD_TRANSFORM_PERSPECTIVE, operation.x, intBuffer, doubleBuffer);

    case TransformOperationType::Scale:
      if (operation.x == operation.y &&
          (operation.x == operation.z || operation.z.value == 1.0f)) {
        return packTypedTransformScalar(
            CMD_TRANSFORM_SCALE, operation.x, intBuffer, doubleBuffer);
      }
      if (operation.z.value != 1.0f) {
        return false;
      }
      if (operation.x.value != 1.0f &&
          !packTypedTransformScalar(
              CMD_TRANSFORM_SCALE_X, operation.x, intBuffer, doubleBuffer)) {
        return false;
      }
      if (operation.y.value != 1.0f &&
          !packTypedTransformScalar(
              CMD_TRANSFORM_SCALE_Y, operation.y, intBuffer, doubleBuffer)) {
        return false;
      }
      return true;

    case TransformOperationType::Translate:
      if (operation.z.value != 0.0f) {
        return false;
      }
      if (operation.x.value != 0.0f) {
        intBuffer.push_back(CMD_TRANSFORM_TRANSLATE_X);
        if (!packValueUnit(operation.x, intBuffer, doubleBuffer)) {
          return false;
        }
      }
      if (operation.y.value != 0.0f) {
        intBuffer.push_back(CMD_TRANSFORM_TRANSLATE_Y);
        if (!packValueUnit(operation.y, intBuffer, doubleBuffer)) {
          return false;
        }
      }
      return true;

    case TransformOperationType::Rotate:
      if (operation.x.value != 0.0f &&
          !packTypedTransformScalar(
              CMD_TRANSFORM_ROTATE_X, operation.x, intBuffer, doubleBuffer)) {
        return false;
      }
      if (operation.y.value != 0.0f &&
          !packTypedTransformScalar(
              CMD_TRANSFORM_ROTATE_Y, operation.y, intBuffer, doubleBuffer)) {
        return false;
      }
      if (operation.z.value != 0.0f &&
          !packTypedTransformScalar(
              CMD_TRANSFORM_ROTATE_Z, operation.z, intBuffer, doubleBuffer)) {
        return false;
      }
      return true;

    case TransformOperationType::Skew:
      if (operation.z.value != 0.0f) {
        return false;
      }
      if (operation.x.value != 0.0f &&
          !packTypedTransformScalar(
              CMD_TRANSFORM_SKEW_X, operation.x, intBuffer, doubleBuffer)) {
        return false;
      }
      if (operation.y.value != 0.0f &&
          !packTypedTransformScalar(
              CMD_TRANSFORM_SKEW_Y, operation.y, intBuffer, doubleBuffer)) {
        return false;
      }
      return true;

    case TransformOperationType::Arbitrary:
      return false;
  }
  return false;
}

bool packTypedTransformToBuffers(
    const Transform& transform,
    std::vector<int>& intBuffer,
    std::vector<double>& doubleBuffer) {
  bool hasArbitrary = false;
  bool hasPercent = false;
  for (const auto& operation : transform.operations) {
    if (operation.type == TransformOperationType::Arbitrary) {
      hasArbitrary = true;
    } else if (
        operation.x.unit == UnitType::Percent ||
        operation.y.unit == UnitType::Percent ||
        operation.z.unit == UnitType::Percent) {
      hasPercent = true;
    }
  }
  if (hasArbitrary) {
    if (hasPercent) {
      return false;
    }
    intBuffer.push_back(CMD_START_OF_TRANSFORM);
    intBuffer.push_back(CMD_TRANSFORM_MATRIX);
    for (const Float element : transform.matrix) {
      doubleBuffer.push_back(static_cast<double>(element));
    }
    intBuffer.push_back(CMD_END_OF_TRANSFORM);
    return true;
  }

  intBuffer.push_back(CMD_START_OF_TRANSFORM);
  for (const auto& operation : transform.operations) {
    if (!packTypedTransformOperation(operation, intBuffer, doubleBuffer)) {
      return false;
    }
  }
  intBuffer.push_back(CMD_END_OF_TRANSFORM);
  return true;
}

bool packTypedBorderRadiusCorner(
    int command,
    const std::optional<ValueUnit>& corner,
    std::vector<int>& intBuffer,
    std::vector<double>& doubleBuffer) {
  if (!corner.has_value()) {
    return true;
  }
  if (corner->unit != UnitType::Point) {
    return false;
  }
  intBuffer.push_back(command);
  intBuffer.push_back(CMD_UNIT_PX);
  doubleBuffer.push_back(static_cast<double>(corner->value));
  return true;
}

bool packTypedBorderRadiiToBuffers(
    const CascadedBorderRadii& borderRadii,
    std::vector<int>& intBuffer,
    std::vector<double>& doubleBuffer) {
  return packTypedBorderRadiusCorner(
             CMD_BORDER_RADIUS, borderRadii.all, intBuffer, doubleBuffer) &&
      packTypedBorderRadiusCorner(
             CMD_BORDER_TOP_LEFT_RADIUS,
             borderRadii.topLeft,
             intBuffer,
             doubleBuffer) &&
      packTypedBorderRadiusCorner(
             CMD_BORDER_TOP_RIGHT_RADIUS,
             borderRadii.topRight,
             intBuffer,
             doubleBuffer) &&
      packTypedBorderRadiusCorner(
             CMD_BORDER_TOP_START_RADIUS,
             borderRadii.topStart,
             intBuffer,
             doubleBuffer) &&
      packTypedBorderRadiusCorner(
             CMD_BORDER_TOP_END_RADIUS,
             borderRadii.topEnd,
             intBuffer,
             doubleBuffer) &&
      packTypedBorderRadiusCorner(
             CMD_BORDER_BOTTOM_LEFT_RADIUS,
             borderRadii.bottomLeft,
             intBuffer,
             doubleBuffer) &&
      packTypedBorderRadiusCorner(
             CMD_BORDER_BOTTOM_RIGHT_RADIUS,
             borderRadii.bottomRight,
             intBuffer,
             doubleBuffer) &&
      packTypedBorderRadiusCorner(
             CMD_BORDER_BOTTOM_START_RADIUS,
             borderRadii.bottomStart,
             intBuffer,
             doubleBuffer) &&
      packTypedBorderRadiusCorner(
             CMD_BORDER_BOTTOM_END_RADIUS,
             borderRadii.bottomEnd,
             intBuffer,
             doubleBuffer) &&
      packTypedBorderRadiusCorner(
             CMD_BORDER_START_START_RADIUS,
             borderRadii.startStart,
             intBuffer,
             doubleBuffer) &&
      packTypedBorderRadiusCorner(
             CMD_BORDER_START_END_RADIUS,
             borderRadii.startEnd,
             intBuffer,
             doubleBuffer) &&
      packTypedBorderRadiusCorner(
             CMD_BORDER_END_START_RADIUS,
             borderRadii.endStart,
             intBuffer,
             doubleBuffer) &&
      packTypedBorderRadiusCorner(
             CMD_BORDER_END_END_RADIUS,
             borderRadii.endEnd,
             intBuffer,
             doubleBuffer);
}

void packTypedBorderColorEdge(
    int command,
    const std::optional<SharedColor>& color,
    std::vector<int>& intBuffer) {
  if (color.has_value() && *color) {
    intBuffer.push_back(command);
    intBuffer.push_back(static_cast<int32_t>(**color));
  }
}

bool packTypedBorderColorsToBuffers(
    const CascadedBorderColors& borderColors,
    std::vector<int>& intBuffer) {
  if ((borderColors.block.has_value() && *borderColors.block) ||
      (borderColors.blockStart.has_value() && *borderColors.blockStart) ||
      (borderColors.blockEnd.has_value() && *borderColors.blockEnd) ||
      (borderColors.horizontal.has_value() && *borderColors.horizontal) ||
      (borderColors.vertical.has_value() && *borderColors.vertical) ||
      (borderColors.inline_.has_value() && *borderColors.inline_) ||
      (borderColors.inlineStart.has_value() && *borderColors.inlineStart) ||
      (borderColors.inlineEnd.has_value() && *borderColors.inlineEnd)) {
    return false;
  }
  packTypedBorderColorEdge(CMD_BORDER_COLOR, borderColors.all, intBuffer);
  packTypedBorderColorEdge(CMD_BORDER_TOP_COLOR, borderColors.top, intBuffer);
  packTypedBorderColorEdge(
      CMD_BORDER_BOTTOM_COLOR, borderColors.bottom, intBuffer);
  packTypedBorderColorEdge(CMD_BORDER_LEFT_COLOR, borderColors.left, intBuffer);
  packTypedBorderColorEdge(
      CMD_BORDER_RIGHT_COLOR, borderColors.right, intBuffer);
  packTypedBorderColorEdge(
      CMD_BORDER_START_COLOR, borderColors.start, intBuffer);
  packTypedBorderColorEdge(CMD_BORDER_END_COLOR, borderColors.end, intBuffer);
  return true;
}

bool packTypedFloatToBuffers(
    int command,
    Float value,
    std::vector<int>& intBuffer,
    std::vector<double>& doubleBuffer) {
  intBuffer.push_back(command);
  doubleBuffer.push_back(static_cast<double>(value));
  return true;
}

bool packTypedColorToBuffers(
    int command,
    const SharedColor& color,
    std::vector<int>& intBuffer) {
  if (!color) {
    return false;
  }
  intBuffer.push_back(command);
  intBuffer.push_back(static_cast<int32_t>(*color));
  return true;
}

bool packTypedPropToBuffers(
    const AnimatedPropBase& animatedProp,
    std::vector<int>& intBuffer,
    std::vector<double>& doubleBuffer) {
  switch (animatedProp.propName) {
    case OPACITY:
      return packTypedFloatToBuffers(
          CMD_OPACITY,
          getPropValue<Float>(animatedProp),
          intBuffer,
          doubleBuffer);
    case SHADOW_OPACITY:
      return packTypedFloatToBuffers(
          CMD_SHADOW_OPACITY,
          getPropValue<Float>(animatedProp),
          intBuffer,
          doubleBuffer);
    case SHADOW_RADIUS:
      return packTypedFloatToBuffers(
          CMD_SHADOW_RADIUS,
          getPropValue<Float>(animatedProp),
          intBuffer,
          doubleBuffer);
    case OUTLINE_OFFSET:
      return packTypedFloatToBuffers(
          CMD_OUTLINE_OFFSET,
          getPropValue<Float>(animatedProp),
          intBuffer,
          doubleBuffer);
    case OUTLINE_WIDTH:
      return packTypedFloatToBuffers(
          CMD_OUTLINE_WIDTH,
          getPropValue<Float>(animatedProp),
          intBuffer,
          doubleBuffer);
    case Z_INDEX:
      // Skipped on the synchronous path to match AnimatedPropSerializer.
      return true;
    case BACKGROUND_COLOR:
      return packTypedColorToBuffers(
          CMD_BACKGROUND_COLOR,
          getPropValue<SharedColor>(animatedProp),
          intBuffer);
    case SHADOW_COLOR:
      return packTypedColorToBuffers(
          CMD_SHADOW_COLOR, getPropValue<SharedColor>(animatedProp), intBuffer);
    case OUTLINE_COLOR:
      return packTypedColorToBuffers(
          CMD_OUTLINE_COLOR,
          getPropValue<SharedColor>(animatedProp),
          intBuffer);
    case BORDER_RADII:
      return packTypedBorderRadiiToBuffers(
          getPropValue<CascadedBorderRadii>(animatedProp),
          intBuffer,
          doubleBuffer);
    case BORDER_COLOR:
      return packTypedBorderColorsToBuffers(
          getPropValue<CascadedBorderColors>(animatedProp), intBuffer);
    case TRANSFORM:
      return packTypedTransformToBuffers(
          getPropValue<Transform>(animatedProp), intBuffer, doubleBuffer);
    default:
      return false;
  }
}

bool packAnimatedPropsToBuffers(
    const AnimatedProps& animatedProps,
    std::vector<int>& intBuffer,
    std::vector<double>& doubleBuffer) {
  if (animatedProps.rawProps) {
    std::optional<folly::dynamic> converted;
    const auto* rawProps = animatedProps.rawProps->getDynamic();
    if (rawProps == nullptr) {
      rawProps = &converted.emplace(animatedProps.rawProps->toDynamic());
    }
    if (!rawProps->isObject()) {
      return false;
    }
    for (const auto& [key, value] : rawProps->items()) {
      if (!packDynamicEntryToBuffers(
              key.getString(), value, intBuffer, doubleBuffer)) {
        return false;
      }
    }
  }
  for (const auto& animatedProp : animatedProps.props) {
    if (animatedProp == nullptr) {
      continue;
    }
    if (!packTypedPropToBuffers(*animatedProp, intBuffer, doubleBuffer)) {
      return false;
    }
  }
  return true;
}

} // namespace

AnimatedPropsBuffer encodeAnimatedProps(
    const std::unordered_map<Tag, AnimatedProps>& updates) {
  AnimatedPropsBuffer buffer;
  buffer.ints.reserve(updates.size() * 4);
  buffer.doubles.reserve(updates.size());
  for (const auto& [tag, animatedProps] : updates) {
    buffer.ints.push_back(CMD_START_OF_VIEW);
    buffer.ints.push_back(tag);
    auto intSize = buffer.ints.size();
    auto doubleSize = buffer.doubles.size();
    if (!packAnimatedPropsToBuffers(
            animatedProps, buffer.ints, buffer.doubles)) {
      buffer.ints.resize(intSize);
      buffer.doubles.resize(doubleSize);
      buffer.ints.push_back(CMD_RAW_PROPS);
      buffer.rawProps.push_back(
          animationbackend::packAnimatedProps(animatedProps));
    }
    buffer.ints.push_back(CMD_END_OF_VIEW);
  }
  return buffer;
}

} // namespace facebook::react
