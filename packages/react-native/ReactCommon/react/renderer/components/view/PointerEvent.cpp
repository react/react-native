/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "PointerEvent.h"

namespace facebook::react {

namespace {

constexpr jsi::UUID kPointerEventPropNamesUuid{
    0x9f2c5b14,
    0x8e31,
    0x4a69,
    0x9c07,
    0x51a8d6f32b4cULL};

struct PointerEventPropNames {
  explicit PointerEventPropNames(jsi::Runtime& runtime)
      : pointerId(jsi::PropNameID::forAscii(runtime, "pointerId")),
        pressure(jsi::PropNameID::forAscii(runtime, "pressure")),
        pointerType(jsi::PropNameID::forAscii(runtime, "pointerType")),
        clientX(jsi::PropNameID::forAscii(runtime, "clientX")),
        clientY(jsi::PropNameID::forAscii(runtime, "clientY")),
        x(jsi::PropNameID::forAscii(runtime, "x")),
        y(jsi::PropNameID::forAscii(runtime, "y")),
        pageX(jsi::PropNameID::forAscii(runtime, "pageX")),
        pageY(jsi::PropNameID::forAscii(runtime, "pageY")),
        screenX(jsi::PropNameID::forAscii(runtime, "screenX")),
        screenY(jsi::PropNameID::forAscii(runtime, "screenY")),
        offsetX(jsi::PropNameID::forAscii(runtime, "offsetX")),
        offsetY(jsi::PropNameID::forAscii(runtime, "offsetY")),
        width(jsi::PropNameID::forAscii(runtime, "width")),
        height(jsi::PropNameID::forAscii(runtime, "height")),
        tiltX(jsi::PropNameID::forAscii(runtime, "tiltX")),
        tiltY(jsi::PropNameID::forAscii(runtime, "tiltY")),
        detail(jsi::PropNameID::forAscii(runtime, "detail")),
        buttons(jsi::PropNameID::forAscii(runtime, "buttons")),
        tangentialPressure(
            jsi::PropNameID::forAscii(runtime, "tangentialPressure")),
        twist(jsi::PropNameID::forAscii(runtime, "twist")),
        ctrlKey(jsi::PropNameID::forAscii(runtime, "ctrlKey")),
        shiftKey(jsi::PropNameID::forAscii(runtime, "shiftKey")),
        altKey(jsi::PropNameID::forAscii(runtime, "altKey")),
        metaKey(jsi::PropNameID::forAscii(runtime, "metaKey")),
        isPrimary(jsi::PropNameID::forAscii(runtime, "isPrimary")),
        button(jsi::PropNameID::forAscii(runtime, "button")) {}

  jsi::PropNameID pointerId;
  jsi::PropNameID pressure;
  jsi::PropNameID pointerType;
  jsi::PropNameID clientX;
  jsi::PropNameID clientY;
  jsi::PropNameID x;
  jsi::PropNameID y;
  jsi::PropNameID pageX;
  jsi::PropNameID pageY;
  jsi::PropNameID screenX;
  jsi::PropNameID screenY;
  jsi::PropNameID offsetX;
  jsi::PropNameID offsetY;
  jsi::PropNameID width;
  jsi::PropNameID height;
  jsi::PropNameID tiltX;
  jsi::PropNameID tiltY;
  jsi::PropNameID detail;
  jsi::PropNameID buttons;
  jsi::PropNameID tangentialPressure;
  jsi::PropNameID twist;
  jsi::PropNameID ctrlKey;
  jsi::PropNameID shiftKey;
  jsi::PropNameID altKey;
  jsi::PropNameID metaKey;
  jsi::PropNameID isPrimary;
  jsi::PropNameID button;
};

const PointerEventPropNames& getPointerEventPropNames(jsi::Runtime& runtime) {
  auto data = runtime.getRuntimeData(kPointerEventPropNamesUuid);
  if (!data) {
    data = std::make_shared<PointerEventPropNames>(runtime);
    runtime.setRuntimeData(kPointerEventPropNamesUuid, data);
  }
  return *std::static_pointer_cast<PointerEventPropNames>(data);
}

} // namespace

jsi::Value PointerEvent::asJSIValue(jsi::Runtime& runtime) const {
  const auto& propNames = getPointerEventPropNames(runtime);
  auto object = jsi::Object(runtime);
  object.setProperty(runtime, propNames.pointerId, this->pointerId);
  object.setProperty(runtime, propNames.pressure, this->pressure);
  object.setProperty(runtime, propNames.pointerType, this->pointerType);
  object.setProperty(runtime, propNames.clientX, this->clientPoint.x);
  object.setProperty(runtime, propNames.clientY, this->clientPoint.y);
  // x/y are an alias to clientX/Y
  object.setProperty(runtime, propNames.x, this->clientPoint.x);
  object.setProperty(runtime, propNames.y, this->clientPoint.y);
  // since RN doesn't have a scrollable root, pageX/Y will always equal
  // clientX/Y
  object.setProperty(runtime, propNames.pageX, this->clientPoint.x);
  object.setProperty(runtime, propNames.pageY, this->clientPoint.y);
  object.setProperty(runtime, propNames.screenX, this->screenPoint.x);
  object.setProperty(runtime, propNames.screenY, this->screenPoint.y);
  object.setProperty(runtime, propNames.offsetX, this->offsetPoint.x);
  object.setProperty(runtime, propNames.offsetY, this->offsetPoint.y);
  object.setProperty(runtime, propNames.width, this->width);
  object.setProperty(runtime, propNames.height, this->height);
  object.setProperty(runtime, propNames.tiltX, this->tiltX);
  object.setProperty(runtime, propNames.tiltY, this->tiltY);
  object.setProperty(runtime, propNames.detail, this->detail);
  object.setProperty(runtime, propNames.buttons, this->buttons);
  object.setProperty(
      runtime, propNames.tangentialPressure, this->tangentialPressure);
  object.setProperty(runtime, propNames.twist, this->twist);
  object.setProperty(runtime, propNames.ctrlKey, this->ctrlKey);
  object.setProperty(runtime, propNames.shiftKey, this->shiftKey);
  object.setProperty(runtime, propNames.altKey, this->altKey);
  object.setProperty(runtime, propNames.metaKey, this->metaKey);
  object.setProperty(runtime, propNames.isPrimary, this->isPrimary);
  object.setProperty(runtime, propNames.button, this->button);
  return object;
}

EventPayloadType PointerEvent::getType() const {
  return EventPayloadType::PointerEvent;
}

#if RN_DEBUG_STRING_CONVERTIBLE

std::string getDebugName(const PointerEvent& /*pointerEvent*/) {
  return "PointerEvent";
}

std::vector<DebugStringConvertibleObject> getDebugProps(
    const PointerEvent& pointerEvent,
    DebugStringConvertibleOptions options) {
  return {
      {.name = "pointerId",
       .value = getDebugDescription(pointerEvent.pointerId, options)},
      {.name = "pressure",
       .value = getDebugDescription(pointerEvent.pressure, options)},
      {.name = "pointerType",
       .value = getDebugDescription(pointerEvent.pointerType, options)},
      {.name = "clientPoint",
       .value = getDebugDescription(pointerEvent.clientPoint, options)},
      {.name = "screenPoint",
       .value = getDebugDescription(pointerEvent.screenPoint, options)},
      {.name = "offsetPoint",
       .value = getDebugDescription(pointerEvent.offsetPoint, options)},
      {.name = "width",
       .value = getDebugDescription(pointerEvent.width, options)},
      {.name = "height",
       .value = getDebugDescription(pointerEvent.height, options)},
      {.name = "tiltX",
       .value = getDebugDescription(pointerEvent.tiltX, options)},
      {.name = "tiltY",
       .value = getDebugDescription(pointerEvent.tiltY, options)},
      {.name = "detail",
       .value = getDebugDescription(pointerEvent.detail, options)},
      {.name = "buttons",
       .value = getDebugDescription(pointerEvent.buttons, options)},
      {.name = "tangentialPressure",
       .value = getDebugDescription(pointerEvent.tangentialPressure, options)},
      {.name = "twist",
       .value = getDebugDescription(pointerEvent.twist, options)},
      {.name = "ctrlKey",
       .value = getDebugDescription(pointerEvent.ctrlKey, options)},
      {.name = "shiftKey",
       .value = getDebugDescription(pointerEvent.shiftKey, options)},
      {.name = "altKey",
       .value = getDebugDescription(pointerEvent.altKey, options)},
      {.name = "metaKey",
       .value = getDebugDescription(pointerEvent.metaKey, options)},
      {.name = "isPrimary",
       .value = getDebugDescription(pointerEvent.isPrimary, options)},
      {.name = "button",
       .value = getDebugDescription(pointerEvent.button, options)},
      {.name = "timeStamp",
       .value = getDebugDescription(pointerEvent.timeStamp, options)},
  };
}

#endif

} // namespace facebook::react
