/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ScrollEvent.h"

#include <memory>

namespace facebook::react {

namespace {

constexpr jsi::UUID kScrollEventPropNamesUuid{
    0x7c3e4f91,
    0x2b08,
    0x4e65,
    0x9a12,
    0x6d58f1c30e74ULL};

struct ScrollEventPropNames {
  explicit ScrollEventPropNames(jsi::Runtime& runtime)
      : x(jsi::PropNameID::forAscii(runtime, "x")),
        y(jsi::PropNameID::forAscii(runtime, "y")),
        top(jsi::PropNameID::forAscii(runtime, "top")),
        left(jsi::PropNameID::forAscii(runtime, "left")),
        bottom(jsi::PropNameID::forAscii(runtime, "bottom")),
        right(jsi::PropNameID::forAscii(runtime, "right")),
        width(jsi::PropNameID::forAscii(runtime, "width")),
        height(jsi::PropNameID::forAscii(runtime, "height")),
        contentOffset(jsi::PropNameID::forAscii(runtime, "contentOffset")),
        contentInset(jsi::PropNameID::forAscii(runtime, "contentInset")),
        contentSize(jsi::PropNameID::forAscii(runtime, "contentSize")),
        layoutMeasurement(
            jsi::PropNameID::forAscii(runtime, "layoutMeasurement")),
        zoomScale(jsi::PropNameID::forAscii(runtime, "zoomScale")),
        timestamp(jsi::PropNameID::forAscii(runtime, "timestamp")),
        responderIgnoreScroll(
            jsi::PropNameID::forAscii(runtime, "responderIgnoreScroll")),
        targetContentOffset(
            jsi::PropNameID::forAscii(runtime, "targetContentOffset")),
        velocity(jsi::PropNameID::forAscii(runtime, "velocity")) {}

  jsi::PropNameID x;
  jsi::PropNameID y;
  jsi::PropNameID top;
  jsi::PropNameID left;
  jsi::PropNameID bottom;
  jsi::PropNameID right;
  jsi::PropNameID width;
  jsi::PropNameID height;
  jsi::PropNameID contentOffset;
  jsi::PropNameID contentInset;
  jsi::PropNameID contentSize;
  jsi::PropNameID layoutMeasurement;
  jsi::PropNameID zoomScale;
  jsi::PropNameID timestamp;
  jsi::PropNameID responderIgnoreScroll;
  jsi::PropNameID targetContentOffset;
  jsi::PropNameID velocity;
};

const ScrollEventPropNames& getScrollEventPropNames(jsi::Runtime& runtime) {
  auto data = runtime.getRuntimeData(kScrollEventPropNamesUuid);
  if (!data) {
    data = std::make_shared<ScrollEventPropNames>(runtime);
    runtime.setRuntimeData(kScrollEventPropNamesUuid, data);
  }
  return *std::static_pointer_cast<ScrollEventPropNames>(data);
}

jsi::Object serializeScrollEvent(
    jsi::Runtime& runtime,
    const ScrollEventPropNames& propNames,
    const ScrollEvent& event) {
  auto payload = jsi::Object(runtime);

  {
    auto contentOffsetObj = jsi::Object(runtime);
    contentOffsetObj.setProperty(runtime, propNames.x, event.contentOffset.x);
    contentOffsetObj.setProperty(runtime, propNames.y, event.contentOffset.y);
    payload.setProperty(runtime, propNames.contentOffset, contentOffsetObj);
  }

  {
    auto contentInsetObj = jsi::Object(runtime);
    contentInsetObj.setProperty(runtime, propNames.top, event.contentInset.top);
    contentInsetObj.setProperty(
        runtime, propNames.left, event.contentInset.left);
    contentInsetObj.setProperty(
        runtime, propNames.bottom, event.contentInset.bottom);
    contentInsetObj.setProperty(
        runtime, propNames.right, event.contentInset.right);
    payload.setProperty(runtime, propNames.contentInset, contentInsetObj);
  }

  {
    auto contentSizeObj = jsi::Object(runtime);
    contentSizeObj.setProperty(
        runtime, propNames.width, event.contentSize.width);
    contentSizeObj.setProperty(
        runtime, propNames.height, event.contentSize.height);
    payload.setProperty(runtime, propNames.contentSize, contentSizeObj);
  }

  {
    auto containerSizeObj = jsi::Object(runtime);
    containerSizeObj.setProperty(
        runtime, propNames.width, event.containerSize.width);
    containerSizeObj.setProperty(
        runtime, propNames.height, event.containerSize.height);
    payload.setProperty(runtime, propNames.layoutMeasurement, containerSizeObj);
  }

  payload.setProperty(runtime, propNames.zoomScale, event.zoomScale);
  payload.setProperty(runtime, propNames.timestamp, event.timestamp * 1000);
  payload.setProperty(
      runtime, propNames.responderIgnoreScroll, event.responderIgnoreScroll);

  return payload;
}

} // namespace

jsi::Value ScrollEvent::asJSIValue(jsi::Runtime& runtime) const {
  return serializeScrollEvent(runtime, getScrollEventPropNames(runtime), *this);
}

folly::dynamic ScrollEvent::asDynamic() const {
  auto contentOffsetObj =
      folly::dynamic::object("x", contentOffset.x)("y", contentOffset.y);

  auto contentInsetObj = folly::dynamic::object("top", contentInset.top)(
      "left", contentInset.left)("bottom", contentInset.bottom)(
      "right", contentInset.right);

  auto contentSizeObj = folly::dynamic::object("width", contentSize.width)(
      "height", contentSize.height);

  auto containerSizeObj = folly::dynamic::object("width", containerSize.width)(
      "height", containerSize.height);

  auto metrics =
      folly::dynamic::object("contentOffset", std::move(contentOffsetObj))(
          "contentInset", std::move(contentInsetObj))(
          "contentSize", std::move(contentSizeObj))(
          "layoutMeasurement", std::move(containerSizeObj))(
          "zoomScale", zoomScale)("timestamp", timestamp * 1000)(
          "responderIgnoreScroll", responderIgnoreScroll);

  return metrics;
};

std::optional<double> ScrollEvent::extractValue(
    const std::vector<std::string>& path) const {
  if (path.size() == 1 && path[0] == "zoomScale") {
    return zoomScale;
  } else if (path.size() == 2 && path[0] == "contentOffset") {
    if (path[1] == "x") {
      return contentOffset.x;
    } else if (path[1] == "y") {
      return contentOffset.y;
    }
  }

  return EventPayload::extractValue(path);
}

EventPayloadType ScrollEvent::getType() const {
  return EventPayloadType::ScrollEvent;
}

jsi::Value ScrollEndDragEvent::asJSIValue(jsi::Runtime& runtime) const {
  const auto& propNames = getScrollEventPropNames(runtime);
  auto payload = serializeScrollEvent(runtime, propNames, *this);

  {
    auto targetContentOffsetObj = jsi::Object(runtime);
    targetContentOffsetObj.setProperty(
        runtime, propNames.x, targetContentOffset.x);
    targetContentOffsetObj.setProperty(
        runtime, propNames.y, targetContentOffset.y);
    payload.setProperty(
        runtime, propNames.targetContentOffset, targetContentOffsetObj);
  }

  {
    auto velocityObj = jsi::Object(runtime);
    velocityObj.setProperty(runtime, propNames.x, velocity.x);
    velocityObj.setProperty(runtime, propNames.y, velocity.y);
    payload.setProperty(runtime, propNames.velocity, velocityObj);
  }

  return payload;
}

folly::dynamic ScrollEndDragEvent::asDynamic() const {
  auto metrics = ScrollEvent::asDynamic();

  auto targetContentOffsetObj = folly::dynamic::object(
      "x", targetContentOffset.x)("y", targetContentOffset.y);
  metrics["targetContentOffset"] = std::move(targetContentOffsetObj);

  auto velocityObj = folly::dynamic::object("x", velocity.x)("y", velocity.y);
  metrics["velocity"] = std::move(velocityObj);

  return metrics;
};

#if RN_DEBUG_STRING_CONVERTIBLE

std::string getDebugName(const ScrollEvent& /*scrollEvent*/) {
  return "ScrollEvent";
}

std::vector<DebugStringConvertibleObject> getDebugProps(
    const ScrollEvent& scrollEvent,
    DebugStringConvertibleOptions options) {
  return {
      {"contentOffset",
       getDebugDescription(scrollEvent.contentOffset, options)},
      {"contentInset", getDebugDescription(scrollEvent.contentInset, options)},
      {"contentSize", getDebugDescription(scrollEvent.contentSize, options)},
      {"layoutMeasurement",
       getDebugDescription(scrollEvent.containerSize, options)},
      {"zoomScale", getDebugDescription(scrollEvent.zoomScale, options)},
      {"timestamp", getDebugDescription(scrollEvent.timestamp, options)}};
}

#endif

} // namespace facebook::react
