/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "JSEvaluationObserver.h"

#include <atomic>

namespace facebook::react {

namespace {

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::atomic<JSEvaluationObserver> observer{nullptr};
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::atomic<uint64_t> unobservedEvaluations{0};

} // namespace

uint64_t setJSEvaluationObserver(JSEvaluationObserver newObserver) {
  observer.store(newObserver);
  return unobservedEvaluations.load();
}

void notifyJSEvaluation(
    JSEvaluationKind kind,
    const uint8_t* data,
    size_t size,
    const std::string& sourceURL) {
  if (auto current = observer.load()) {
    current(kind, data, size, sourceURL);
  } else {
    unobservedEvaluations.fetch_add(1);
  }
}

} // namespace facebook::react
