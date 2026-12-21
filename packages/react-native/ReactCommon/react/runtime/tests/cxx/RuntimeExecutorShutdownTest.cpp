/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <memory>
#include <queue>
#include <string>
#include <utility>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <ReactCommon/RuntimeExecutor.h>
#include <hermes/hermes.h>
#include <jserrorhandler/JsErrorHandler.h>
#include <jsi/jsi.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/runtime/ReactInstance.h>

namespace facebook::react {

namespace {

class MockTimerRegistry : public PlatformTimerRegistry {
 public:
  MOCK_METHOD(void, createTimer, (uint32_t, double), (override));
  MOCK_METHOD(void, createRecurringTimer, (uint32_t, double), (override));
  MOCK_METHOD(void, deleteTimer, (uint32_t), (override));
};

class MockMessageQueueThread : public MessageQueueThread {
 public:
  void runOnQueue(std::function<void()>&& func) override {
    callbackQueue_.push(std::move(func));
  }

  void runOnQueueSync(std::function<void()>&& /*unused*/) override {}
  void quitSynchronous() override {}

  void tick() {
    while (!callbackQueue_.empty()) {
      auto callback = std::move(callbackQueue_.front());
      callbackQueue_.pop();
      callback();
    }
  }

  size_t size() const {
    return callbackQueue_.size();
  }

 private:
  std::queue<std::function<void()>> callbackQueue_;
};

} // namespace

class RuntimeExecutorShutdownTest : public ::testing::Test {
 protected:
  void SetUp() override {
    createInstance();
  }

  void checkNativeStartupError(bool withAttachedMetadata) {
    int reports = 0;
    createInstance([&](jsi::Runtime& runtime,
                       const JsErrorHandler::ProcessedError& error) {
      ++reports;
      EXPECT_TRUE(error.isFatal);
      EXPECT_EQ(error.originalMessage, "startup failure");
      EXPECT_EQ(error.componentStack, "\n    at StartupScreen");
      EXPECT_THAT(
          error.message, ::testing::StartsWith("[runtime not ready]: "));

      ASSERT_FALSE(error.stack.empty());
      const auto& frame = error.stack.front();
      EXPECT_EQ(frame.methodName, "createStartupError");
      EXPECT_EQ(frame.file, "startup.js");
      EXPECT_TRUE(frame.lineNumber.has_value());
      EXPECT_TRUE(frame.column.has_value());
      EXPECT_TRUE(
          jsi::Value::strictEquals(
              runtime,
              error.extraData.getProperty(runtime, "rawStack"),
              runtime.global().getProperty(runtime, "startupErrorStack")));

      const auto context = error.extraData.getProperty(runtime, "context");
      if (!withAttachedMetadata) {
        EXPECT_TRUE(context.isUndefined());
        return;
      }
      ASSERT_TRUE(context.isObject());
      const auto phase =
          context.getObject(runtime).getProperty(runtime, "phase");
      ASSERT_TRUE(phase.isString());
      EXPECT_EQ(phase.getString(runtime).utf8(runtime), "startup");
    });
    instance_->initializeRuntime({}, [](jsi::Runtime&) {});

    std::string script = R"JS(
      function createStartupError() {
        return new Error('startup failure');
      }
      const error = createStartupError();
      error.componentStack = '\n    at StartupScreen';
      globalThis.startupErrorStack = error.stack;
    )JS";
    if (withAttachedMetadata) {
      script += R"JS(
        error.RN$ErrorExtraDataKey = {context: {phase: 'startup'}};
      )JS";
    }
    script += "throw error;";
    instance_->loadScript(
        std::make_unique<JSBigStdString>(std::move(script)), "startup.js");
    messageQueueThread_->tick();

    EXPECT_EQ(reports, 1);
    instance_.reset();
  }

  void TearDown() override {
    instance_.reset();
    ReactNativeFeatureFlags::dangerouslyReset();
  }

  void createInstance(
      JsErrorHandler::OnJsError onJsError =
          [](jsi::Runtime&, const JsErrorHandler::ProcessedError&) {}) {
    auto runtime = std::make_unique<JSIRuntimeHolder>(hermes::makeHermesRuntime(
        ::hermes::vm::RuntimeConfig::Builder()
            .withMicrotaskQueue(true)
            .build()));
    messageQueueThread_ = std::make_shared<MockMessageQueueThread>();
    auto mockRegistry = std::make_unique<MockTimerRegistry>();
    auto timerManager = std::make_shared<TimerManager>(std::move(mockRegistry));
    instance_ = std::make_unique<ReactInstance>(
        std::move(runtime),
        messageQueueThread_,
        timerManager,
        std::move(onJsError));

    // ReactInstance construction defers registering the RuntimeScheduler as the
    // Hermes IEventLoopControl onto the runtime executor, which enqueues a
    // callback on messageQueueThread_. Drain it so each shutdown scenario
    // starts from an empty queue.
    messageQueueThread_->tick();
  }

  void checkLegacyErrorHandling(bool beforeBundleReady, bool forwardsToHost) {
    instance_.reset();
    ReactNativeFeatureFlags::dangerouslyReset();

    std::vector<std::string> events;
    auto queuedRender = std::make_shared<int>(0);
    std::weak_ptr<int> pendingRender = queuedRender;
    const auto recordReport = [&](bool native) {
      if (native) {
        EXPECT_TRUE(pendingRender.expired());
      }
      events.emplace_back("report");
      instance_->getUnbufferedRuntimeExecutor()(
          [&](jsi::Runtime&) { events.emplace_back("work from reporter"); });
    };
    createInstance([&](jsi::Runtime&, const JsErrorHandler::ProcessedError&) {
      recordReport(true);
    });
    instance_->initializeRuntime({}, [&](jsi::Runtime& runtime) {
      runtime.global().setProperty(runtime, "forwardsToHost", forwardsToHost);
      runtime.global().setProperty(
          runtime,
          "recordReport",
          jsi::Function::createFromHostFunction(
              runtime,
              jsi::PropNameID::forAscii(runtime, "recordReport"),
              1,
              [&](jsi::Runtime&,
                  const jsi::Value&,
                  const jsi::Value* args,
                  size_t) {
                recordReport(args[0].getBool());
                return jsi::Value::undefined();
              }));
    });
    constexpr auto setup = R"JS(
      globalThis.console = {error() {}};
      globalThis.ErrorUtils = {
        reportError() {},
        reportFatalError() {
          if (forwardsToHost) {
            RN$notifyOfFatalException();
          }
          recordReport(forwardsToHost);
        },
      };
      RN$registerExceptionListener(error => {
        if (!forwardsToHost) {
          error.preventDefault();
          recordReport(false);
        }
      });
    )JS";
    if (beforeBundleReady) {
      instance_->getUnbufferedRuntimeExecutor()([setup](jsi::Runtime& runtime) {
        runtime.evaluateJavaScript(
            std::make_shared<jsi::StringBuffer>(setup), "setup.js");
      });
    } else {
      instance_->loadScript(
          std::make_unique<JSBigStdString>(setup), "setup.js");
    }
    messageQueueThread_->tick();

    auto scheduler = instance_->getRuntimeScheduler();
    scheduler->scheduleWork(
        [&, queuedRender = std::move(queuedRender)](jsi::Runtime& runtime) {
          scheduler->scheduleRenderingUpdate(0, [&, queuedRender] {
            EXPECT_TRUE(queuedRender);
            events.emplace_back("render");
          });
          auto job = jsi::Function::createFromHostFunction(
              runtime,
              jsi::PropNameID::forAscii(runtime, "microtask"),
              0,
              [&](jsi::Runtime&, const jsi::Value&, const jsi::Value*, size_t) {
                events.emplace_back("microtask");
                return jsi::Value::undefined();
              });
          runtime.queueMicrotask(job);
          throw jsi::JSError(runtime, "uncaught error");
        });
    scheduler->scheduleTask(
        SchedulerPriority::NormalPriority,
        [&](jsi::Runtime&) { events.emplace_back("pre-error task"); });
    messageQueueThread_->tick();

    const std::vector<std::string> expected{
        "report", "microtask", "work from reporter"};
    EXPECT_EQ(events, expected);
    instance_.reset();
  }

  std::shared_ptr<MockMessageQueueThread> messageQueueThread_;
  std::unique_ptr<ReactInstance> instance_;
};

TEST_F(RuntimeExecutorShutdownTest, legacyReportDiscardsPreErrorWork) {
  checkLegacyErrorHandling(false, false);
  checkLegacyErrorHandling(true, false);
}

TEST_F(RuntimeExecutorShutdownTest, legacyErrorDiscardsWorkBeforeHostReport) {
  checkLegacyErrorHandling(false, true);
  checkLegacyErrorHandling(true, true);
}

// Calling a held RuntimeExecutor after ReactInstance has been destroyed
// must silently drop the callback. Use a shared_ptr captured into the
// callback to also prove the callback itself is destroyed (not retained
// somewhere indefinitely).
TEST_F(
    RuntimeExecutorShutdownTest,
    heldExecutorCallAfterShutdownDropsCallback) {
  RuntimeExecutor executor = instance_->getBufferedRuntimeExecutor();

  instance_.reset();

  auto tracker = std::make_shared<int>(0);
  std::weak_ptr<int> weakTracker = tracker;
  executor([tracker = std::move(tracker)](jsi::Runtime& /*runtime*/) {
    FAIL() << "Callback should never run after shutdown";
  });

  EXPECT_EQ(messageQueueThread_->size(), 0u);
  EXPECT_TRUE(weakTracker.expired())
      << "Rejected callback (and its captures) should be destroyed";
  messageQueueThread_->tick();
}

// Repeated post-shutdown invocations must remain memory-safe. This guards
// against future refactors that swap the weak_ptr capture for a raw pointer
// or shared_ptr.
TEST_F(RuntimeExecutorShutdownTest, heldExecutorCallAfterShutdownDoesNotCrash) {
  RuntimeExecutor executor = instance_->getBufferedRuntimeExecutor();

  instance_.reset();

  for (int i = 0; i < 100; ++i) {
    executor([](jsi::Runtime& /*runtime*/) {
      FAIL() << "Callback should never run after shutdown";
    });
  }
  messageQueueThread_->tick();
}

// Work scheduled through the buffered executor sits in the internal buffer
// until flush() (which only happens via loadScript). If the ReactInstance
// is destroyed before flush, the buffered work must be dropped — never
// surfaced on the JS queue and never retained past instance destruction.
// A shared_ptr captured into the callback, watched via weak_ptr from
// outside, proves the buffered queue actually releases its contents.
TEST_F(
    RuntimeExecutorShutdownTest,
    pendingCallbackShutdownBeforeTickDropsCallback) {
  RuntimeExecutor executor = instance_->getBufferedRuntimeExecutor();

  auto tracker = std::make_shared<int>(0);
  std::weak_ptr<int> weakTracker = tracker;
  executor([tracker = std::move(tracker)](jsi::Runtime& /*runtime*/) {
    FAIL() << "Buffered callback should never run after shutdown";
  });

  EXPECT_EQ(messageQueueThread_->size(), 0u);
  EXPECT_FALSE(weakTracker.expired())
      << "Callback should still be alive in BufferedRuntimeExecutor's queue";

  instance_.reset();

  EXPECT_TRUE(weakTracker.expired())
      << "Buffered callback should be destroyed when ReactInstance is";
  messageQueueThread_->tick();
}

TEST_F(RuntimeExecutorShutdownTest, nativeStartupErrorReachesHost) {
  checkNativeStartupError(/*withAttachedMetadata=*/false);
}

TEST_F(
    RuntimeExecutorShutdownTest,
    nativeStartupErrorPreservesAttachedMetadata) {
  checkNativeStartupError(/*withAttachedMetadata=*/true);
}

} // namespace facebook::react
