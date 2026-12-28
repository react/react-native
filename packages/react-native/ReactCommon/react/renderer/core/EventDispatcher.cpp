/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "EventDispatcher.h"

#include <react/renderer/core/StateUpdate.h>

#include "EventQueue.h"
#include "RawEvent.h"

namespace facebook::react {

EventDispatcher::EventDispatcher(
    const EventQueueProcessor& eventProcessor,
    std::unique_ptr<EventBeat> eventBeat,
    StatePipe statePipe,
    std::weak_ptr<EventLogger> eventLogger,
    NativeEventPreprocessor preprocessNativeEvent)
    : eventQueue_(EventQueue(eventProcessor, std::move(eventBeat))),
      statePipe_(std::move(statePipe)),
      eventLogger_(std::move(eventLogger)),
      preprocessNativeEvent_(std::move(preprocessNativeEvent)) {}

bool EventDispatcher::preprocessAndDispatchNativeEvent(
    RawEvent& rawEvent) const {
  auto [events, originalEventPolicy] = preprocessNativeEvent_(rawEvent);
  for (const auto& event : events) {
    eventListeners_.willDispatchEvent(event);
  }
  if (originalEventPolicy == OriginalEventPolicy::JSOnly) {
    return false;
  }
  return eventListeners_.willDispatchEvent(rawEvent) &&
      originalEventPolicy == OriginalEventPolicy::NativeCanConsume;
}

void EventDispatcher::dispatchEvent(RawEvent&& rawEvent) const {
  // Allows the event listener to interrupt default event dispatch
  if (preprocessNativeEvent_ ? preprocessAndDispatchNativeEvent(rawEvent)
                             : eventListeners_.willDispatchEvent(rawEvent)) {
    return;
  }

  auto eventLogger = eventLogger_.lock();
  if (eventLogger != nullptr) {
    rawEvent.loggingTag = eventLogger->onEventStart(
        rawEvent.type, rawEvent.eventTarget, rawEvent.eventStartTimeStamp);
  }
  eventQueue_.enqueueEvent(std::move(rawEvent));
}

void EventDispatcher::experimental_flushSync(Tag tag) const {
  eventQueue_.experimental_flushSync(tag);
}

void EventDispatcher::dispatchStateUpdate(
    StateUpdate&& stateUpdate,
    EventQueue::UpdateMode updateMode) const {
  eventQueue_.enqueueStateUpdate(std::move(stateUpdate), updateMode);
}

void EventDispatcher::dispatchUniqueEvent(RawEvent&& rawEvent) const {
  // Allows the event listener to interrupt default event dispatch
  if (!preprocessNativeEvent_) {
    if (!eventListeners_.willDispatchEvent(rawEvent)) {
      eventQueue_.enqueueUniqueEvent(std::move(rawEvent));
    }
    return;
  }

  rawEvent.isUnique = true;
  if (!preprocessAndDispatchNativeEvent(rawEvent)) {
    eventQueue_.enqueueEvent(std::move(rawEvent));
  }
}

void EventDispatcher::addListener(
    std::shared_ptr<const EventListener> listener) const {
  eventListeners_.addListener(std::move(listener));
}

/*
 * Removes provided event listener to the event dispatcher.
 */
void EventDispatcher::removeListener(
    const std::shared_ptr<const EventListener>& listener) const {
  eventListeners_.removeListener(listener);
}

} // namespace facebook::react
