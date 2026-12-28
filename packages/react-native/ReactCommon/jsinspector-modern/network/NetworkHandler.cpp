/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "NetworkHandler.h"

#include <jsinspector-modern/cdp/CdpJson.h>

#include <glog/logging.h>
#include <algorithm>
#include <chrono>

namespace facebook::react::jsinspector_modern {

namespace {

/**
 * WebSocket frame opcodes for data messages (RFC 6455).
 */
constexpr int kWebSocketOpcodeText = 1;
constexpr int kWebSocketOpcodeBinary = 2;

constexpr size_t kMaxRequestInitiatorsByUrl = 1000;

/**
 * Get the current Unix timestamp in seconds (µs precision, CDP format).
 */
double getCurrentUnixTimestampSeconds() {
  auto now = std::chrono::system_clock::now().time_since_epoch();
  auto seconds = std::chrono::duration_cast<std::chrono::seconds>(now).count();
  auto micros =
      std::chrono::duration_cast<std::chrono::microseconds>(now).count() %
      1000000;

  return static_cast<double>(seconds) +
      (static_cast<double>(micros) / 1000000.0);
}

} // namespace

NetworkHandler& NetworkHandler::getInstance() {
  static NetworkHandler instance;
  return instance;
}

size_t NetworkHandler::enableAgent(FrontendChannel frontendChannel) {
  std::lock_guard<std::mutex> lock(agentsMutex_);
  size_t id = nextAgentId_++;
  agents_.push_back({id, std::move(frontendChannel)});
  enabled_.store(true, std::memory_order_release);
  return id;
}

void NetworkHandler::disableAgent(size_t agentId) {
  std::lock_guard<std::mutex> lock(agentsMutex_);
  agents_.remove_if(
      [agentId](const AgentRecord& r) { return r.id == agentId; });
  if (agents_.empty()) {
    enabled_.store(false, std::memory_order_release);

    {
      std::lock_guard<std::mutex> metadataLock(requestMetadataMutex_);
      resourceTypeMap_.clear();
      requestInitiatorById_.clear();
      requestInitiatorsByUrl_.clear();
    }
    {
      std::lock_guard<std::mutex> bodyLock(requestBodyMutex_);
      responseBodyBuffer_.clear();
    }
  }
}

void NetworkHandler::sendToAllAgents(std::string_view message) {
  std::lock_guard<std::mutex> lock(agentsMutex_);
  for (auto& agent : agents_) {
    agent.channel(message);
  }
}

void NetworkHandler::onRequestWillBeSent(
    const std::string& requestId,
    const cdp::network::Request& request,
    const std::optional<cdp::network::Response>& redirectResponse) {
  if (!isEnabledNoSync()) {
    return;
  }

  double timestamp = getCurrentUnixTimestampSeconds();
  std::optional<folly::dynamic> initiator;
  initiator = consumeStoredRequestInitiator(requestId);
  if (!initiator.has_value()) {
    initiator = consumeStoredRequestInitiatorForUrl(request.url);
  }
  auto params = cdp::network::RequestWillBeSentParams{
      .requestId = requestId,
      .loaderId = "",
      .documentURL = "mobile",
      .request = request,
      // NOTE: Both timestamp and wallTime use the same unit, however wallTime
      // is relative to an "arbitrary epoch". In our implementation, use the
      // Unix epoch for both.
      .timestamp = timestamp,
      .wallTime = timestamp,
      .initiator = initiator.has_value()
          ? std::move(initiator.value())
          : folly::dynamic::object("type", "script"),
      .redirectHasExtraInfo = redirectResponse.has_value(),
      .redirectResponse = redirectResponse,
  };

  sendToAllAgents(
      cdp::jsonNotification("Network.requestWillBeSent", params.toDynamic()));
}

void NetworkHandler::onRequestServedFromCache(const std::string& requestId) {
  if (!isEnabledNoSync()) {
    return;
  }

  auto params = cdp::network::RequestServedFromCacheParams{
      .requestId = requestId,
  };

  sendToAllAgents(
      cdp::jsonNotification(
          "Network.requestServedFromCache", params.toDynamic()));
}

void NetworkHandler::onRequestWillBeSentExtraInfo(
    const std::string& requestId,
    const Headers& headers) {
  if (!isEnabledNoSync()) {
    return;
  }

  auto params = cdp::network::RequestWillBeSentExtraInfoParams{
      .requestId = requestId,
      .headers = headers,
      .connectTiming = {.requestTime = getCurrentUnixTimestampSeconds()},
  };

  sendToAllAgents(
      cdp::jsonNotification(
          "Network.requestWillBeSentExtraInfo", params.toDynamic()));
}

void NetworkHandler::onResponseReceived(
    const std::string& requestId,
    const cdp::network::Response& response) {
  if (!isEnabledNoSync()) {
    return;
  }

  auto resourceType = cdp::network::resourceTypeFromMimeType(response.mimeType);
  {
    std::lock_guard<std::mutex> lock(requestMetadataMutex_);
    resourceTypeMap_.emplace(requestId, resourceType);
  }

  auto params = cdp::network::ResponseReceivedParams{
      .requestId = requestId,
      .loaderId = "",
      .timestamp = getCurrentUnixTimestampSeconds(),
      .type = resourceType,
      .response = response,
      .hasExtraInfo = false,
  };

  sendToAllAgents(
      cdp::jsonNotification("Network.responseReceived", params.toDynamic()));
}

void NetworkHandler::onDataReceived(
    const std::string& requestId,
    int dataLength,
    int encodedDataLength) {
  if (!isEnabledNoSync()) {
    return;
  }

  auto params = cdp::network::DataReceivedParams{
      .requestId = requestId,
      .timestamp = getCurrentUnixTimestampSeconds(),
      .dataLength = dataLength,
      .encodedDataLength = encodedDataLength,
  };

  sendToAllAgents(
      cdp::jsonNotification("Network.dataReceived", params.toDynamic()));
}

void NetworkHandler::onLoadingFinished(
    const std::string& requestId,
    int encodedDataLength) {
  if (!isEnabledNoSync()) {
    return;
  }

  {
    std::lock_guard<std::mutex> lock(requestMetadataMutex_);
    resourceTypeMap_.erase(requestId);
  }

  auto params = cdp::network::LoadingFinishedParams{
      .requestId = requestId,
      .timestamp = getCurrentUnixTimestampSeconds(),
      .encodedDataLength = encodedDataLength,
  };

  sendToAllAgents(
      cdp::jsonNotification("Network.loadingFinished", params.toDynamic()));
}

void NetworkHandler::onLoadingFailed(
    const std::string& requestId,
    bool cancelled) {
  if (!isEnabledNoSync()) {
    return;
  }

  std::string resourceType = "Other";
  {
    std::lock_guard<std::mutex> lock(requestMetadataMutex_);
    if (auto it = resourceTypeMap_.find(requestId);
        it != resourceTypeMap_.end()) {
      resourceType = std::move(it->second);
      resourceTypeMap_.erase(it);
    }
    requestInitiatorById_.erase(requestId);
  }

  auto params = cdp::network::LoadingFailedParams{
      .requestId = requestId,
      .timestamp = getCurrentUnixTimestampSeconds(),
      .type = std::move(resourceType),
      .errorText = cancelled ? "net::ERR_ABORTED" : "net::ERR_FAILED",
      .canceled = cancelled,
  };

  sendToAllAgents(
      cdp::jsonNotification("Network.loadingFailed", params.toDynamic()));
}

void NetworkHandler::onWebSocketCreated(
    const std::string& requestId,
    const std::string& url) {
  if (!isEnabledNoSync()) {
    return;
  }

  std::optional<folly::dynamic> initiator =
      consumeStoredRequestInitiator(requestId);
  auto params = cdp::network::WebSocketCreatedParams{
      .requestId = requestId,
      .url = url,
      .initiator = initiator.has_value()
          ? std::move(initiator.value())
          : folly::dynamic::object("type", "script"),
  };

  sendToAllAgents(
      cdp::jsonNotification("Network.webSocketCreated", params.toDynamic()));
}

void NetworkHandler::onWebSocketWillSendHandshakeRequest(
    const std::string& requestId,
    const Headers& headers) {
  if (!isEnabledNoSync()) {
    return;
  }

  double timestamp = getCurrentUnixTimestampSeconds();
  auto params = cdp::network::WebSocketWillSendHandshakeRequestParams{
      .requestId = requestId,
      // NOTE: Both timestamp and wallTime use the same unit, however wallTime
      // is relative to an "arbitrary epoch". In our implementation, use the
      // Unix epoch for both.
      .timestamp = timestamp,
      .wallTime = timestamp,
      .headers = headers,
  };

  sendToAllAgents(
      cdp::jsonNotification(
          "Network.webSocketWillSendHandshakeRequest", params.toDynamic()));
}

void NetworkHandler::onWebSocketHandshakeResponseReceived(
    const std::string& requestId,
    uint16_t status,
    const Headers& headers) {
  if (!isEnabledNoSync()) {
    return;
  }

  auto params = cdp::network::WebSocketHandshakeResponseReceivedParams{
      .requestId = requestId,
      .timestamp = getCurrentUnixTimestampSeconds(),
      .response =
          cdp::network::WebSocketResponse::fromInputParams(status, headers),
  };

  sendToAllAgents(
      cdp::jsonNotification(
          "Network.webSocketHandshakeResponseReceived", params.toDynamic()));
}

void NetworkHandler::onWebSocketFrameSent(
    const std::string& requestId,
    const std::string& payloadData,
    bool isBinary) {
  if (!isEnabledNoSync()) {
    return;
  }

  auto params = cdp::network::WebSocketFrameParams{
      .requestId = requestId,
      .timestamp = getCurrentUnixTimestampSeconds(),
      .response =
          {
              .opcode =
                  isBinary ? kWebSocketOpcodeBinary : kWebSocketOpcodeText,
              // Client-to-server messages are always masked (RFC 6455).
              .mask = true,
              .payloadData = payloadData,
          },
  };

  sendToAllAgents(
      cdp::jsonNotification("Network.webSocketFrameSent", params.toDynamic()));
}

void NetworkHandler::onWebSocketFrameReceived(
    const std::string& requestId,
    const std::string& payloadData,
    bool isBinary) {
  if (!isEnabledNoSync()) {
    return;
  }

  auto params = cdp::network::WebSocketFrameParams{
      .requestId = requestId,
      .timestamp = getCurrentUnixTimestampSeconds(),
      .response =
          {
              .opcode =
                  isBinary ? kWebSocketOpcodeBinary : kWebSocketOpcodeText,
              // Server-to-client messages are never masked (RFC 6455).
              .mask = false,
              .payloadData = payloadData,
          },
  };

  sendToAllAgents(
      cdp::jsonNotification(
          "Network.webSocketFrameReceived", params.toDynamic()));
}

void NetworkHandler::onWebSocketClosed(const std::string& requestId) {
  if (!isEnabledNoSync()) {
    return;
  }

  auto params = cdp::network::WebSocketClosedParams{
      .requestId = requestId,
      .timestamp = getCurrentUnixTimestampSeconds(),
  };

  sendToAllAgents(
      cdp::jsonNotification("Network.webSocketClosed", params.toDynamic()));
}

void NetworkHandler::storeResponseBody(
    const std::string& requestId,
    std::string_view body,
    bool base64Encoded) {
  std::lock_guard<std::mutex> lock(requestBodyMutex_);
  responseBodyBuffer_.put(requestId, body, base64Encoded);
}

std::optional<std::tuple<std::string, bool>> NetworkHandler::getResponseBody(
    const std::string& requestId) {
  std::lock_guard<std::mutex> lock(requestBodyMutex_);
  auto responseBody = responseBodyBuffer_.get(requestId);

  if (responseBody == nullptr) {
    return std::nullopt;
  }

  return std::make_optional<std::tuple<std::string, bool>>(
      responseBody->data, responseBody->base64Encoded);
}

void NetworkHandler::recordRequestInitiatorStack(
    const std::string& requestId,
    folly::dynamic stackTrace) {
  if (!isEnabledNoSync()) {
    return;
  }

  std::lock_guard<std::mutex> lock(requestMetadataMutex_);
  requestInitiatorById_.emplace(
      requestId,
      folly::dynamic::object("type", "script")("stack", std::move(stackTrace)));
}

std::optional<folly::dynamic> NetworkHandler::consumeStoredRequestInitiator(
    const std::string& requestId) {
  std::lock_guard<std::mutex> lock(requestMetadataMutex_);
  auto it = requestInitiatorById_.find(requestId);
  if (it == requestInitiatorById_.end()) {
    return std::nullopt;
  }
  // Remove and return
  auto result = std::move(it->second);
  requestInitiatorById_.erase(it);
  return result;
}

void NetworkHandler::recordRequestInitiatorStackForUrl(
    const std::string& url,
    folly::dynamic stackTrace) {
  if (!isEnabledNoSync()) {
    return;
  }

  std::lock_guard<std::mutex> lock(requestMetadataMutex_);
  requestInitiatorsByUrl_.emplace_back(
      url,
      folly::dynamic::object("type", "script")("stack", std::move(stackTrace)));
  if (requestInitiatorsByUrl_.size() > kMaxRequestInitiatorsByUrl) {
    requestInitiatorsByUrl_.pop_front();
  }
}

std::optional<folly::dynamic>
NetworkHandler::consumeStoredRequestInitiatorForUrl(const std::string& url) {
  std::lock_guard<std::mutex> lock(requestMetadataMutex_);
  auto it = std::find_if(
      requestInitiatorsByUrl_.rbegin(),
      requestInitiatorsByUrl_.rend(),
      [&url](const auto& entry) { return entry.first == url; });
  if (it == requestInitiatorsByUrl_.rend()) {
    return std::nullopt;
  }
  auto result = std::move(it->second);
  requestInitiatorsByUrl_.erase(std::next(it).base());
  return result;
}

void NetworkHandler::clearRequestInitiators() {
  std::lock_guard<std::mutex> lock(requestMetadataMutex_);
  requestInitiatorById_.clear();
  requestInitiatorsByUrl_.clear();
}

} // namespace facebook::react::jsinspector_modern
