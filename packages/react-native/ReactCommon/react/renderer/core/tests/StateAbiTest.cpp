/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/renderer/core/ConcreteState.h>
#include <react/renderer/core/State.h>

#include <type_traits>

// Libraries befriend `ConcreteState<Data>` to keep their state serializers
// private, and take pointers to the serialization members, whose types name
// the declaring class.

namespace {

class FriendOnlyStateData {
 private:
  friend class facebook::react::ConcreteState<FriendOnlyStateData>;

#ifdef RN_SERIALIZABLE_STATE
  FriendOnlyStateData(
      const FriendOnlyStateData& /*previousState*/,
      folly::dynamic /*data*/) {}

  folly::dynamic getDynamic() const {
    return folly::dynamic::object();
  }
#endif
};

} // namespace

// Taking member addresses does not instantiate their bodies; this does, so
// the members that call the private serializer are checked.
template class facebook::react::ConcreteState<FriendOnlyStateData>;

#ifdef RN_SERIALIZABLE_STATE

namespace {

using facebook::react::ConcreteState;
using facebook::react::EventQueue;
using facebook::react::MapBuffer;
using facebook::react::State;

using FriendOnlyState = ConcreteState<FriendOnlyStateData>;

// Deduces the class that declares the `updateState(folly::dynamic&&, ...)`
// overload, which a plain `decltype(&T::updateState)` cannot name.
template <typename DeclaringClass>
DeclaringClass declaringClassOfDynamicUpdate(
    void (DeclaringClass::*)(folly::dynamic&&, EventQueue::UpdateMode) const);

static_assert(
    std::is_same_v<
        decltype(&State::getDynamic),
        folly::dynamic (State::*)() const>,
    "State::getDynamic must stay declared in State.");
static_assert(
    std::
        is_same_v<decltype(&State::getMapBuffer), MapBuffer (State::*)() const>,
    "State::getMapBuffer must stay declared in State.");
static_assert(
    std::is_same_v<
        decltype(&State::getJNIReference),
        facebook::jni::local_ref<jobject> (State::*)() const>,
    "State::getJNIReference must stay declared in State.");
static_assert(
    std::is_same_v<
        decltype(&State::updateState),
        void (State::*)(folly::dynamic&&, EventQueue::UpdateMode) const>,
    "State::updateState(folly::dynamic&&, UpdateMode) must stay declared in State.");

static_assert(
    std::is_same_v<
        decltype(&FriendOnlyState::getDynamic),
        folly::dynamic (FriendOnlyState::*)() const>,
    "ConcreteState::getDynamic must stay declared in ConcreteState.");
static_assert(
    std::is_same_v<
        decltype(&FriendOnlyState::getMapBuffer),
        MapBuffer (FriendOnlyState::*)() const>,
    "ConcreteState::getMapBuffer must stay declared in ConcreteState.");
static_assert(
    std::is_same_v<
        decltype(&FriendOnlyState::getJNIReference),
        facebook::jni::local_ref<jobject> (FriendOnlyState::*)() const>,
    "ConcreteState::getJNIReference must stay declared in ConcreteState.");
static_assert(
    std::is_same_v<
        decltype(declaringClassOfDynamicUpdate(&FriendOnlyState::updateState)),
        FriendOnlyState>,
    "ConcreteState::updateState(folly::dynamic&&, UpdateMode) must stay declared in ConcreteState.");

static_assert(
    requires(const State& state) { state.updateState(folly::dynamic{}); },
    "State::updateState(folly::dynamic&&) must stay callable without an UpdateMode.");
static_assert(
    requires(const FriendOnlyState& state) {
      state.updateState(folly::dynamic{});
    },
    "ConcreteState::updateState(folly::dynamic&&) must stay callable without an UpdateMode.");

} // namespace

#endif
