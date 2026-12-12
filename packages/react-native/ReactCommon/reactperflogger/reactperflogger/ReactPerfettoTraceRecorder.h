/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#ifdef WITH_PERFETTO

#include <atomic>
#include <memory>
#include <mutex>
#include <string>

namespace perfetto {
class TracingSession;
} // namespace perfetto

namespace facebook::react {

/**
 * Records a Perfetto trace inside the app process, for platforms that have no
 * system tracing service to record one. The trace holds React Native's track
 * events and, when the app runs Hermes, samples of the JavaScript stack.
 *
 * Recording is supported on iOS, tvOS, visionOS and Mac Catalyst. Elsewhere,
 * record traces through the system tracing service.
 */
class ReactPerfettoTraceRecorder {
 public:
  static ReactPerfettoTraceRecorder &getInstance();

  ReactPerfettoTraceRecorder(const ReactPerfettoTraceRecorder &) = delete;
  ReactPerfettoTraceRecorder &operator=(const ReactPerfettoTraceRecorder &) = delete;

  bool isRecording() const;

  /**
   * Starts recording. Returns false when a recording is already in progress or
   * the platform does not support recording.
   */
  bool startRecording();

  /**
   * Stops recording and writes the trace to `filePath` in Perfetto's protobuf
   * format, which the Perfetto UI (https://ui.perfetto.dev) opens. Blocks
   * until the file is written. Returns false when nothing was recording or the
   * file could not be written.
   */
  bool stopRecording(const std::string &filePath);

 private:
  ReactPerfettoTraceRecorder();
  ~ReactPerfettoTraceRecorder();

  std::mutex mutex_;
  std::unique_ptr<perfetto::TracingSession> session_;
  std::atomic<bool> isRecording_{false};
};

} // namespace facebook::react

#endif // WITH_PERFETTO
