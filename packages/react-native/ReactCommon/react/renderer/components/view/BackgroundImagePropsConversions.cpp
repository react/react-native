/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "BackgroundImagePropsConversions.h"

#include <glog/logging.h>
#include <react/debug/react_native_expect.h>
#include <react/renderer/components/view/CSSConversions.h>
#include <react/renderer/components/view/conversions.h>
#include <react/renderer/css/CSSBackgroundImage.h>
#include <react/renderer/css/CSSLengthUnit.h>
#include <react/renderer/css/CSSPercentage.h>
#include <react/renderer/css/CSSValueParser.h>
#include <react/renderer/graphics/ColorStop.h>
#include <react/renderer/graphics/ConicGradient.h>
#include <react/renderer/graphics/LinearGradient.h>
#include <react/renderer/graphics/RadialGradient.h>
#include <react/renderer/graphics/ValueUnit.h>

namespace facebook::react {

using RawValueMap = std::unordered_map<std::string, RawValue>;
using RawValueList = std::vector<RawValue>;

// Returns nothing for a missing or non-string uri. An empty uri stays as a
// layer that draws nothing, like `url("")` on the web.
static std::optional<URLBackgroundImage> parseURLBackgroundImage(
    const RawValueMap& rawBackgroundImageMap) {
  auto uriIt = rawBackgroundImageMap.find("uri");
  if (uriIt == rawBackgroundImageMap.end() ||
      !uriIt->second.hasType<std::string>()) {
    return std::nullopt;
  }
  URLBackgroundImage urlBackgroundImage;
  urlBackgroundImage.uri = (std::string)(uriIt->second);
  auto widthIt = rawBackgroundImageMap.find("intrinsicWidth");
  if (widthIt != rawBackgroundImageMap.end() &&
      widthIt->second.hasType<Float>()) {
    urlBackgroundImage.intrinsicWidth = (Float)(widthIt->second);
  }
  auto heightIt = rawBackgroundImageMap.find("intrinsicHeight");
  if (heightIt != rawBackgroundImageMap.end() &&
      heightIt->second.hasType<Float>()) {
    urlBackgroundImage.intrinsicHeight = (Float)(heightIt->second);
  }
  return urlBackgroundImage;
}

inline GradientKeyword parseGradientKeyword(const std::string& keyword) {
  if (keyword == "to top right") {
    return GradientKeyword::ToTopRight;
  } else if (keyword == "to bottom right") {
    return GradientKeyword::ToBottomRight;
  } else if (keyword == "to top left") {
    return GradientKeyword::ToTopLeft;
  } else if (keyword == "to bottom left") {
    return GradientKeyword::ToBottomLeft;
  } else {
    throw std::invalid_argument("Invalid gradient keyword: " + keyword);
  }
}

inline ValueUnit toConicColorStopValueUnit(const RawValue& value) {
  if (!value.hasType<std::string>()) {
    return {};
  }

  auto position = (std::string)value;
  if (position == "0") {
    return {0.0f, UnitType::Percent};
  }

  auto angle = parseCSSProperty<CSSAngle>(position);
  if (std::holds_alternative<CSSAngle>(angle)) {
    return {std::get<CSSAngle>(angle).degrees / 3.6f, UnitType::Percent};
  }

  auto percentage = toValueUnit(value);
  return percentage.unit == UnitType::Percent ? percentage : ValueUnit{};
}

inline void parseGradientPosition(
    const RawValueMap& positionMap,
    RadialGradientPosition& position) {
  auto topIt = positionMap.find("top");
  auto bottomIt = positionMap.find("bottom");
  auto leftIt = positionMap.find("left");
  auto rightIt = positionMap.find("right");

  if (topIt != positionMap.end()) {
    position.top = toValueUnit(topIt->second);
  } else if (bottomIt != positionMap.end()) {
    position.top.reset();
    position.bottom = toValueUnit(bottomIt->second);
  }

  if (leftIt != positionMap.end()) {
    position.left = toValueUnit(leftIt->second);
  } else if (rightIt != positionMap.end()) {
    position.left.reset();
    position.right = toValueUnit(rightIt->second);
  }
}

void parseProcessedBackgroundImage(
    const PropsParserContext& context,
    const RawValue& value,
    std::vector<BackgroundImage>& result) {
  react_native_expect(value.hasType<RawValueList>());
  if (!value.hasType<RawValueList>()) {
    result = {};
    return;
  }

  std::vector<BackgroundImage> backgroundImage{};
  auto rawBackgroundImage = static_cast<RawValueList>(value);
  for (const auto& rawBackgroundImageValue : rawBackgroundImage) {
    bool isMap = rawBackgroundImageValue.hasType<RawValueMap>();
    react_native_expect(isMap);
    if (!isMap) {
      result = {};
      return;
    }

    auto rawBackgroundImageMap =
        static_cast<RawValueMap>(rawBackgroundImageValue);
    auto typeIt = rawBackgroundImageMap.find("type");
    if (typeIt == rawBackgroundImageMap.end() ||
        !typeIt->second.hasType<std::string>()) {
      continue;
    }

    std::string type = (std::string)(typeIt->second);
    std::vector<ColorStop> colorStops;

    auto colorStopsIt = rawBackgroundImageMap.find("colorStops");
    if (colorStopsIt != rawBackgroundImageMap.end() &&
        colorStopsIt->second.hasType<RawValueList>()) {
      auto rawColorStops = static_cast<RawValueList>(colorStopsIt->second);
      for (const auto& stop : rawColorStops) {
        if (stop.hasType<RawValueMap>()) {
          auto stopMap = static_cast<RawValueMap>(stop);
          auto positionIt = stopMap.find("position");
          auto colorIt = stopMap.find("color");

          if (positionIt != stopMap.end() && colorIt != stopMap.end()) {
            ColorStop colorStop;
            if (positionIt->second.hasValue()) {
              auto valueUnit = toValueUnit(positionIt->second);
              if (!valueUnit) {
                result = {};
                return;
              }
              colorStop.position = valueUnit;
            }
            if (colorIt->second.hasValue()) {
              fromRawValue(
                  context.contextContainer,
                  context.surfaceId,
                  colorIt->second,
                  colorStop.color);
            }
            colorStops.push_back(colorStop);
          }
        }
      }
    }

    if (type == "linear-gradient") {
      LinearGradient linearGradient;

      auto directionIt = rawBackgroundImageMap.find("direction");
      if (directionIt != rawBackgroundImageMap.end() &&
          directionIt->second.hasType<RawValueMap>()) {
        auto directionMap = static_cast<RawValueMap>(directionIt->second);

        auto directionTypeIt = directionMap.find("type");
        auto valueIt = directionMap.find("value");

        if (directionTypeIt != directionMap.end() &&
            valueIt != directionMap.end()) {
          std::string directionType = (std::string)(directionTypeIt->second);

          if (directionType == "angle") {
            if (valueIt->second.hasType<Float>()) {
              linearGradient.direction = (Float)(valueIt->second);
            }
          } else if (directionType == "keyword") {
            if (valueIt->second.hasType<std::string>()) {
              linearGradient.direction =
                  parseGradientKeyword((std::string)(valueIt->second));
            }
          }
        }
      }

      if (!colorStops.empty()) {
        linearGradient.colorStops = colorStops;
      }

      backgroundImage.emplace_back(std::move(linearGradient));
    } else if (type == "radial-gradient") {
      RadialGradient radialGradient;
      auto shapeIt = rawBackgroundImageMap.find("shape");
      if (shapeIt != rawBackgroundImageMap.end() &&
          shapeIt->second.hasType<std::string>()) {
        auto shape = (std::string)(shapeIt->second);
        radialGradient.shape = shape == "circle" ? RadialGradientShape::Circle
                                                 : RadialGradientShape::Ellipse;
      }

      auto sizeIt = rawBackgroundImageMap.find("size");
      if (sizeIt != rawBackgroundImageMap.end()) {
        if (sizeIt->second.hasType<std::string>()) {
          auto sizeStr = (std::string)(sizeIt->second);
          if (sizeStr == "closest-side") {
            radialGradient.size.value =
                RadialGradientSize::SizeKeyword::ClosestSide;
          } else if (sizeStr == "farthest-side") {
            radialGradient.size.value =
                RadialGradientSize::SizeKeyword::FarthestSide;
          } else if (sizeStr == "closest-corner") {
            radialGradient.size.value =
                RadialGradientSize::SizeKeyword::ClosestCorner;
          } else if (sizeStr == "farthest-corner") {
            radialGradient.size.value =
                RadialGradientSize::SizeKeyword::FarthestCorner;
          }
        } else if (sizeIt->second.hasType<RawValueMap>()) {
          auto sizeMap = static_cast<RawValueMap>(sizeIt->second);
          auto xIt = sizeMap.find("x");
          auto yIt = sizeMap.find("y");
          if (xIt != sizeMap.end() && yIt != sizeMap.end()) {
            radialGradient.size = RadialGradientSize{
                .value = RadialGradientSize::Dimensions{
                    .x = toValueUnit(xIt->second),
                    .y = toValueUnit(yIt->second)}};
          }
        }

        auto positionIt = rawBackgroundImageMap.find("position");
        if (positionIt != rawBackgroundImageMap.end() &&
            positionIt->second.hasType<RawValueMap>()) {
          auto positionMap = static_cast<RawValueMap>(positionIt->second);

          auto topIt = positionMap.find("top");
          auto bottomIt = positionMap.find("bottom");
          auto leftIt = positionMap.find("left");
          auto rightIt = positionMap.find("right");

          if (topIt != positionMap.end()) {
            auto topValue = toValueUnit(topIt->second);
            radialGradient.position.top = topValue;
          } else if (bottomIt != positionMap.end()) {
            auto bottomValue = toValueUnit(bottomIt->second);
            radialGradient.position.bottom = bottomValue;
          }

          if (leftIt != positionMap.end()) {
            auto leftValue = toValueUnit(leftIt->second);
            radialGradient.position.left = leftValue;
          } else if (rightIt != positionMap.end()) {
            auto rightValue = toValueUnit(rightIt->second);
            radialGradient.position.right = rightValue;
          }
        }
      }

      if (!colorStops.empty()) {
        radialGradient.colorStops = colorStops;
      }

      backgroundImage.emplace_back(std::move(radialGradient));
    } else if (type == "conic-gradient") {
      ConicGradient conicGradient;
      conicGradient.position.top = {50.0f, UnitType::Percent};
      conicGradient.position.left = {50.0f, UnitType::Percent};
      auto fromIt = rawBackgroundImageMap.find("from");
      if (fromIt != rawBackgroundImageMap.end() &&
          fromIt->second.hasType<Float>()) {
        conicGradient.from = (Float)fromIt->second;
      }

      auto positionIt = rawBackgroundImageMap.find("position");
      if (positionIt != rawBackgroundImageMap.end() &&
          positionIt->second.hasType<RawValueMap>()) {
        parseGradientPosition(
            static_cast<RawValueMap>(positionIt->second),
            conicGradient.position);
      }
      conicGradient.colorStops = colorStops;
      backgroundImage.emplace_back(std::move(conicGradient));
    } else if (type == "url") {
      auto urlBackgroundImage = parseURLBackgroundImage(rawBackgroundImageMap);
      if (!urlBackgroundImage) {
        result = {};
        return;
      }
      backgroundImage.emplace_back(std::move(*urlBackgroundImage));
    }
  }

  result = backgroundImage;
}

void parseUnprocessedBackgroundImageList(
    const PropsParserContext& context,
    const std::vector<RawValue>& value,
    std::vector<BackgroundImage>& result) {
  std::vector<BackgroundImage> backgroundImage{};
  for (const auto& rawBackgroundImageValue : value) {
    bool isMap = rawBackgroundImageValue.hasType<RawValueMap>();
    react_native_expect(isMap);
    if (!isMap) {
      result = {};
      return;
    }

    auto rawBackgroundImageMap =
        static_cast<RawValueMap>(rawBackgroundImageValue);

    auto typeIt = rawBackgroundImageMap.find("type");
    if (typeIt == rawBackgroundImageMap.end() ||
        !typeIt->second.hasType<std::string>()) {
      continue;
    }

    std::string type = (std::string)(typeIt->second);
    std::vector<ColorStop> colorStops;

    auto colorStopsIt = rawBackgroundImageMap.find("colorStops");
    if (colorStopsIt != rawBackgroundImageMap.end() &&
        colorStopsIt->second.hasType<RawValueList>()) {
      auto rawColorStops = static_cast<RawValueList>(colorStopsIt->second);
      for (const auto& stop : rawColorStops) {
        if (stop.hasType<RawValueMap>()) {
          auto stopMap = static_cast<RawValueMap>(stop);
          auto positionsIt = stopMap.find("positions");
          auto colorIt = stopMap.find("color");
          if (type == "conic-gradient") {
            const bool isHint =
                colorIt == stopMap.end() || !colorIt->second.hasValue();
            const auto positionCount = positionsIt != stopMap.end() &&
                    positionsIt->second.hasType<RawValueList>()
                ? static_cast<RawValueList>(positionsIt->second).size()
                : 0;
            if ((isHint &&
                 (positionCount != 1 || colorStops.empty() ||
                  !colorStops.back().color)) ||
                (!isHint && positionCount > 2)) {
              result = {};
              return;
            }
          }
          // has only color. e.g. (red, green)
          if (positionsIt == stopMap.end() ||
              (positionsIt->second.hasType<RawValueList>() &&
               static_cast<RawValueList>(positionsIt->second).empty())) {
            auto color = coerceColor(colorIt->second, context);
            if (!color) {
              // invalid color
              result = {};
              return;
            }
            colorStops.push_back(
                ColorStop{.color = std::move(color), .position = ValueUnit()});
            continue;
          }

          // Color hint (red, 20%, blue)
          // or Color Stop with positions (red, 20% 30%)
          if (positionsIt != stopMap.end() &&
              positionsIt->second.hasType<RawValueList>()) {
            auto positions = static_cast<RawValueList>(positionsIt->second);
            for (const auto& position : positions) {
              auto positionValue = type == "conic-gradient"
                  ? toConicColorStopValueUnit(position)
                  : toValueUnit(position);
              if (!positionValue) {
                // invalid position
                result = {};
                return;
              }

              ColorStop colorStop;
              colorStop.position = positionValue;
              if (colorIt != stopMap.end()) {
                auto color = coerceColor(colorIt->second, context);
                if (color) {
                  colorStop.color = color;
                } else if (
                    type == "conic-gradient" && colorIt->second.hasValue()) {
                  result = {};
                  return;
                }
              }
              colorStops.emplace_back(colorStop);
            }
          }
        }
      }
    }

    if (type == "conic-gradient" &&
        (colorStops.size() < 2 || !colorStops.back().color)) {
      result = {};
      return;
    }

    if (type == "linear-gradient") {
      LinearGradient linearGradient;

      auto directionIt = rawBackgroundImageMap.find("direction");
      if (directionIt != rawBackgroundImageMap.end()) {
        if (directionIt->second.hasType<std::string>()) {
          std::string directionStr = (std::string)(directionIt->second);
          auto cssDirection =
              parseCSSProperty<CSSLinearGradientDirection>(directionStr);

          if (std::holds_alternative<CSSLinearGradientDirection>(
                  cssDirection)) {
            const auto& direction =
                std::get<CSSLinearGradientDirection>(cssDirection);

            if (std::holds_alternative<CSSAngle>(direction.value)) {
              linearGradient.direction =
                  std::get<CSSAngle>(direction.value).degrees;
            } else if (std::holds_alternative<
                           CSSLinearGradientDirectionKeyword>(
                           direction.value)) {
              auto keyword =
                  std::get<CSSLinearGradientDirectionKeyword>(direction.value);

              switch (keyword) {
                case CSSLinearGradientDirectionKeyword::ToTopLeft:
                  linearGradient.direction = GradientKeyword::ToTopLeft;
                  break;
                case CSSLinearGradientDirectionKeyword::ToTopRight:
                  linearGradient.direction = GradientKeyword::ToTopRight;
                  break;
                case CSSLinearGradientDirectionKeyword::ToBottomLeft:
                  linearGradient.direction = GradientKeyword::ToBottomLeft;
                  break;
                case CSSLinearGradientDirectionKeyword::ToBottomRight:
                  linearGradient.direction = GradientKeyword::ToBottomRight;
                  break;
              }
            }
          }
        }
      }

      if (!colorStops.empty()) {
        linearGradient.colorStops = colorStops;
      }

      backgroundImage.emplace_back(std::move(linearGradient));
    } else if (type == "radial-gradient") {
      RadialGradient radialGradient;
      auto shapeIt = rawBackgroundImageMap.find("shape");
      if (shapeIt != rawBackgroundImageMap.end() &&
          shapeIt->second.hasType<std::string>()) {
        auto shape = (std::string)(shapeIt->second);
        radialGradient.shape = shape == "circle" ? RadialGradientShape::Circle
                                                 : RadialGradientShape::Ellipse;
      }

      auto sizeIt = rawBackgroundImageMap.find("size");
      if (sizeIt != rawBackgroundImageMap.end()) {
        if (sizeIt->second.hasType<std::string>()) {
          auto sizeStr = (std::string)(sizeIt->second);
          if (sizeStr == "closest-side") {
            radialGradient.size.value =
                RadialGradientSize::SizeKeyword::ClosestSide;
          } else if (sizeStr == "farthest-side") {
            radialGradient.size.value =
                RadialGradientSize::SizeKeyword::FarthestSide;
          } else if (sizeStr == "closest-corner") {
            radialGradient.size.value =
                RadialGradientSize::SizeKeyword::ClosestCorner;
          } else if (sizeStr == "farthest-corner") {
            radialGradient.size.value =
                RadialGradientSize::SizeKeyword::FarthestCorner;
          }
        } else if (sizeIt->second.hasType<RawValueMap>()) {
          auto sizeMap = static_cast<RawValueMap>(sizeIt->second);
          auto xIt = sizeMap.find("x");
          auto yIt = sizeMap.find("y");
          if (xIt != sizeMap.end() && yIt != sizeMap.end()) {
            radialGradient.size = {RadialGradientSize::Dimensions{
                .x = toValueUnit(xIt->second), .y = toValueUnit(yIt->second)}};
          }
        }

        auto positionIt = rawBackgroundImageMap.find("position");
        if (positionIt != rawBackgroundImageMap.end() &&
            positionIt->second.hasType<RawValueMap>()) {
          auto positionMap = static_cast<RawValueMap>(positionIt->second);

          auto topIt = positionMap.find("top");
          auto bottomIt = positionMap.find("bottom");
          auto leftIt = positionMap.find("left");
          auto rightIt = positionMap.find("right");

          if (topIt != positionMap.end()) {
            auto topValue = toValueUnit(topIt->second);
            radialGradient.position.top = topValue;
          } else if (bottomIt != positionMap.end()) {
            auto bottomValue = toValueUnit(bottomIt->second);
            radialGradient.position.bottom = bottomValue;
          }

          if (leftIt != positionMap.end()) {
            auto leftValue = toValueUnit(leftIt->second);
            radialGradient.position.left = leftValue;
          } else if (rightIt != positionMap.end()) {
            auto rightValue = toValueUnit(rightIt->second);
            radialGradient.position.right = rightValue;
          }
        }
      }

      if (!colorStops.empty()) {
        radialGradient.colorStops = colorStops;
      }

      backgroundImage.emplace_back(std::move(radialGradient));
    } else if (type == "conic-gradient") {
      ConicGradient conicGradient;
      conicGradient.position.top = {50.0f, UnitType::Percent};
      conicGradient.position.left = {50.0f, UnitType::Percent};
      auto fromIt = rawBackgroundImageMap.find("from");
      if (fromIt != rawBackgroundImageMap.end() &&
          fromIt->second.hasType<std::string>()) {
        auto from = (std::string)fromIt->second;
        if (from == "0") {
          conicGradient.from = 0.0f;
        } else {
          auto angle = parseCSSProperty<CSSAngle>(from);
          if (!std::holds_alternative<CSSAngle>(angle)) {
            result = {};
            return;
          }
          conicGradient.from = std::get<CSSAngle>(angle).degrees;
        }
      }

      auto positionIt = rawBackgroundImageMap.find("position");
      if (positionIt != rawBackgroundImageMap.end() &&
          positionIt->second.hasType<RawValueMap>()) {
        parseGradientPosition(
            static_cast<RawValueMap>(positionIt->second),
            conicGradient.position);
      }
      conicGradient.colorStops = colorStops;
      backgroundImage.emplace_back(std::move(conicGradient));
    } else if (type == "url") {
      auto urlBackgroundImage = parseURLBackgroundImage(rawBackgroundImageMap);
      if (!urlBackgroundImage) {
        result = {};
        return;
      }
      backgroundImage.emplace_back(std::move(*urlBackgroundImage));
    }
  }

  result = backgroundImage;
}

namespace {
ValueUnit convertLengthPercentageToValueUnit(
    const std::variant<CSSLength, CSSPercentage>& value) {
  if (std::holds_alternative<CSSLength>(value)) {
    return {std::get<CSSLength>(value).value, UnitType::Point};
  } else {
    return {std::get<CSSPercentage>(value).value, UnitType::Percent};
  }
}

void fromCSSColorStop(
    const std::variant<CSSColorStop, CSSColorHint>& item,
    std::vector<ColorStop>& colorStops) {
  if (std::holds_alternative<CSSColorStop>(item)) {
    const auto& colorStop = std::get<CSSColorStop>(item);

    // handle two positions case: [color, position, position] -> push two
    // stops
    if (colorStop.startPosition.has_value() &&
        colorStop.endPosition.has_value()) {
      // first stop with start position
      colorStops.push_back(
          ColorStop{
              .color = colorFromRGBA(
                  colorStop.color.r,
                  colorStop.color.g,
                  colorStop.color.b,
                  colorStop.color.a),
              .position = convertLengthPercentageToValueUnit(
                  *colorStop.startPosition)});

      // second stop with end position (same color)
      colorStops.push_back(
          ColorStop{
              .color = colorFromRGBA(
                  colorStop.color.r,
                  colorStop.color.g,
                  colorStop.color.b,
                  colorStop.color.a),
              .position =
                  convertLengthPercentageToValueUnit(*colorStop.endPosition)});
    } else {
      // single color stop
      ColorStop stop;
      stop.color = colorFromRGBA(
          colorStop.color.r,
          colorStop.color.g,
          colorStop.color.b,
          colorStop.color.a);

      // handle start position if present
      if (colorStop.startPosition.has_value()) {
        stop.position =
            convertLengthPercentageToValueUnit(*colorStop.startPosition);
      }

      colorStops.push_back(stop);
    }
  } else if (std::holds_alternative<CSSColorHint>(item)) {
    const auto& colorHint = std::get<CSSColorHint>(item);
    // color hint: add a stop with null color and the hint position
    ColorStop hintStop;
    hintStop.position = convertLengthPercentageToValueUnit(colorHint.position);
    colorStops.push_back(hintStop);
  }
}

ValueUnit convertAngularPositionToValueUnit(const CSSAngularPosition& value) {
  if (std::holds_alternative<CSSAngle>(value)) {
    return {std::get<CSSAngle>(value).degrees / 3.6f, UnitType::Percent};
  }
  return {std::get<CSSPercentage>(value).value, UnitType::Percent};
}

void fromCSSConicColorStop(
    const std::variant<CSSConicColorStop, CSSConicColorHint>& item,
    std::vector<ColorStop>& colorStops) {
  if (std::holds_alternative<CSSConicColorHint>(item)) {
    ColorStop hint;
    hint.position = convertAngularPositionToValueUnit(
        std::get<CSSConicColorHint>(item).position);
    colorStops.push_back(hint);
    return;
  }

  const auto& colorStop = std::get<CSSConicColorStop>(item);
  ColorStop start;
  start.color = colorFromRGBA(
      colorStop.color.r,
      colorStop.color.g,
      colorStop.color.b,
      colorStop.color.a);
  if (colorStop.startPosition.has_value()) {
    start.position =
        convertAngularPositionToValueUnit(*colorStop.startPosition);
  }
  colorStops.push_back(start);

  if (colorStop.endPosition.has_value()) {
    ColorStop end;
    end.color = start.color;
    end.position = convertAngularPositionToValueUnit(*colorStop.endPosition);
    colorStops.push_back(end);
  }
}

std::optional<BackgroundImage> fromCSSBackgroundImage(
    const CSSBackgroundImage& cssBackgroundImage) {
  if (std::holds_alternative<CSSURLFunction>(cssBackgroundImage)) {
    const auto& urlFunc = std::get<CSSURLFunction>(cssBackgroundImage);
    URLBackgroundImage urlBackgroundImage;
    urlBackgroundImage.uri = urlFunc.url;
    return BackgroundImage{urlBackgroundImage};
  }

  if (std::holds_alternative<CSSConicGradientFunction>(cssBackgroundImage)) {
    const auto& gradient =
        std::get<CSSConicGradientFunction>(cssBackgroundImage);
    ConicGradient conicGradient;
    conicGradient.from = gradient.from.degrees;

    const auto& position = gradient.position;
    if (position.top.has_value()) {
      conicGradient.position.top =
          convertLengthPercentageToValueUnit(*position.top);
    }
    if (position.bottom.has_value()) {
      conicGradient.position.bottom =
          convertLengthPercentageToValueUnit(*position.bottom);
    }
    if (position.left.has_value()) {
      conicGradient.position.left =
          convertLengthPercentageToValueUnit(*position.left);
    }
    if (position.right.has_value()) {
      conicGradient.position.right =
          convertLengthPercentageToValueUnit(*position.right);
    }
    for (const auto& item : gradient.items) {
      fromCSSConicColorStop(item, conicGradient.colorStops);
    }
    return BackgroundImage{conicGradient};
  } else if (std::holds_alternative<CSSLinearGradientFunction>(
                 cssBackgroundImage)) {
    const auto& gradient =
        std::get<CSSLinearGradientFunction>(cssBackgroundImage);
    LinearGradient linearGradient;

    if (gradient.direction.has_value()) {
      if (std::holds_alternative<CSSAngle>(gradient.direction->value)) {
        const auto& angle = std::get<CSSAngle>(gradient.direction->value);
        linearGradient.direction = angle.degrees;
      } else if (std::holds_alternative<CSSLinearGradientDirectionKeyword>(
                     gradient.direction->value)) {
        const auto& dirKeyword = std::get<CSSLinearGradientDirectionKeyword>(
            gradient.direction->value);
        switch (dirKeyword) {
          case CSSLinearGradientDirectionKeyword::ToTopLeft:
            linearGradient.direction = GradientKeyword::ToTopLeft;
            break;
          case CSSLinearGradientDirectionKeyword::ToTopRight:
            linearGradient.direction = GradientKeyword::ToTopRight;
            break;
          case CSSLinearGradientDirectionKeyword::ToBottomLeft:
            linearGradient.direction = GradientKeyword::ToBottomLeft;
            break;
          case CSSLinearGradientDirectionKeyword::ToBottomRight:
            linearGradient.direction = GradientKeyword::ToBottomRight;
            break;
        }
      }
    }

    for (const auto& item : gradient.items) {
      fromCSSColorStop(item, linearGradient.colorStops);
    }

    return BackgroundImage{linearGradient};

  } else if (std::holds_alternative<CSSRadialGradientFunction>(
                 cssBackgroundImage)) {
    const auto& gradient =
        std::get<CSSRadialGradientFunction>(cssBackgroundImage);
    RadialGradient radialGradient;

    if (gradient.shape.has_value()) {
      radialGradient.shape = (*gradient.shape == CSSRadialGradientShape::Circle)
          ? RadialGradientShape::Circle
          : RadialGradientShape::Ellipse;
    }

    if (gradient.size.has_value()) {
      if (std::holds_alternative<CSSRadialGradientSizeKeyword>(
              *gradient.size)) {
        const auto& sizeKeyword =
            std::get<CSSRadialGradientSizeKeyword>(*gradient.size);
        switch (sizeKeyword) {
          case CSSRadialGradientSizeKeyword::ClosestSide:
            radialGradient.size.value =
                RadialGradientSize::SizeKeyword::ClosestSide;
            break;
          case CSSRadialGradientSizeKeyword::ClosestCorner:
            radialGradient.size.value =
                RadialGradientSize::SizeKeyword::ClosestCorner;
            break;
          case CSSRadialGradientSizeKeyword::FarthestSide:
            radialGradient.size.value =
                RadialGradientSize::SizeKeyword::FarthestSide;
            break;
          case CSSRadialGradientSizeKeyword::FarthestCorner:
            radialGradient.size.value =
                RadialGradientSize::SizeKeyword::FarthestCorner;
            break;
        }
      } else if (std::holds_alternative<CSSRadialGradientExplicitSize>(
                     *gradient.size)) {
        const auto& explicitSize =
            std::get<CSSRadialGradientExplicitSize>(*gradient.size);
        radialGradient.size.value = RadialGradientSize::Dimensions{
            .x = convertLengthPercentageToValueUnit(explicitSize.sizeX),
            .y = convertLengthPercentageToValueUnit(explicitSize.sizeY)};
      }
    }

    if (gradient.position.has_value()) {
      const auto& pos = *gradient.position;
      if (pos.top.has_value()) {
        radialGradient.position.top =
            convertLengthPercentageToValueUnit(*pos.top);
      }
      if (pos.bottom.has_value()) {
        radialGradient.position.bottom =
            convertLengthPercentageToValueUnit(*pos.bottom);
      }
      if (pos.left.has_value()) {
        radialGradient.position.left =
            convertLengthPercentageToValueUnit(*pos.left);
      }
      if (pos.right.has_value()) {
        radialGradient.position.right =
            convertLengthPercentageToValueUnit(*pos.right);
      }
    }

    for (const auto& item : gradient.items) {
      fromCSSColorStop(item, radialGradient.colorStops);
    }

    return BackgroundImage{radialGradient};
  }

  return std::nullopt;
}
} // namespace

void parseUnprocessedBackgroundImageString(
    const std::string& value,
    std::vector<BackgroundImage>& result) {
  auto backgroundImageList = parseCSSProperty<CSSBackgroundImageList>(value);
  if (!std::holds_alternative<CSSBackgroundImageList>(backgroundImageList)) {
    result = {};
    return;
  }

  std::vector<BackgroundImage> backgroundImages;
  for (const auto& cssBackgroundImage :
       std::get<CSSBackgroundImageList>(backgroundImageList)) {
    if (auto backgroundImage = fromCSSBackgroundImage(cssBackgroundImage)) {
      backgroundImages.push_back(std::move(*backgroundImage));
    } else {
      result = {};
      return;
    }
  }

  result = std::move(backgroundImages);
}

} // namespace facebook::react
