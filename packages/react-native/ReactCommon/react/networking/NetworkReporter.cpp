/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "NetworkReporter.h"

#ifdef REACT_NATIVE_DEBUGGER_ENABLED
#include <jsinspector-modern/network/CdpNetwork.h>
#include <jsinspector-modern/network/NetworkHandler.h>
#include <jsinspector-modern/tracing/PerformanceTracer.h>
#endif
#include <jsinspector-modern/network/HttpUtils.h>
#include <react/performance/timeline/PerformanceEntryReporter.h>

#include <algorithm>

namespace facebook::react {

namespace {

const Headers& emptyHeaders() {
  static const Headers kEmptyHeaders;
  return kEmptyHeaders;
}

} // namespace

NetworkReporter& NetworkReporter::getInstance() {
  static NetworkReporter instance;
  return instance;
}

bool NetworkReporter::isDebuggingEnabled() const {
#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  return jsinspector_modern::NetworkHandler::getInstance().isEnabled();
#else
  return false;
#endif
}

void NetworkReporter::reportRequestStart(
    const std::string& requestId,
    const RequestInfo& requestInfo,
    int encodedDataLength,
    const std::optional<ResponseInfo>& redirectResponse) {
  auto now = HighResTimeStamp::now();

  {
    std::lock_guard<std::mutex> lock(perfTimingsMutex_);
    perfTimingsBuffer_.emplace(
        requestId,
        ResourceTimingData{
            .url = requestInfo.url,
            .fetchStart = now,
            .requestStart = now,
        });
  }

#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  const auto& headers =
      requestInfo.headers ? *requestInfo.headers : emptyHeaders();

  jsinspector_modern::NetworkHandler::getInstance().onRequestWillBeSent(
      requestId,
      {
          .url = requestInfo.url,
          .method = requestInfo.httpMethod,
          .headers = headers,
          .postData = requestInfo.httpBody,
      },
      redirectResponse.has_value()
          ? std::optional<jsinspector_modern::cdp::network::Response>(
                jsinspector_modern::cdp::network::Response::fromInputParams(
                    redirectResponse->url,
                    redirectResponse->statusCode,
                    redirectResponse->headers ? *redirectResponse->headers
                                              : emptyHeaders(),
                    encodedDataLength))
          : std::nullopt);

  auto& performanceTracer =
      jsinspector_modern::tracing::PerformanceTracer::getInstance();
  performanceTracer.reportResourceSendRequest(
      requestId, now, requestInfo.url, requestInfo.httpMethod, headers);
#endif
}

void NetworkReporter::reportServedFromCache(
    const std::string& requestId) const {
#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  // Debugger enabled: CDP event handling
  jsinspector_modern::NetworkHandler::getInstance().onRequestServedFromCache(
      requestId);
#endif
}

void NetworkReporter::reportConnectionTiming(
    const std::string& requestId,
    const std::optional<Headers>& headers) {
  auto now = HighResTimeStamp::now();

  {
    std::lock_guard<std::mutex> lock(perfTimingsMutex_);
    auto it = perfTimingsBuffer_.find(requestId);
    if (it != perfTimingsBuffer_.end()) {
      it->second.connectStart = now;
    }
  }

#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  jsinspector_modern::NetworkHandler::getInstance()
      .onRequestWillBeSentExtraInfo(
          requestId, headers ? *headers : emptyHeaders());
#endif
}

void NetworkReporter::reportResponseStart(
    const std::string& requestId,
    const ResponseInfo& responseInfo,
    int encodedDataLength) {
  auto now = HighResTimeStamp::now();
  const auto& headers =
      responseInfo.headers ? *responseInfo.headers : emptyHeaders();

#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  std::optional<HighResTimeStamp> requestStart;
  std::optional<HighResTimeStamp> connectStart;
#endif
  {
    std::lock_guard<std::mutex> lock(perfTimingsMutex_);
    auto it = perfTimingsBuffer_.find(requestId);
    if (it != perfTimingsBuffer_.end()) {
      auto contentType = jsinspector_modern::mimeTypeFromHeaders(headers);
      it->second.connectEnd = now;
      it->second.responseStart = now;
      it->second.responseStatus = responseInfo.statusCode;
      it->second.contentType = std::move(contentType);
      it->second.encodedBodySize = encodedDataLength;
      it->second.decodedBodySize = encodedDataLength;
#ifdef REACT_NATIVE_DEBUGGER_ENABLED
      requestStart = it->second.requestStart;
      connectStart = it->second.connectStart;
#endif
    }
  }

#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  jsinspector_modern::NetworkHandler::getInstance().onResponseReceived(
      requestId,
      jsinspector_modern::cdp::network::Response::fromInputParams(
          responseInfo.url,
          responseInfo.statusCode,
          headers,
          encodedDataLength,
          responseInfo.fromDiskCache));

  auto& performanceTracer =
      jsinspector_modern::tracing::PerformanceTracer::getInstance();
  if (performanceTracer.isTracing()) {
    folly::dynamic timingData = folly::dynamic::object();
    if (requestStart.has_value()) {
      // TODO(T238364329): All relative values in timingData should be based on
      // fetchStart, once implemented.
      auto effectiveConnectStart = connectStart.value_or(*requestStart);
      auto connectOffset =
          (effectiveConnectStart - *requestStart).toDOMHighResTimeStamp();
      timingData["requestTime"] = requestStart->toDOMHighResTimeStamp() / 1000;
      timingData["sendStart"] = 0;
      timingData["sendEnd"] = connectOffset;
      timingData["receiveHeadersStart"] = connectOffset;
      timingData["receiveHeadersEnd"] =
          (now - *requestStart).toDOMHighResTimeStamp();
    }

    performanceTracer.reportResourceReceiveResponse(
        requestId,
        now,
        responseInfo.statusCode,
        headers,
        encodedDataLength,
        std::move(timingData));
  }
#endif
}

void NetworkReporter::reportDataReceived(
    const std::string& requestId,
    int dataLength,
    const std::optional<int>& encodedDataLength) {
#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  auto now = HighResTimeStamp::now();

  jsinspector_modern::NetworkHandler::getInstance().onDataReceived(
      requestId, dataLength, encodedDataLength.value_or(dataLength));

  jsinspector_modern::tracing::PerformanceTracer::getInstance()
      .reportResourceReceivedData(
          requestId, now, encodedDataLength.value_or(dataLength));
#endif
}

void NetworkReporter::reportResponseEnd(
    const std::string& requestId,
    int encodedDataLength) {
  auto now = HighResTimeStamp::now();
  [[maybe_unused]] int decodedBodyLength = 0;

  std::optional<ResourceTimingData> eventData;
  {
    std::lock_guard<std::mutex> lock(perfTimingsMutex_);
    auto it = perfTimingsBuffer_.find(requestId);
    if (it != perfTimingsBuffer_.end()) {
      eventData = std::move(it->second);
      perfTimingsBuffer_.erase(it);
    }
  }

  if (eventData.has_value()) {
    PerformanceEntryReporter::getInstance()->reportResourceTiming(
        eventData->url,
        eventData->fetchStart,
        eventData->requestStart,
        eventData->connectStart.value_or(now),
        eventData->connectEnd.value_or(now),
        eventData->responseStart.value_or(now),
        now,
        eventData->responseStatus,
        eventData->contentType,
        eventData->encodedBodySize,
        eventData->decodedBodySize);
    if (eventData->contentType.starts_with("image/")) {
      decodedBodyLength = std::max(0, eventData->decodedBodySize);
    }
  }

#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  jsinspector_modern::NetworkHandler::getInstance().onLoadingFinished(
      requestId, encodedDataLength);

  jsinspector_modern::tracing::PerformanceTracer::getInstance()
      .reportResourceFinish(
          requestId, now, encodedDataLength, decodedBodyLength);
#endif
}

void NetworkReporter::reportRequestFailed(
    const std::string& requestId,
    bool cancelled) {
  {
    std::lock_guard<std::mutex> lock(perfTimingsMutex_);
    perfTimingsBuffer_.erase(requestId);
  }

#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  jsinspector_modern::NetworkHandler::getInstance().onLoadingFailed(
      requestId, cancelled);
#endif
}

void NetworkReporter::reportWebSocketCreated(
    const std::string& requestId,
    const std::string& url) const {
#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  // Debugger enabled: CDP event handling
  jsinspector_modern::NetworkHandler::getInstance().onWebSocketCreated(
      requestId, url);
#endif
}

void NetworkReporter::reportWebSocketWillSendHandshakeRequest(
    const std::string& requestId,
    const Headers& headers) const {
#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  // Debugger enabled: CDP event handling
  jsinspector_modern::NetworkHandler::getInstance()
      .onWebSocketWillSendHandshakeRequest(requestId, headers);
#endif
}

void NetworkReporter::reportWebSocketHandshakeResponseReceived(
    const std::string& requestId,
    uint16_t statusCode,
    const Headers& headers) const {
#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  // Debugger enabled: CDP event handling
  jsinspector_modern::NetworkHandler::getInstance()
      .onWebSocketHandshakeResponseReceived(requestId, statusCode, headers);
#endif
}

void NetworkReporter::reportWebSocketMessageSent(
    const std::string& requestId,
    const std::string& payloadData,
    bool isBinary) const {
#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  // Debugger enabled: CDP event handling
  jsinspector_modern::NetworkHandler::getInstance().onWebSocketFrameSent(
      requestId, payloadData, isBinary);
#endif
}

void NetworkReporter::reportWebSocketMessageReceived(
    const std::string& requestId,
    const std::string& payloadData,
    bool isBinary) const {
#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  // Debugger enabled: CDP event handling
  jsinspector_modern::NetworkHandler::getInstance().onWebSocketFrameReceived(
      requestId, payloadData, isBinary);
#endif
}

void NetworkReporter::reportWebSocketClosed(
    const std::string& requestId) const {
#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  // Debugger enabled: CDP event handling
  jsinspector_modern::NetworkHandler::getInstance().onWebSocketClosed(
      requestId);
#endif
}

void NetworkReporter::storeResponseBody(
    const std::string& requestId,
    std::string_view body,
    bool base64Encoded) {
#ifdef REACT_NATIVE_DEBUGGER_ENABLED
  // Debugger enabled: Store fetched response body for later CDP retrieval
  jsinspector_modern::NetworkHandler::getInstance().storeResponseBody(
      requestId, body, base64Encoded);
#endif
}

} // namespace facebook::react
