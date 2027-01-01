/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <jsinspector-modern/ConsoleTaskOrchestrator.h>
#include <jsinspector-modern/InspectorFlags.h>
#include <jsinspector-modern/RuntimeTarget.h>
#include <jsinspector-modern/network/NetworkHandler.h>

#include <react/utils/Uuid.h>

#include <algorithm>
#include <limits>

using namespace facebook::jsi;
using namespace std::string_literals;

namespace facebook::react::jsinspector_modern {

namespace {

/**
 * JS `Object.create()`
 */
Object objectCreate(Runtime& runtime, Value prototype) {
  auto objectGlobal = runtime.global().getPropertyAsObject(runtime, "Object");
  auto createFn = objectGlobal.getPropertyAsFunction(runtime, "create");
  return createFn.callWithThis(runtime, objectGlobal, prototype)
      .getObject(runtime);
}

/**
 * JS `Object.freeze()`
 */
Object objectFreeze(Runtime& runtime, Object object) {
  auto objectGlobal = runtime.global().getPropertyAsObject(runtime, "Object");
  auto freezeFn = objectGlobal.getPropertyAsFunction(runtime, "freeze");
  return freezeFn.callWithThis(runtime, objectGlobal, object)
      .getObject(runtime);
}

/**
 * Reads the optional `framesToSkip` argument of a `__NETWORK_REPORTER__`
 * function: the number of leading JS call frames that belong to the calling
 * API's own implementation (e.g. the `WebSocket` constructor), which are
 * omitted from the recorded initiator stack so that its top frame is the code
 * that invoked the API. `Infinity` omits every frame.
 */
size_t framesToSkipFromArgument(const Value* args, size_t count, size_t index) {
  if (count <= index || !args[index].isNumber()) {
    return 0;
  }
  auto framesToSkip = args[index].asNumber();
  if (!(framesToSkip > 0)) {
    return 0;
  }
  constexpr auto maxFramesToSkip = std::numeric_limits<size_t>::max();
  return framesToSkip >= static_cast<double>(maxFramesToSkip)
      ? maxFramesToSkip
      : static_cast<size_t>(framesToSkip);
}

/**
 * Captures the current JS stack as a CDP `Runtime.StackTrace` for a request
 * initiator. The stack of the running `console.createTask` task, if any, is
 * its async parent: for a request made while React renders a component, that
 * is where the component's element was created. With every frame of the
 * current stack skipped, the task's stack is the initiator stack itself, and
 * there is none without a task.
 */
std::optional<folly::dynamic> captureInitiatorStackTrace(
    RuntimeTargetDelegate& delegate,
    Runtime& runtime,
    size_t framesToSkip) {
  auto stackTrace = delegate.captureStackTrace(runtime);
  auto cdpStackTrace = delegate.serializeStackTrace(*stackTrace);
  if (!cdpStackTrace) {
    return std::nullopt;
  }
  if (framesToSkip > 0) {
    if (auto* callFrames = cdpStackTrace->get_ptr("callFrames");
        callFrames != nullptr && callFrames->isArray()) {
      callFrames->erase(
          callFrames->begin(),
          callFrames->begin() + std::min(framesToSkip, callFrames->size()));
    }
  }
  std::optional<folly::dynamic> taskStackTrace;
  if (auto task = ConsoleTaskOrchestrator::getInstance().top()) {
    taskStackTrace = task->getSerializedStackTrace();
  }
  auto* callFrames = cdpStackTrace->get_ptr("callFrames");
  if (callFrames == nullptr || callFrames->empty()) {
    return taskStackTrace;
  }
  if (taskStackTrace) {
    (*cdpStackTrace)["parent"] = std::move(*taskStackTrace);
  }
  return cdpStackTrace;
}

} // namespace

void RuntimeTarget::installNetworkReporterAPI() {
  NetworkHandler::getInstance().clearRequestInitiators();

  auto jsiCreateDevToolsRequestId = [selfWeak = weak_from_this()](
                                        Runtime& runtime,
                                        const Value& /*thisVal*/,
                                        const Value* args,
                                        size_t count) -> Value {
    size_t framesToSkip = framesToSkipFromArgument(args, count, 0);
    std::optional<std::string> devToolsRequestId;
    tryExecuteSync(selfWeak, [&](RuntimeTarget& self) {
      devToolsRequestId = self.createNetworkRequestId();
      if (self.isDomainEnabled(Domain::Network)) {
        // Q: Why is it safe to use self.delegate_ here?
        // A: Because the caller of InspectorTarget::registerRuntime
        // is explicitly required to guarantee that the delegate not
        // only outlives the target, but also outlives all JS code
        // execution that occurs on the JS thread.
        if (auto cdpStackTrace = captureInitiatorStackTrace(
                self.delegate_, runtime, framesToSkip)) {
          NetworkHandler::getInstance().recordRequestInitiatorStack(
              *devToolsRequestId, std::move(*cdpStackTrace));
        }
      }
    });
    if (!devToolsRequestId) {
      throw JSError(runtime, "React Native Runtime is shutting down");
    }
    return String::createFromUtf8(runtime, *devToolsRequestId);
  };

  auto jsiRecordRequestInitiator = [selfWeak = weak_from_this()](
                                       Runtime& runtime,
                                       const Value& /*thisVal*/,
                                       const Value* args,
                                       size_t count) -> Value {
    if (count < 1 || !args[0].isString()) {
      throw JSError(runtime, "recordRequestInitiator: url must be a string");
    }
    auto url = args[0].asString(runtime).utf8(runtime);
    size_t framesToSkip = framesToSkipFromArgument(args, count, 1);
    tryExecuteSync(selfWeak, [&](RuntimeTarget& self) {
      if (self.isDomainEnabled(Domain::Network)) {
        if (auto cdpStackTrace = captureInitiatorStackTrace(
                self.delegate_, runtime, framesToSkip)) {
          NetworkHandler::getInstance().recordRequestInitiatorStackForUrl(
              url, std::move(*cdpStackTrace));
        }
      }
    });
    return Value::undefined();
  };

  jsExecutor_([selfWeak = weak_from_this(),
               selfExecutor = executorFromThis(),
               jsiCreateDevToolsRequestId =
                   std::move(jsiCreateDevToolsRequestId),
               jsiRecordRequestInitiator =
                   std::move(jsiRecordRequestInitiator)](Runtime& runtime) {
    auto globalObj = runtime.global();
    auto networkReporterApi = objectCreate(runtime, nullptr);
    networkReporterApi.setProperty(
        runtime,
        "createDevToolsRequestId",
        Function::createFromHostFunction(
            runtime,
            PropNameID::forAscii(runtime, "createDevToolsRequestId"),
            1,
            jsiCreateDevToolsRequestId));
    networkReporterApi.setProperty(
        runtime,
        "recordRequestInitiator",
        Function::createFromHostFunction(
            runtime,
            PropNameID::forAscii(runtime, "recordRequestInitiator"),
            2,
            jsiRecordRequestInitiator));
    networkReporterApi = objectFreeze(runtime, std::move(networkReporterApi));
    globalObj.setProperty(runtime, "__NETWORK_REPORTER__", networkReporterApi);
  });
}

std::string RuntimeTarget::createNetworkRequestId() {
  return generateRandomUuidString();
}

} // namespace facebook::react::jsinspector_modern
