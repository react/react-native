/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

/*
 * Adapted from react-native-windows under the MIT license.
 */

#include "InterpolationAnimatedNode.h"

#include <folly/Conv.h>
#include <glog/logging.h>
#include <react/debug/react_native_assert.h>
#include <react/renderer/animated/NativeAnimatedNodesManager.h>
#include <react/renderer/animated/drivers/AnimationDriverUtils.h>
#include <react/renderer/animated/internal/primitives.h>
#include <react/renderer/animated/nodes/PropsAnimatedNode.h>
#include <react/renderer/graphics/HostPlatformColor.h>
#include <algorithm>
#include <string_view>

namespace facebook::react {

namespace {

bool isNonNumericString(const folly::dynamic& value) {
  return value.isString() &&
      !folly::tryTo<double>(value.getString()).hasValue();
}

// Returns the end of the number that starts at `start`, or `start` if there is
// none. Accepts the same numbers as `numericComponentRegex` in
// AnimatedInterpolation.js.
size_t findNumberEnd(std::string_view text, size_t start) {
  const auto skipDigits = [&](size_t pos) {
    while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') {
      pos++;
    }
    return pos;
  };
  const auto skipSign = [&](size_t pos) {
    return pos < text.size() && (text[pos] == '+' || text[pos] == '-') ? pos + 1
                                                                       : pos;
  };

  const auto integerStart = skipSign(start);
  auto end = skipDigits(integerStart);
  const bool hasInteger = end > integerStart;
  if (end < text.size() && text[end] == '.') {
    const auto fractionEnd = skipDigits(end + 1);
    if (hasInteger || fractionEnd > end + 1) {
      end = fractionEnd;
    }
  }
  if (end == integerStart) {
    return start;
  }
  if (end < text.size() && (text[end] == 'e' || text[end] == 'E')) {
    const auto exponentStart = skipSign(end + 1);
    const auto exponentEnd = skipDigits(exponentStart);
    if (exponentEnd > exponentStart) {
      end = exponentEnd;
    }
  }
  return end;
}

struct NumericComponents {
  std::vector<std::string> literals;
  std::vector<double> numbers;
};

NumericComponents parseNumericComponents(std::string_view text) {
  NumericComponents result;
  size_t literalStart = 0;
  size_t pos = 0;
  while (pos < text.size()) {
    const auto end = findNumberEnd(text, pos);
    if (end == pos) {
      pos++;
      continue;
    }
    result.literals.emplace_back(text.substr(literalStart, pos - literalStart));
    result.numbers.push_back(
        folly::tryTo<double>(text.substr(pos, end - pos)).value_or(0.0));
    literalStart = pos = end;
  }
  result.literals.emplace_back(text.substr(literalStart));
  return result;
}

// The CSS parsers do not accept exponents, so always use fixed notation.
void appendNumber(double value, std::string& result) {
  constexpr unsigned int kMaxFractionDigits = 6;
  std::string number;
  folly::toAppend(value, &number, folly::DtoaMode::FIXED, kMaxFractionDigits);
  if (number.find('.') != std::string::npos) {
    number.erase(number.find_last_not_of('0') + 1);
    if (number.back() == '.') {
      number.pop_back();
    }
  }
  result += number;
}

} // namespace

InterpolationAnimatedNode::InterpolationAnimatedNode(
    Tag tag,
    const folly::dynamic& config,
    NativeAnimatedNodesManager& manager)
    : ValueAnimatedNode(tag, config, manager) {
  // inputRange example: [0, 1, 10], [1, 1.4, 1.5]
  const auto& nodeConfig = getConfig();
  for (const auto& rangeValue : nodeConfig["inputRange"]) {
    inputRanges_.push_back(rangeValue.asDouble());
  }

  const auto* outputTypeValue = nodeConfig.get_ptr("outputType");
  const auto outputType =
      outputTypeValue != nullptr && outputTypeValue->isString()
      ? outputTypeValue->getString()
      : "";
  outputType_ = outputType;
  if (outputType == "color") {
    isColorValue_ = true;
    for (const auto& rangeValue : nodeConfig["outputRange"]) {
      colorOutputRanges_.push_back(static_cast<int>(rangeValue.asInt()));
    }
  } else if (outputType == "platform_color") {
    for (const auto& rangeValue : nodeConfig["outputRange"]) {
      platformColorOutputRanges_.push_back(rangeValue);
    }
  } else if (const auto& outputRange = nodeConfig["outputRange"]; std::any_of(
                 outputRange.begin(), outputRange.end(), isNonNumericString)) {
    parseStringOutputRange(outputRange);
  } else {
    for (const auto& rangeValue : outputRange) {
      defaultOutputRanges_.push_back(rangeValue.asDouble());
    }
  }

  extrapolateLeft_ = nodeConfig["extrapolateLeft"].asString();
  extrapolateRight_ = nodeConfig["extrapolateRight"].asString();

  // Optional non-uniform easing stops baked from a JS interpolation `easing`
  // function, as [position, value] pairs. Absent for interpolations without
  // custom easing.
  if (auto easingStopsIt = nodeConfig.find("easingStops");
      easingStopsIt != nodeConfig.items().end()) {
    const auto& easingStops = easingStopsIt->second;
    react_native_assert(easingStops.type() == folly::dynamic::ARRAY);
    for (const auto& stop : easingStops) {
      react_native_assert(
          stop.type() == folly::dynamic::ARRAY && stop.size() == 2);
      easingStopInputs_.push_back(stop[0].asDouble());
      easingStopOutputs_.push_back(stop[1].asDouble());
    }
  }
}

void InterpolationAnimatedNode::parseStringOutputRange(
    const folly::dynamic& outputRange) {
  isStringValue_ = true;
  for (const auto& rangeValue : outputRange) {
    const auto text = rangeValue.asString();
    auto components = parseNumericComponents(text);
    if (stringLiterals_.empty()) {
      stringValue_ = text;
      stringLiterals_ = std::move(components.literals);
      stringOutputRanges_.resize(components.numbers.size());
    } else if (components.numbers.size() != stringOutputRanges_.size()) {
      LOG(ERROR)
          << "All elements of an interpolation outputRange should have the same number of components: "
          << text;
      components.numbers.resize(stringOutputRanges_.size());
    }
    for (size_t i = 0; i < stringOutputRanges_.size(); ++i) {
      stringOutputRanges_[i].push_back(components.numbers[i]);
    }
  }
}

double InterpolationAnimatedNode::easeRatio(double ratio) const {
  // No easing, or out-of-range ratio (extrapolation) — leave it untouched.
  if (easingStopInputs_.size() < 2 || ratio < 0.0 || ratio > 1.0) {
    return ratio;
  }
  // Binary search for the stop segment [lower, upper] bracketing `ratio`.
  const auto it = std::upper_bound(
      easingStopInputs_.begin(), easingStopInputs_.end(), ratio);
  if (it == easingStopInputs_.begin()) {
    return easingStopOutputs_.front();
  }
  if (it == easingStopInputs_.end()) {
    return easingStopOutputs_.back();
  }
  const auto upper = static_cast<size_t>(it - easingStopInputs_.begin());
  const auto lower = upper - 1;
  const auto inputLo = easingStopInputs_[lower];
  const auto inputHi = easingStopInputs_[upper];
  if (inputHi == inputLo) {
    return easingStopOutputs_[upper];
  }
  const auto weight = (ratio - inputLo) / (inputHi - inputLo);
  return easingStopOutputs_[lower] +
      (easingStopOutputs_[upper] - easingStopOutputs_[lower]) * weight;
}

void InterpolationAnimatedNode::update() {
  if (parentTag_ == animated::undefinedAnimatedNodeIdentifier) {
    return;
  }

  if (const auto node =
          manager_->getAnimatedNode<ValueAnimatedNode>(parentTag_)) {
    if (outputType_ == "color") {
      setRawValue(interpolateColor(node->getValue()));
    } else if (outputType_ == "platform_color") {
      setRawValue(interpolatePlatformColor(node->getValue()));
    } else if (isStringValue_) {
      stringValue_ = interpolateString(node->getValue());
    } else {
      setRawValue(interpolateValue(node->getValue(), defaultOutputRanges_));
    }
  }
}

void InterpolationAnimatedNode::onDetachedFromNode(Tag animatedNodeTag) {
  assert(parentTag_ == animatedNodeTag);
  parentTag_ = animated::undefinedAnimatedNodeIdentifier;
}

void InterpolationAnimatedNode::onAttachToNode(Tag animatedNodeTag) {
  assert(!parentTag_);
  parentTag_ = animatedNodeTag;
}

folly::dynamic InterpolationAnimatedNode::getPropValue() const {
  return isStringValue_ ? folly::dynamic(stringValue_)
                        : ValueAnimatedNode::getPropValue();
}

std::string InterpolationAnimatedNode::interpolateString(double value) {
  auto result = stringLiterals_.front();
  for (size_t i = 0; i < stringOutputRanges_.size(); ++i) {
    appendNumber(interpolateValue(value, stringOutputRanges_[i]), result);
    result += stringLiterals_[i + 1];
  }
  return result;
}

double InterpolationAnimatedNode::interpolateValue(
    double value,
    const std::vector<double>& outputRange) {
  // Compute range index
  int index = 1;
  for (; index < inputRanges_.size() - 1; ++index) {
    if (inputRanges_[index] >= value) {
      break;
    }
  }
  index--;

  const auto inputMin = inputRanges_[index];
  const auto inputMax = inputRanges_[index + 1];
  const auto outputMin = outputRange[index];
  const auto outputMax = outputRange[index + 1];

  if (!easingStopInputs_.empty() && inputMin != inputMax) {
    const auto ratio = (value - inputMin) / (inputMax - inputMin);
    if (ratio >= 0.0 && ratio <= 1.0) {
      // In-range: map the eased ratio straight to the output. The easing may
      // overshoot [0, 1] (e.g. Easing.back/elastic); that overshoot must be
      // preserved, not clamped — it comes from the easing, not from an
      // out-of-range input. This matches JS, where easing runs after
      // extrapolation handling. Out-of-range inputs fall through to linear
      // extrapolation below (the stops only cover [0, 1]).
      return outputMin + easeRatio(ratio) * (outputMax - outputMin);
    }
  }

  return interpolate(
      value,
      inputMin,
      inputMax,
      outputMin,
      outputMax,
      extrapolateLeft_,
      extrapolateRight_);
}

double InterpolationAnimatedNode::interpolateColor(double value) {
  // Compute range index
  int index = 1;
  for (; index < inputRanges_.size() - 1; ++index) {
    if (inputRanges_[index] >= value) {
      break;
    }
  }
  index--;

  const auto outputMin = colorOutputRanges_[index];
  const auto outputMax = colorOutputRanges_[index + 1];
  if (outputMin == outputMax) {
    return outputMin;
  }

  const auto inputMin = inputRanges_[index];
  const auto inputMax = inputRanges_[index + 1];
  if (inputMin == inputMax) {
    if (value <= inputMin) {
      return static_cast<int32_t>(outputMin);
    } else {
      return static_cast<int32_t>(outputMax);
    }
  }

  const auto ratio = easeRatio(interpolate(
      value,
      inputMin,
      inputMax,
      0.0,
      1.0,
      extrapolateLeft_,
      extrapolateRight_));

  auto outputMinA = alphaFromHostPlatformColor(outputMin);
  auto outputMinR = redFromHostPlatformColor(outputMin);
  auto outputMinG = greenFromHostPlatformColor(outputMin);
  auto outputMinB = blueFromHostPlatformColor(outputMin);

  auto outputMaxA = alphaFromHostPlatformColor(outputMax);
  auto outputMaxR = redFromHostPlatformColor(outputMax);
  auto outputMaxG = greenFromHostPlatformColor(outputMax);
  auto outputMaxB = blueFromHostPlatformColor(outputMax);

  auto outputValueA = ratio * (outputMaxA - outputMinA) + outputMinA;
  auto outputValueR = ratio * (outputMaxR - outputMinR) + outputMinR;
  auto outputValueG = ratio * (outputMaxG - outputMinG) + outputMinG;
  auto outputValueB = ratio * (outputMaxB - outputMinB) + outputMinB;

  return static_cast<int32_t>(hostPlatformColorFromRGBA(
      static_cast<uint8_t>(std::clamp(outputValueR, 0.0, 255.0)),
      static_cast<uint8_t>(std::clamp(outputValueG, 0.0, 255.0)),
      static_cast<uint8_t>(std::clamp(outputValueB, 0.0, 255.0)),
      static_cast<uint8_t>(std::clamp(outputValueA, 0.0, 255.0))));
}

double InterpolationAnimatedNode::interpolatePlatformColor(double value) {
  if (connectedRootTag_ == animated::undefinedAnimatedNodeIdentifier) {
    connectedRootTag_ = resolveConnectedRootTag();
  }

  // Compute range index
  size_t index = 1;
  for (; index < inputRanges_.size() - 1; ++index) {
    if (inputRanges_[index] >= value) {
      break;
    }
  }
  index--;
  SharedColor outputMinSharedColor;
  SharedColor outputMaxSharedColor;
  if (manager_ != nullptr) {
    manager_->resolvePlatformColor(
        connectedRootTag_,
        RawValue(platformColorOutputRanges_[index]),
        outputMinSharedColor);
    manager_->resolvePlatformColor(
        connectedRootTag_,
        RawValue(platformColorOutputRanges_[index + 1]),
        outputMaxSharedColor);
  }
  auto outputMin = *outputMinSharedColor;
  auto outputMax = *outputMaxSharedColor;

  if (outputMin == outputMax) {
    return outputMin;
  }

  const auto inputMin = inputRanges_[index];
  const auto inputMax = inputRanges_[index + 1];
  if (inputMin == inputMax) {
    if (value <= inputMin) {
      return static_cast<int32_t>(outputMin);
    } else {
      return static_cast<int32_t>(outputMax);
    }
  }

  const auto ratio = easeRatio(interpolate(
      value,
      inputMin,
      inputMax,
      0.0,
      1.0,
      extrapolateLeft_,
      extrapolateRight_));

  auto outputMinA = alphaFromHostPlatformColor(outputMin);
  auto outputMinR = redFromHostPlatformColor(outputMin);
  auto outputMinG = greenFromHostPlatformColor(outputMin);
  auto outputMinB = blueFromHostPlatformColor(outputMin);

  auto outputMaxA = alphaFromHostPlatformColor(outputMax);
  auto outputMaxR = redFromHostPlatformColor(outputMax);
  auto outputMaxG = greenFromHostPlatformColor(outputMax);
  auto outputMaxB = blueFromHostPlatformColor(outputMax);

  auto outputValueA = ratio * (outputMaxA - outputMinA) + outputMinA;
  auto outputValueR = ratio * (outputMaxR - outputMinR) + outputMinR;
  auto outputValueG = ratio * (outputMaxG - outputMinG) + outputMinG;
  auto outputValueB = ratio * (outputMaxB - outputMinB) + outputMinB;

  return static_cast<int32_t>(hostPlatformColorFromRGBA(
      static_cast<uint8_t>(std::clamp(outputValueR, 0.0, 255.0)),
      static_cast<uint8_t>(std::clamp(outputValueG, 0.0, 255.0)),
      static_cast<uint8_t>(std::clamp(outputValueB, 0.0, 255.0)),
      static_cast<uint8_t>(std::clamp(outputValueA, 0.0, 255.0))));
}

SurfaceId InterpolationAnimatedNode::resolveConnectedRootTag() const {
  // find nearest connected props node
  std::deque<Tag> nodesQueue{tag()};
  while (!nodesQueue.empty()) {
    auto nodeTag = nodesQueue.front();
    nodesQueue.pop_front();
    if (auto node = manager_->getAnimatedNode<AnimatedNode>(nodeTag)) {
      if (node->type() == AnimatedNodeType::Props) {
        if (auto propsNode = static_cast<PropsAnimatedNode*>(node)) {
          return propsNode->connectedRootTag();
        }
        break;
      }
      auto children = node->getChildren();
      nodesQueue.insert(nodesQueue.end(), children.begin(), children.end());
    }
  }

  LOG(ERROR)
      << "InterpolationAnimatedNode: Unable to resolve connected root tag";
  return animated::undefinedAnimatedNodeIdentifier;
}

} // namespace facebook::react
