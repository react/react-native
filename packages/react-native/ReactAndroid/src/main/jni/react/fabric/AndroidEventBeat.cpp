/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <jsi/jsi.h>
#include <react/debug/react_native_assert.h>
#include <react/renderer/core/EventBeat.h>
#include <react/renderer/uimanager/primitives.h>

#include "AndroidEventBeat.h"
#include "JFabricUIManager.h"

namespace facebook::react {

AndroidEventBeat::AndroidEventBeat(
    std::shared_ptr<OwnerBox> ownerBox,
    EventBeatManager* eventBeatManager,
    RuntimeScheduler& runtimeScheduler,
    jni::global_ref<jobject> javaUIManager)
    : EventBeat(std::move(ownerBox), runtimeScheduler),
      eventBeatManager_(eventBeatManager),
      javaUIManager_(std::move(javaUIManager)) {
  eventBeatManager->addObserver(*this);
}

AndroidEventBeat::~AndroidEventBeat() {
  eventBeatManager_->removeObserver(*this);
}

void AndroidEventBeat::tick() const {
  induce();
}

void AndroidEventBeat::request() const {
  react_native_assert(
      beatCallback_ &&
      "Unexpected state: EventBeat::setBeatCallback was not called before EventBeat::request.");
  if (!isEventBeatRequested_.exchange(true)) {
    // Notifies java side that an event will be dispatched (e.g. LayoutEvent)
    static auto onRequestEventBeat =
        JFabricUIManager::javaClassStatic()->getMethod<void()>(
            "onRequestEventBeat");
    onRequestEventBeat(javaUIManager_);
  }
}

} // namespace facebook::react
