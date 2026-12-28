/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "NetworkingModule.h"

#include <react/debug/react_native_assert.h>
#include <react/utils/Base64.h>
#include <atomic>

namespace facebook::react {

namespace {

bool isNullish(const jsi::Value& value) {
  return value.isNull() || value.isUndefined();
}

http::Headers readAppleHeaders(jsi::Runtime& rt, jsi::Value value) {
  if (!value.isObject()) {
    return {};
  }

  http::Headers result;
  auto headers = std::move(value).asObject(rt);
  auto names = headers.getPropertyNames(rt);
  const auto count = names.size(rt);
  result.reserve(count);
  for (size_t index = 0; index < count; ++index) {
    auto name = names.getValueAtIndex(rt, index).asString(rt);
    auto header = headers.getProperty(rt, name);
    if (!isNullish(header)) {
      result.emplace_back(name.utf8(rt), header.toString(rt).utf8(rt));
    }
  }
  return result;
}

http::Body readAppleBody(
    jsi::Runtime& rt,
    jsi::Value value,
    const std::shared_ptr<CallInvoker>& jsInvoker) {
  if (!value.isObject()) {
    return {};
  }

  auto data = std::move(value).asObject(rt);
  auto readString = [&](const jsi::Object& object, const char* key) {
    return bridging::fromJs<std::optional<std::string>>(
        rt, object.getProperty(rt, key), jsInvoker);
  };
  http::Body body{
      .string = readString(data, "string"),
      .blob = readString(data, "blob"),
      .formData = std::nullopt,
      .base64 = readString(data, "base64"),
  };
  auto formData = data.getProperty(rt, "formData");
  if (formData.isObject()) {
    auto object = std::move(formData).asObject(rt);
    if (!object.isArray(rt)) {
      return body;
    }
    auto fields = std::move(object).asArray(rt);
    const auto count = fields.size(rt);
    body.formData.emplace().reserve(count);
    for (size_t index = 0; index < count; ++index) {
      auto field = fields.getValueAtIndex(rt, index).asObject(rt);
      body.formData->push_back({
          .fieldName = field.getProperty(rt, "fieldName").asString(rt).utf8(rt),
          .headers = readAppleHeaders(rt, field.getProperty(rt, "headers")),
          .string = readString(field, "string"),
          .uri = readString(field, "uri"),
      });
    }
  }
  return body;
}

} // namespace

// The requests abstraction is here to deal with a family of race conditions
// which can happen due to the async nature of this code:
//
// * store token vs callback
// * callback vs cancel
// * stop vs everything
//
// All of the access to the Requests data is protected by a mutex, so it is
// effectively serialized. The code takes care to handle execution in any
// order, so long as reserve for an id precedes any other operation on that id;
// the tests verify that behavior is correct for all use cases.

Requests::~Requests() {
  react_native_assert(isStopped() && "Requests::stop() was not called");
}

bool Requests::reserve(uint32_t id) {
  if (stopped_) {
    return false;
  }
  std::lock_guard<std::mutex> lock(tokensMutex_);
  tokens_.emplace(id, nullptr);
  return true;
}

void Requests::store(uint32_t id, std::unique_ptr<http::IRequestToken> token) {
  // Three possibilities here:

  // 1. HttpClient is shutting down. Cancel the token, don't save it.
  // 2. The entry in tokens_ has been erased, which means the callbacks have
  // run. We cancel, which should be harmless, just in case. Nothing to save.
  // 3. HttpClient and the request are still running. Save the token.

  {
    if (stopped_) {
      // option 1: fall past the lock and cancel
    } else {
      std::lock_guard<std::mutex> lock(tokensMutex_);
      if (auto iter = tokens_.find(id); iter == tokens_.end()) {
        // option 2: fall past the lock and cancel
      } else {
        // option 3: save the token
        iter->second = std::move(token);
        return;
      }
    }
  }

  if (token) {
    token->cancel();
  }
}

bool Requests::erase(uint32_t id) {
  if (stopped_) {
    return false;
  }
  std::lock_guard<std::mutex> lock(tokensMutex_);
  tokens_.erase(id);
  return true;
}

void Requests::cancel(uint32_t id) {
  std::lock_guard<std::mutex> lock(tokensMutex_);
  if (auto iter = tokens_.find(id); iter != tokens_.end()) {
    if (iter->second) {
      iter->second->cancel();
    }
    tokens_.erase(iter);
  }
}

void Requests::stop() {
  stopped_ = true;
  decltype(tokens_) tokensCopy;
  {
    std::lock_guard<std::mutex> lock(tokensMutex_);
    tokensCopy.swap(tokens_);
  }

  for (const auto& token : tokensCopy) {
    if (token.second) {
      token.second->cancel();
    }
  }
}

bool Requests::isStopped() {
  if (stopped_) {
    std::lock_guard<std::mutex> lock(tokensMutex_);
    assert(tokens_.empty());
  }
  return stopped_;
}

NetworkingModule::NetworkingModule(
    std::shared_ptr<CallInvoker> jsInvoker,
    const HttpClientFactory& httpClientFactory,
    std::shared_ptr<INetworkingResponseHandler> responseHandler)
    : NativeNetworkingAndroidCxxSpec(jsInvoker),
      responseHandler_(std::move(responseHandler)) {
  httpClient_ = httpClientFactory();
#if defined(__APPLE__)
  // Apple hosts can also load Android-resolved bundles.
  static const auto sendAndroidRequest = methodMap_.at("sendRequest").invoker;
  methodMap_.at("sendRequest").invoker = [](jsi::Runtime& rt,
                                            TurboModule& module,
                                            const jsi::Value* args,
                                            size_t count) -> jsi::Value {
    if (count != 2) {
      return sendAndroidRequest(rt, module, args, count);
    }

    static_cast<NetworkingModule&>(module).sendAppleRequest(
        rt, args[0].asObject(rt), args[1].asObject(rt).asFunction(rt));
    return jsi::Value::undefined();
  };
#endif
}

void NetworkingModule::sendAppleRequest(
    jsi::Runtime& rt,
    const jsi::Object& query,
    const jsi::Function& callback) {
  static std::atomic<uint32_t> nextRequestId{1};
  const auto requestId = nextRequestId.fetch_add(1, std::memory_order_relaxed);
  sendRequest(
      rt,
      query.getProperty(rt, "method").asString(rt).utf8(rt),
      query.getProperty(rt, "url").asString(rt).utf8(rt),
      requestId,
      readAppleHeaders(rt, query.getProperty(rt, "headers")),
      readAppleBody(rt, query.getProperty(rt, "data"), jsInvoker_),
      query.getProperty(rt, "responseType").asString(rt).utf8(rt),
      query.getProperty(rt, "incrementalUpdates").getBool(),
      bridging::fromJs<uint32_t>(
          rt, query.getProperty(rt, "timeout"), jsInvoker_),
      query.getProperty(rt, "withCredentials").getBool());
  // Network events are queued on the JS invoker, so the callback sees the ID
  // first.
  callback.call(rt, static_cast<double>(requestId));
}

NetworkingModule::~NetworkingModule() {
  requests_.stop();
}

void NetworkingModule::sendRequest(
    jsi::Runtime& /*rt*/,
    const std::string& method,
    const std::string& url,
    uint32_t requestId,
    const http::Headers& headers,
    const http::Body& body,
    const std::string& responseType,
    bool useIncrementalUpdates,
    uint32_t timeout,
    bool /*withCredentials*/) {
  if (!requests_.reserve(requestId)) {
    // If the NetworkingModule is shutting down, don't invoke the callback.
    return;
  }

  bool sendIncrementalUpdates = responseType == "text" && useIncrementalUpdates;
  bool sendProgressUpdates = responseType != "text" && useIncrementalUpdates;

  http::NetworkCallbacks callbacks{
      .onUploadProgress =
          [weakThis = weak_from_this(), requestId](
              int64_t progress, int64_t total) {
            if (auto strongThis = weakThis.lock()) {
              strongThis->didSendNetworkData(requestId, progress, total);
            }
          },
      .onResponse =
          [weakThis = weak_from_this(), requestId, url](
              uint32_t responseCode, const http::Headers& headers) {
            if (auto strongThis = weakThis.lock()) {
              strongThis->didReceiveNetworkResponse(
                  requestId, responseCode, headers, url);
            }
          },
      .onBody =
          [weakThis = weak_from_this(), requestId, responseType](
              std::unique_ptr<folly::IOBuf> data) {
            if (auto strongThis = weakThis.lock()) {
              try {
                strongThis->didReceiveNetworkData(
                    requestId, responseType, std::move(data));
              } catch (const std::exception& e) {
                LOG(ERROR) << "Failed to parse network response body: "
                           << e.what();
              } catch (...) {
                LOG(ERROR) << "Failed to parse network response body.";
              }
            }
          },
      .onBodyIncremental =
          [weakThis = weak_from_this(), requestId](
              int64_t progress,
              int64_t total,
              std::unique_ptr<folly::IOBuf> body) {
            int64_t bytesRead = 0;
            if (auto strongThis = weakThis.lock()) {
              bytesRead = strongThis->didReceiveNetworkIncrementalData(
                  requestId, std::move(body), progress, total);
            }
            return bytesRead;
          },
      .onBodyProgress =
          [weakThis = weak_from_this(), requestId](
              int64_t loaded, int64_t total) {
            if (auto strongThis = weakThis.lock()) {
              strongThis->didReceiveNetworkDataProgress(
                  requestId, loaded, total);
            }
          },
      .onResponseComplete =
          [weakThis = weak_from_this(), requestId](
              const std::string& error, bool timeout) {
            if (auto strongThis = weakThis.lock()) {
              strongThis->didCompleteNetworkResponse(requestId, error, timeout);
            }
          },
      .sendIncrementalUpdates = sendIncrementalUpdates,
      .sendProgressUpdates = sendProgressUpdates};

  auto token = httpClient_->sendRequest(
      std::move(callbacks),
      method,
      url,
      headers,
      body,
      timeout,
      std::to_string(requestId));
  if (token) {
    requests_.store(requestId, std::move(token));
  }
}

void NetworkingModule::didSendNetworkData(
    uint32_t requestId,
    int64_t progress,
    int64_t total) {
  if (requests_.isStopped()) {
    return;
  }
  emitDeviceEvent(
      "didSendNetworkData",
      [requestId, progress, total, jsInvoker = jsInvoker_](
          jsi::Runtime& rt, std::vector<jsi::Value>& args) {
        auto result = std::make_tuple(
            requestId,
            static_cast<double>(progress),
            static_cast<double>(total));
        args.emplace_back(bridging::toJs(rt, result, jsInvoker));
      });
}

void NetworkingModule::didReceiveNetworkResponse(
    uint32_t requestId,
    uint32_t statusCode,
    const http::Headers& headers,
    const std::string& responseUrl) noexcept {
  if (requests_.isStopped()) {
    return;
  }
  emitDeviceEvent(
      "didReceiveNetworkResponse",
      [requestId, statusCode, headers, responseUrl, jsInvoker = jsInvoker_](
          jsi::Runtime& rt, std::vector<jsi::Value>& args) {
        auto result =
            std::make_tuple(requestId, statusCode, headers, responseUrl);
        args.emplace_back(bridging::toJs(rt, result, jsInvoker));
      });
}

int64_t NetworkingModule::didReceiveNetworkIncrementalData(
    uint32_t requestId,
    std::unique_ptr<folly::IOBuf> buf,
    int64_t progress,
    int64_t total) {
  auto data = buf->moveToFbString().toStdString();
  auto bytesRead = data.size();
  emitDeviceEvent(
      "didReceiveNetworkIncrementalData",
      [requestId, data, progress, total, jsInvoker = jsInvoker_](
          jsi::Runtime& rt, std::vector<jsi::Value>& args) {
        args.emplace_back(
            rt,
            jsi::Array::createWithElements(
                rt,
                static_cast<double>(requestId),
                data,
                static_cast<double>(progress),
                static_cast<double>(total)));
      });
  return bytesRead;
};

namespace {
// Encodes a response body for delivery to JS according to responseType.
//
// The JS XMLHttpRequest layer base64-decodes the delivered string for
// 'base64'-type responses (responseType 'arraybuffer'), so binary bodies must
// be base64-encoded here, matching the Android and iOS NetworkingModule
// implementations. Without this, base64.toByteArray() on the JS side
// mis-decodes the raw payload and corrupts the response (e.g. JSON.parse
// failures on arraybuffer fetches). All other response types are delivered
// unchanged.
std::string encodeResponseBody(
    const std::string& responseType,
    std::string body) {
  if (responseType == "base64") {
    return base64Encode(body);
  }
  return body;
}
} // namespace

void NetworkingModule::didReceiveNetworkData(
    uint32_t requestId,
    const std::string& responseType,
    std::unique_ptr<folly::IOBuf> buf) {
  if (requests_.isStopped()) {
    return;
  }

  if (responseHandler_ != nullptr && responseHandler_->supports(responseType)) {
    emitDeviceEvent(
        "didReceiveNetworkData",
        [requestId,
         body = buf->to<std::vector<uint8_t>>(),
         responseHandler = responseHandler_](
            jsi::Runtime& rt, std::vector<jsi::Value>& args) mutable {
          args.emplace_back(
              rt,
              jsi::Array::createWithElements(
                  rt,
                  static_cast<double>(requestId),
                  responseHandler->toResponseData(rt, std::move(body))));
        });
    return;
  }

  auto responseData = encodeResponseBody(responseType, buf->toString());
  emitDeviceEvent(
      "didReceiveNetworkData",
      [requestId,
       responseData = std::move(responseData),
       jsInvoker = jsInvoker_](
          jsi::Runtime& rt, std::vector<jsi::Value>& args) {
        args.emplace_back(
            rt,
            jsi::Array::createWithElements(
                rt, static_cast<double>(requestId), responseData));
      });
}

void NetworkingModule::didReceiveNetworkDataProgress(
    uint32_t requestId,
    int64_t bytesRead,
    int64_t total) {
  emitDeviceEvent(
      "didReceiveNetworkDataProgress",
      [requestId, bytesRead, total, jsInvoker = jsInvoker_](
          jsi::Runtime& rt, std::vector<jsi::Value>& args) {
        args.emplace_back(
            rt,
            jsi::Array::createWithElements(
                rt,
                static_cast<double>(requestId),
                static_cast<double>(bytesRead),
                static_cast<double>(total)));
      });
}

void NetworkingModule::didCompleteNetworkResponse(
    uint32_t requestId,
    const std::string& error,
    bool timeoutError) {
  if (requests_.isStopped() || !requests_.erase(requestId)) {
    // If the HttpClient is shutting down, don't invoke the callback.
    return;
  }
  emitDeviceEvent(
      "didCompleteNetworkResponse",
      [requestId, error, timeoutError, jsInvoker = jsInvoker_](
          jsi::Runtime& rt, std::vector<jsi::Value>& args) {
        if (error.empty()) {
          auto result = std::make_tuple(static_cast<double>(requestId));
          args.emplace_back(bridging::toJs(rt, result, jsInvoker));
        } else {
          auto result = std::make_tuple(
              static_cast<double>(requestId), error, timeoutError);
          args.emplace_back(bridging::toJs(rt, result, jsInvoker));
        }
      });
}

void NetworkingModule::abortRequest(jsi::Runtime& /*rt*/, uint32_t requestId) {
  requests_.cancel(requestId);
}

void NetworkingModule::clearCookies(
    jsi::Runtime& /*rt*/,
    const AsyncCallback<bool>& /*callback*/) {
  LOG(INFO) << "NetworkingModule::clearCookies";
}

void NetworkingModule::addListener(
    jsi::Runtime& /*rt*/,
    const std::string& /*eventName*/) {}

void NetworkingModule::removeListeners(
    jsi::Runtime& /*rt*/,
    uint32_t /*count*/) {}

} // namespace facebook::react
