/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#ifdef WITH_PERFETTO

#include "ReactPerfettoTraceRecorder.h"

#include <perfetto.h>
#include <fstream>
#include <utility>
#include <vector>

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#include "HermesPerfettoDataSource.h"
#include "ReactPerfetto.h"

namespace facebook::react {

namespace {

// Matches the platforms on which initializePerfetto() sets up the in-process
// backend that this recorder's sessions run on.
#if defined(__APPLE__) && TARGET_OS_IPHONE
constexpr bool kIsRecordingSupported = true;
#else
constexpr bool kIsRecordingSupported = false;
#endif

constexpr uint32_t kTraceBufferSizeKb = 64 * 1024;

// A ring buffer drops its oldest packets once it is full, so incremental state
// such as interned strings is re-emitted periodically for the rest of the
// trace to stay decodable.
constexpr uint32_t kIncrementalStateClearPeriodMs = 500;

perfetto::TraceConfig createTraceConfig() {
  perfetto::TraceConfig config;

  auto* buffer = config.add_buffers();
  buffer->set_size_kb(kTraceBufferSizeKb);
  buffer->set_fill_policy(perfetto::TraceConfig::BufferConfig::RING_BUFFER);
  config.mutable_incremental_state_config()->set_clear_period_ms(
      kIncrementalStateClearPeriodMs);

  config.add_data_sources()->mutable_config()->set_name("track_event");
  config.add_data_sources()->mutable_config()->set_name(
      HermesPerfettoDataSource::kName);

  return config;
}

bool writeTraceToFile(
    const std::vector<char>& trace,
    const std::string& filePath) {
  std::ofstream output(
      filePath, std::ios::out | std::ios::binary | std::ios::trunc);
  output.write(trace.data(), static_cast<std::streamsize>(trace.size()));
  output.close();
  return output.good();
}

} // namespace

ReactPerfettoTraceRecorder& ReactPerfettoTraceRecorder::getInstance() {
  static auto* instance = new ReactPerfettoTraceRecorder();
  return *instance;
}

ReactPerfettoTraceRecorder::ReactPerfettoTraceRecorder() = default;

ReactPerfettoTraceRecorder::~ReactPerfettoTraceRecorder() = default;

bool ReactPerfettoTraceRecorder::isRecording() const {
  return isRecording_.load();
}

bool ReactPerfettoTraceRecorder::startRecording() {
  if (!kIsRecordingSupported) {
    return false;
  }

  std::lock_guard lock(mutex_);
  if (session_ != nullptr) {
    return false;
  }

  initializePerfetto();
  auto session = perfetto::Tracing::NewTrace(perfetto::kInProcessBackend);
  session->Setup(createTraceConfig());
  session->StartBlocking();
  session_ = std::move(session);
  isRecording_ = true;
  return true;
}

bool ReactPerfettoTraceRecorder::stopRecording(const std::string& filePath) {
  std::lock_guard lock(mutex_);
  if (session_ == nullptr) {
    return false;
  }

  auto session = std::move(session_);
  isRecording_ = false;
  // The Hermes data source writes the JavaScript samples when it is flushed.
  session->FlushBlocking();
  session->StopBlocking();
  const std::vector<char> trace = session->ReadTraceBlocking();

  return writeTraceToFile(trace, filePath);
}

} // namespace facebook::react

#endif // WITH_PERFETTO
