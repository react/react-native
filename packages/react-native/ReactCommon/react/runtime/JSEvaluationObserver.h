/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <cstddef>
#include <cstdint>
#include <string>

#ifndef RN_EXPORT
#define RN_EXPORT __attribute__((visibility("default")))
#endif

namespace facebook::react {

/// How React Native came to evaluate a piece of JavaScript.
enum class JSEvaluationKind {
  /// The main bundle a host loads.
  Bundle,
  /// A segment registered from a file.
  Segment,
  /// Source evaluated through `globalEvalWithSourceUrl`: lazy segments
  /// fetched from a dev server, and Fast Refresh updates.
  DevServerEval,
  /// A Static Hermes unit compiled into the app binary. It has no source
  /// buffer.
  SHUnit,
};

/// Called on the JS thread immediately before React Native evaluates a piece
/// of JavaScript, with the exact bytes it is about to evaluate (`data` is null
/// and `size` is 0 for `SHUnit`) and where they came from: the URL a host
/// loaded, a segment's file path, or the URL passed to
/// `globalEvalWithSourceUrl`. Development tooling uses it to tell which
/// JavaScript a process ran. It must not call into the runtime. An exception
/// it throws is ignored, so an observer cannot stop JavaScript from loading.
using JSEvaluationObserver =
    void (*)(JSEvaluationKind kind, const uint8_t *data, size_t size, const std::string &sourceURL);

/// Starts calling `observer` before each evaluation, in every `ReactInstance`
/// in the process. Returns how many evaluations React Native had
/// already made in the process, so an observer added after JavaScript ran can
/// tell it missed some. Adding an observer twice has no effect.
RN_EXPORT uint64_t addJSEvaluationObserver(JSEvaluationObserver observer);

/// Stops calling `observer` for evaluations reported after this returns. An
/// evaluation another thread is already reporting may still call it, so an
/// observer must not depend on state its owner frees right after removing it.
RN_EXPORT void removeJSEvaluationObserver(JSEvaluationObserver observer);

RN_EXPORT void
notifyJSEvaluation(JSEvaluationKind kind, const uint8_t *data, size_t size, const std::string &sourceURL);

} // namespace facebook::react
