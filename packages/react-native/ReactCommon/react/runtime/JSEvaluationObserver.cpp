/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "JSEvaluationObserver.h"

#include <algorithm>
#include <mutex>
#include <vector>

namespace facebook::react {

namespace {

struct JSEvaluationObservers {
  std::mutex mutex;
  std::vector<JSEvaluationObserver> observers;
  uint64_t evaluations{0};
};

// Constructed on first use, so an observer added from a static initializer in
// another library finds it ready.
JSEvaluationObservers& jsEvaluationObservers() {
  static auto* observers = new JSEvaluationObservers();
  return *observers;
}

} // namespace

uint64_t addJSEvaluationObserver(JSEvaluationObserver observer) {
  auto& state = jsEvaluationObservers();
  const std::lock_guard lock(state.mutex);
  if (observer != nullptr &&
      std::find(state.observers.begin(), state.observers.end(), observer) ==
          state.observers.end()) {
    state.observers.push_back(observer);
  }
  return state.evaluations;
}

void removeJSEvaluationObserver(JSEvaluationObserver observer) {
  auto& state = jsEvaluationObservers();
  const std::lock_guard lock(state.mutex);
  std::erase(state.observers, observer);
}

void notifyJSEvaluation(
    JSEvaluationKind kind,
    const uint8_t* data,
    size_t size,
    const std::string& sourceURL) {
  std::vector<JSEvaluationObserver> observers;
  {
    auto& state = jsEvaluationObservers();
    const std::lock_guard lock(state.mutex);
    ++state.evaluations;
    observers = state.observers;
  }
  for (auto observer : observers) {
    try {
      observer(kind, data, size, sourceURL);
    } catch (...) {
      // An observer must not stop JavaScript from loading.
    }
  }
}

} // namespace facebook::react
