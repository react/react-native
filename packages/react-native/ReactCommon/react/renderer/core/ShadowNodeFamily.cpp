/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ShadowNodeFamily.h"
#include "ShadowNode.h"

#include <react/debug/react_native_assert.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/renderer/core/ComponentDescriptor.h>
#include <react/renderer/core/State.h>

#include <algorithm>
#include <utility>

namespace facebook::react {

using AncestorList = ShadowNode::AncestorList;

ShadowNodeFamily::ShadowNodeFamily(
    const ShadowNodeFamilyFragment& fragment,
    SharedEventEmitter eventEmitter,
    EventDispatcher::Weak eventDispatcher,
    const ComponentDescriptor& componentDescriptor)
    : eventDispatcher_(std::move(eventDispatcher)),
      tag_(fragment.tag),
      surfaceId_(fragment.surfaceId),
      instanceHandle_(fragment.instanceHandle),
      eventEmitter_(std::move(eventEmitter)),
      componentDescriptor_(componentDescriptor),
      componentHandle_(componentDescriptor.getComponentHandle()),
      componentName_(componentDescriptor.getComponentName()) {}

void ShadowNodeFamily::setParent(const ShadowNodeFamily::Shared& parent) {
  react_native_assert(parent_.lock() == nullptr || parent_.lock() == parent);
  if (hasParent_) {
    return;
  }

  parent_ = parent;
  hasParent_ = true;
}

ComponentHandle ShadowNodeFamily::getComponentHandle() const {
  return componentHandle_;
}

SurfaceId ShadowNodeFamily::getSurfaceId() const {
  return surfaceId_;
}

SharedEventEmitter ShadowNodeFamily::getEventEmitter() const {
  return eventEmitter_;
}

ComponentName ShadowNodeFamily::getComponentName() const {
  return componentName_;
}

void ShadowNodeFamily::setMounted() {
  hasBeenMounted_ = true;
}

bool ShadowNodeFamily::hasBeenMounted() const {
  return hasBeenMounted_;
}

const ComponentDescriptor& ShadowNodeFamily::getComponentDescriptor() const {
  return componentDescriptor_;
}

void ShadowNodeFamily::onFamilyDestroyed(
    std::function<void(const ShadowNodeFamily& family)> callback) {
  onFamilyDestroyedCallback_ = std::move(callback);
}

void ShadowNodeFamily::onUnmountedFamilyDestroyed(
    std::function<void(const ShadowNodeFamily& family)> callback) {
  onFamilyDestroyed(
      [callback = std::move(callback)](const ShadowNodeFamily& family) {
        if (!family.hasBeenMounted()) {
          callback(family);
        }
      });
}

Tag ShadowNodeFamily::getTag() const {
  return tag_;
}

jsi::Value ShadowNodeFamily::getInstanceHandle(jsi::Runtime& runtime) const {
  if (instanceHandle_ == nullptr) {
    return jsi::Value::null();
  }

  return instanceHandle_->getInstanceHandle(runtime);
}

InstanceHandle::Shared ShadowNodeFamily::getInstanceHandle() const {
  return instanceHandle_;
}

void ShadowNodeFamily::setInstanceHandle(
    InstanceHandle::Shared& instanceHandle) {
  instanceHandle_ = instanceHandle;
}

ShadowNodeFamily::~ShadowNodeFamily() {
  if (onFamilyDestroyedCallback_ != nullptr) {
    onFamilyDestroyedCallback_(*this);
  }
}

/*
 * Returns the index of the child that belongs to `family`, or -1. Starts at
 * `hint` and moves away from it in both directions, because siblings that were
 * added or removed usually shift a child only by a few positions.
 */
static int findChildIndex(
    const std::vector<std::shared_ptr<const ShadowNode>>& children,
    const ShadowNodeFamily& family,
    int hint) {
  const auto size = static_cast<int>(children.size());
  auto before = std::min(hint, size - 1);
  auto after = before + 1;
  while (before >= 0 || after < size) {
    if (before >= 0) {
      if (&children[before]->getFamily() == &family) {
        return before;
      }
      before--;
    }
    if (after < size) {
      if (&children[after]->getFamily() == &family) {
        return after;
      }
      after++;
    }
  }
  return -1;
}

AncestorList ShadowNodeFamily::getAncestors(
    const ShadowNode& ancestorShadowNode) const {
  auto families = std::vector<const ShadowNodeFamily*>{};
  auto ancestorFamily = ancestorShadowNode.family_.get();

  auto family = this;
  while ((family != nullptr) && family != ancestorFamily) {
    families.push_back(family);
    family = family->parent_.lock().get();
  }

  if (family != ancestorFamily) {
    return {};
  }

  auto ancestors = AncestorList{};
  ancestors.reserve(families.size());
  auto parentNode = &ancestorShadowNode;
  for (auto it = families.rbegin(); it != families.rend(); it++) {
    auto childFamily = *it;
    auto childIndex = findChildIndex(
        *parentNode->children_,
        *childFamily,
        childFamily->childIndexHint_.load(std::memory_order_relaxed));

    if (childIndex == -1) {
      ancestors.clear();
      return ancestors;
    }

    childFamily->childIndexHint_.store(childIndex, std::memory_order_relaxed);
    ancestors.emplace_back(*parentNode, childIndex);
    parentNode = (*parentNode->children_)[childIndex].get();
  }

  return ancestors;
}

State::Shared ShadowNodeFamily::getMostRecentState() const {
  std::unique_lock lock(mutex_);
  return mostRecentState_;
}

void ShadowNodeFamily::setMostRecentState(const State::Shared& state) {
  std::unique_lock lock(mutex_);

  /*
   * Checking and setting `isObsolete_` prevents old states to be recommitted
   * on top of fresher states. It's okay to commit a tree with "older" Shadow
   * Nodes (the evolution of nodes is not linear), however, we never back out
   * states (they progress linearly).
   */
  if (state && (state->isObsolete_ || state == mostRecentState_)) {
    return;
  }

  if (mostRecentState_) {
    mostRecentState_->isObsolete_ = true;
  }

  mostRecentState_ = state;
}

void ShadowNodeFamily::dispatchRawState(
    StateUpdate&& stateUpdate,
    EventQueue::UpdateMode updateMode) {
  auto eventDispatcher = eventDispatcher_.lock();
  if (!eventDispatcher) {
    return;
  }

  eventDispatcher->dispatchStateUpdate(std::move(stateUpdate), updateMode);
}

} // namespace facebook::react
