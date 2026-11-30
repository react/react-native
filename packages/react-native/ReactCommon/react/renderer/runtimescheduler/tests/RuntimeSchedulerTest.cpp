/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <hermes/hermes.h>
#include <jsi/hermes-interfaces.h>
#include <jsi/jsi.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/performance/timeline/PerformanceEntryReporter.h>
#include <react/renderer/runtimescheduler/RuntimeScheduler.h>
#include <react/renderer/runtimescheduler/RuntimeSchedulerDeferredUpdatesDelegate.h>
#include <react/utils/OnScopeExit.h>
#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <semaphore>
#include <thread>
#include <unordered_set>
#include <variant>
#include <vector>

#include "StubClock.h"
#include "StubErrorUtils.h"
#include "StubQueue.h"

namespace facebook::react {

using namespace std::chrono_literals;

class RuntimeSchedulerTestFeatureFlags
    : public ReactNativeFeatureFlagsDefaults {
 public:
  explicit RuntimeSchedulerTestFeatureFlags(bool enableEventLoop)
      : enableEventLoop_(enableEventLoop) {}

  bool enableBridgelessArchitecture() override {
    return enableEventLoop_;
  }

 private:
  bool enableEventLoop_;
};

class RuntimeSchedulerTest : public testing::TestWithParam<bool> {
 protected:
  void SetUp() override {
    hostFunctionCallCount_ = 0;

    setUpFeatureFlags();

    // Configuration that enables microtasks
    ::hermes::vm::RuntimeConfig::Builder runtimeConfigBuilder =
        ::hermes::vm::RuntimeConfig::Builder().withMicrotaskQueue(GetParam());

    runtime_ =
        facebook::hermes::makeHermesRuntime(runtimeConfigBuilder.build());
    stubErrorUtils_ = StubErrorUtils::createAndInstallIfNeeded(*runtime_);
    stubQueue_ = std::make_unique<StubQueue>();

    RuntimeExecutor runtimeExecutor =
        [this](
            std::function<void(facebook::jsi::Runtime & runtime)>&& callback) {
          stubQueue_->runOnQueue([this, callback = std::move(callback)]() {
            callback(*runtime_);
          });
        };

    stubClock_ = std::make_unique<StubClock>(StubClock());

    auto stubNow = [this]() -> HighResTimeStamp {
      return stubClock_->getNow();
    };

    performanceEntryReporter_ = std::make_unique<PerformanceEntryReporter>();

    runtimeScheduler_ =
        std::make_unique<RuntimeScheduler>(runtimeExecutor, stubNow);

    runtimeScheduler_->setPerformanceEntryReporter(
        performanceEntryReporter_.get());
  }

  void TearDown() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }

  void setUpFeatureFlags() {
    ReactNativeFeatureFlags::dangerouslyReset();
    ReactNativeFeatureFlags::override(
        std::make_unique<RuntimeSchedulerTestFeatureFlags>(GetParam()));
  }

  jsi::Function createHostFunctionFromLambda(
      std::function<jsi::Value(bool)> callback) {
    return jsi::Function::createFromHostFunction(
        *runtime_,
        jsi::PropNameID::forUtf8(*runtime_, ""),
        3,
        [this, callback = std::move(callback)](
            jsi::Runtime& /*unused*/,
            const jsi::Value& /*unused*/,
            const jsi::Value* arguments,
            size_t /*unused*/) -> jsi::Value {
          ++hostFunctionCallCount_;
          auto didUserCallbackTimeout = arguments[0].getBool();
          return callback(didUserCallbackTimeout);
        });
  }

  uint hostFunctionCallCount_{};

  std::unique_ptr<facebook::hermes::HermesRuntime> runtime_;
  std::unique_ptr<StubClock> stubClock_;
  std::unique_ptr<StubQueue> stubQueue_;
  std::unique_ptr<RuntimeScheduler> runtimeScheduler_;
  std::shared_ptr<StubErrorUtils> stubErrorUtils_;
  std::unique_ptr<PerformanceEntryReporter> performanceEntryReporter_{};
};

TEST_P(RuntimeSchedulerTest, now) {
  HighResTimeStamp start = HighResTimeStamp::now();
  HighResTimeStamp millisecondElapsed =
      start + HighResDuration::fromChrono(1ms);

  stubClock_->setTimePoint(millisecondElapsed);
  EXPECT_EQ(runtimeScheduler_->now() - start, HighResDuration::fromChrono(1ms));

  stubClock_->advanceTimeBy(HighResDuration::fromChrono(10ms));
  EXPECT_EQ(
      runtimeScheduler_->now() - start, HighResDuration::fromChrono(11ms));

  stubClock_->advanceTimeBy(HighResDuration::fromChrono(6s));
  EXPECT_EQ(
      runtimeScheduler_->now() - start, HighResDuration::fromChrono(6011ms));
}

TEST_P(RuntimeSchedulerTest, getShouldYield) {
  // Always returns false for now.
  EXPECT_FALSE(runtimeScheduler_->getShouldYield());
}

TEST_P(RuntimeSchedulerTest, scheduleSingleTask) {
  bool didRunTask = false;
  auto callback =
      createHostFunctionFromLambda([&didRunTask](bool didUserCallbackTimeout) {
        didRunTask = true;
        EXPECT_FALSE(didUserCallbackTimeout);
        return jsi::Value::undefined();
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callback));

  EXPECT_FALSE(didRunTask);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_TRUE(didRunTask);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, scheduleTaskViaEventLoopControl) {
  // The RuntimeScheduler proxy is what gets registered with Hermes as an
  // IEventLoopControl. scheduleTask() forwards to the selected fork, which
  // schedules the work as an idle task.
  facebook::hermes::IEventLoopControl& eventLoopControl = *runtimeScheduler_;

  bool didRunTask = false;
  eventLoopControl.scheduleTask([&didRunTask]() { didRunTask = true; });

  if (GetParam()) {
    // Modern scheduler: the task is queued on the event loop and runs on tick.
    EXPECT_FALSE(didRunTask);
    EXPECT_EQ(stubQueue_->size(), 1);

    stubQueue_->tick();

    EXPECT_TRUE(didRunTask);
    EXPECT_EQ(stubQueue_->size(), 0);
  } else {
    // Legacy scheduler: idle tasks are not supported, so this is a no-op.
    EXPECT_FALSE(didRunTask);
    EXPECT_EQ(stubQueue_->size(), 0);
  }
}

TEST_P(
    RuntimeSchedulerTest,
    scheduleSingleTaskWithMicrotasksAndBatchedRenderingUpdate) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  uint nextOperationPosition = 1;

  uint taskPosition = 0;
  uint microtaskPosition = 0;
  uint updateRenderingPosition = 0;

  auto callback = createHostFunctionFromLambda([&](bool /* unused */) {
    taskPosition = nextOperationPosition;
    nextOperationPosition++;

    runtimeScheduler_->scheduleRenderingUpdate(0, [&]() {
      updateRenderingPosition = nextOperationPosition;
      nextOperationPosition++;
    });

    auto microtaskCallback = jsi::Function::createFromHostFunction(
        *runtime_,
        jsi::PropNameID::forUtf8(*runtime_, ""),
        3,
        [&](jsi::Runtime& /*unused*/,
            const jsi::Value& /*unused*/,
            const jsi::Value* /*arguments*/,
            size_t /*unused*/) -> jsi::Value {
          microtaskPosition = nextOperationPosition;
          nextOperationPosition++;
          return jsi::Value::undefined();
        });

    runtime_->queueMicrotask(microtaskCallback);

    return jsi::Value::undefined();
  });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callback));

  EXPECT_EQ(taskPosition, 0);
  EXPECT_EQ(microtaskPosition, 0);
  EXPECT_EQ(updateRenderingPosition, 0);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_EQ(taskPosition, 1);
  EXPECT_EQ(microtaskPosition, 2);
  EXPECT_EQ(updateRenderingPosition, 3);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, scheduleImmediatePriorityTask) {
  bool didRunTask = false;
  auto callback =
      createHostFunctionFromLambda([&didRunTask](bool didUserCallbackTimeout) {
        didRunTask = true;
        EXPECT_TRUE(didUserCallbackTimeout);
        return jsi::Value::undefined();
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::ImmediatePriority, std::move(callback));

  EXPECT_FALSE(didRunTask);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_TRUE(didRunTask);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, taskExpiration) {
  bool didRunTask = false;
  auto callback =
      createHostFunctionFromLambda([&didRunTask](bool didUserCallbackTimeout) {
        didRunTask = true;
        EXPECT_TRUE(didUserCallbackTimeout);
        return jsi::Value::undefined();
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callback));

  // Task with normal priority has 5s timeout.
  stubClock_->advanceTimeBy(HighResDuration::fromChrono(6s));

  EXPECT_FALSE(didRunTask);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_TRUE(didRunTask);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, scheduleTwoTasksWithSamePriority) {
  uint firstTaskCallOrder = 0;
  auto callbackOne = createHostFunctionFromLambda(
      [this, &firstTaskCallOrder](bool /*unused*/) {
        firstTaskCallOrder = hostFunctionCallCount_;
        return jsi::Value::undefined();
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callbackOne));

  uint secondTaskCallOrder = 0;
  auto callbackTwo = createHostFunctionFromLambda(
      [this, &secondTaskCallOrder](bool /*unused*/) {
        secondTaskCallOrder = hostFunctionCallCount_;
        return jsi::Value::undefined();
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callbackTwo));

  EXPECT_EQ(firstTaskCallOrder, 0);
  EXPECT_EQ(secondTaskCallOrder, 0);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_EQ(firstTaskCallOrder, 1);
  EXPECT_EQ(secondTaskCallOrder, 2);
  EXPECT_EQ(stubQueue_->size(), 0);
  EXPECT_EQ(hostFunctionCallCount_, 2);
}

TEST_P(RuntimeSchedulerTest, scheduleTwoTasksWithDifferentPriorities) {
  uint lowPriorityTaskCallOrder = 0;
  auto callbackOne = createHostFunctionFromLambda(
      [this, &lowPriorityTaskCallOrder](bool /*unused*/) {
        lowPriorityTaskCallOrder = hostFunctionCallCount_;
        return jsi::Value::undefined();
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::LowPriority, std::move(callbackOne));

  uint userBlockingPriorityTaskCallOrder = 0;
  auto callbackTwo = createHostFunctionFromLambda(
      [this, &userBlockingPriorityTaskCallOrder](bool /*unused*/) {
        userBlockingPriorityTaskCallOrder = hostFunctionCallCount_;
        return jsi::Value::undefined();
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::UserBlockingPriority, std::move(callbackTwo));

  EXPECT_EQ(lowPriorityTaskCallOrder, 0);
  EXPECT_EQ(userBlockingPriorityTaskCallOrder, 0);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_EQ(lowPriorityTaskCallOrder, 2);
  EXPECT_EQ(userBlockingPriorityTaskCallOrder, 1);
  EXPECT_EQ(stubQueue_->size(), 0);
  EXPECT_EQ(hostFunctionCallCount_, 2);
}

TEST_P(RuntimeSchedulerTest, scheduleTwoTasksWithAllPriorities) {
  uint idlePriorityTaskCallOrder = 0;
  auto idlePriTask = createHostFunctionFromLambda(
      [this, &idlePriorityTaskCallOrder](bool /*unused*/) {
        idlePriorityTaskCallOrder = hostFunctionCallCount_;
        return jsi::Value::undefined();
      });

  uint lowPriorityTaskCallOrder = 0;
  auto lowPriTask = createHostFunctionFromLambda(
      [this, &lowPriorityTaskCallOrder](bool /*unused*/) {
        lowPriorityTaskCallOrder = hostFunctionCallCount_;
        return jsi::Value::undefined();
      });

  uint normalPriorityTaskCallOrder = 0;
  auto normalPriTask = createHostFunctionFromLambda(
      [this, &normalPriorityTaskCallOrder](bool /*unused*/) {
        normalPriorityTaskCallOrder = hostFunctionCallCount_;
        return jsi::Value::undefined();
      });

  uint userBlockingPriorityTaskCallOrder = 0;
  auto userBlockingPriTask = createHostFunctionFromLambda(
      [this, &userBlockingPriorityTaskCallOrder](bool /*unused*/) {
        userBlockingPriorityTaskCallOrder = hostFunctionCallCount_;
        return jsi::Value::undefined();
      });

  uint immediatePriorityTaskCallOrder = 0;
  auto immediatePriTask = createHostFunctionFromLambda(
      [this, &immediatePriorityTaskCallOrder](bool /*unused*/) {
        immediatePriorityTaskCallOrder = hostFunctionCallCount_;
        return jsi::Value::undefined();
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::IdlePriority, std::move(idlePriTask));
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::LowPriority, std::move(lowPriTask));
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(normalPriTask));
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::UserBlockingPriority, std::move(userBlockingPriTask));
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::ImmediatePriority, std::move(immediatePriTask));

  EXPECT_EQ(idlePriorityTaskCallOrder, 0);
  EXPECT_EQ(lowPriorityTaskCallOrder, 0);
  EXPECT_EQ(normalPriorityTaskCallOrder, 0);
  EXPECT_EQ(userBlockingPriorityTaskCallOrder, 0);
  EXPECT_EQ(immediatePriorityTaskCallOrder, 0);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_EQ(idlePriorityTaskCallOrder, 5);
  EXPECT_EQ(lowPriorityTaskCallOrder, 4);
  EXPECT_EQ(normalPriorityTaskCallOrder, 3);
  EXPECT_EQ(userBlockingPriorityTaskCallOrder, 2);
  EXPECT_EQ(immediatePriorityTaskCallOrder, 1);
  EXPECT_EQ(stubQueue_->size(), 0);
  EXPECT_EQ(hostFunctionCallCount_, 5);
}

TEST_P(RuntimeSchedulerTest, cancelTask) {
  bool didRunTask = false;
  auto callback = createHostFunctionFromLambda([&didRunTask](bool /*unused*/) {
    didRunTask = true;
    return jsi::Value::undefined();
  });

  auto task = runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callback));

  EXPECT_FALSE(didRunTask);
  EXPECT_EQ(stubQueue_->size(), 1);

  runtimeScheduler_->cancelTask(*task);

  stubQueue_->tick();

  EXPECT_FALSE(didRunTask);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, continuationTask) {
  bool didRunTask = false;
  bool didContinuationTask = false;

  auto callback = createHostFunctionFromLambda([&](bool /*unused*/) {
    didRunTask = true;
    return jsi::Function::createFromHostFunction(
        *runtime_,
        jsi::PropNameID::forUtf8(*runtime_, ""),
        1,
        [&](jsi::Runtime& /*runtime*/,
            const jsi::Value& /*unused*/,
            const jsi::Value* /*arguments*/,
            size_t /*unused*/) noexcept -> jsi::Value {
          didContinuationTask = true;
          return jsi::Value::undefined();
        });
  });

  auto task = runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callback));

  EXPECT_FALSE(didRunTask);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_TRUE(didRunTask);
  EXPECT_TRUE(didContinuationTask);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, getCurrentPriorityLevel) {
  auto callback =
      createHostFunctionFromLambda([this](bool /*didUserCallbackTimeout*/) {
        EXPECT_EQ(
            runtimeScheduler_->getCurrentPriorityLevel(),
            SchedulerPriority::ImmediatePriority);
        return jsi::Value::undefined();
      });

  EXPECT_EQ(
      runtimeScheduler_->getCurrentPriorityLevel(),
      SchedulerPriority::NormalPriority);

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::ImmediatePriority, std::move(callback));

  stubQueue_->tick();

  EXPECT_EQ(
      runtimeScheduler_->getCurrentPriorityLevel(),
      SchedulerPriority::NormalPriority);

  callback =
      createHostFunctionFromLambda([this](bool /*didUserCallbackTimeout*/) {
        EXPECT_EQ(
            runtimeScheduler_->getCurrentPriorityLevel(),
            SchedulerPriority::IdlePriority);
        return jsi::Value::undefined();
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::IdlePriority, std::move(callback));

  stubQueue_->tick();

  EXPECT_EQ(
      runtimeScheduler_->getCurrentPriorityLevel(),
      SchedulerPriority::NormalPriority);
}

TEST_P(RuntimeSchedulerTest, scheduleWorkWithYielding) {
  bool wasCalled = false;
  runtimeScheduler_->scheduleWork(
      [&](const jsi::Runtime& /*unused*/) { wasCalled = true; });

  EXPECT_FALSE(wasCalled);

  EXPECT_TRUE(runtimeScheduler_->getShouldYield());

  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_TRUE(wasCalled);
  EXPECT_FALSE(runtimeScheduler_->getShouldYield());
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, normalTaskYieldsToPlatformEvent) {
  // Only for legacy runtime scheduler
  if (GetParam()) {
    return;
  }

  bool didRunJavaScriptTask = false;
  bool didRunPlatformWork = false;

  auto callback = createHostFunctionFromLambda([&](bool /*unused*/) {
    didRunJavaScriptTask = true;
    EXPECT_TRUE(didRunPlatformWork);
    return jsi::Value::undefined();
  });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callback));

  runtimeScheduler_->scheduleWork([&](const jsi::Runtime& /*unused*/) {
    didRunPlatformWork = true;
    EXPECT_FALSE(didRunJavaScriptTask);
    EXPECT_FALSE(runtimeScheduler_->getShouldYield());
  });

  EXPECT_TRUE(runtimeScheduler_->getShouldYield());
  EXPECT_EQ(stubQueue_->size(), 2);

  stubQueue_->flush();

  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, expiredTaskDoesntYieldToPlatformEvent) {
  // Only for legacy runtime scheduler
  if (GetParam()) {
    return;
  }

  bool didRunJavaScriptTask = false;
  bool didRunPlatformWork = false;

  auto callback = createHostFunctionFromLambda([&](bool /*unused*/) {
    didRunJavaScriptTask = true;
    EXPECT_FALSE(didRunPlatformWork);
    return jsi::Value::undefined();
  });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callback));

  runtimeScheduler_->scheduleWork([&](const jsi::Runtime& /*unused*/) {
    didRunPlatformWork = true;
    EXPECT_TRUE(didRunJavaScriptTask);
  });

  EXPECT_TRUE(runtimeScheduler_->getShouldYield());
  EXPECT_EQ(stubQueue_->size(), 2);

  stubClock_->advanceTimeBy(HighResDuration::fromChrono(6s));

  stubQueue_->flush();

  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, immediateTaskDoesntYieldToPlatformEvent) {
  // Only for legacy runtime scheduler
  if (GetParam()) {
    return;
  }

  bool didRunJavaScriptTask = false;
  bool didRunPlatformWork = false;

  auto callback = createHostFunctionFromLambda([&](bool /*unused*/) {
    didRunJavaScriptTask = true;
    EXPECT_FALSE(didRunPlatformWork);
    return jsi::Value::undefined();
  });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::ImmediatePriority, std::move(callback));

  runtimeScheduler_->scheduleWork([&](const jsi::Runtime& /*unused*/) {
    didRunPlatformWork = true;
    EXPECT_TRUE(didRunJavaScriptTask);
  });

  EXPECT_TRUE(runtimeScheduler_->getShouldYield());
  EXPECT_EQ(stubQueue_->size(), 2);

  stubQueue_->flush();

  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, scheduleTaskWithYielding) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  bool wasCalled = false;
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority,
      [&](const jsi::Runtime& /*unused*/) { wasCalled = true; });

  EXPECT_FALSE(wasCalled);

  EXPECT_TRUE(runtimeScheduler_->getShouldYield());

  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_TRUE(wasCalled);
  EXPECT_FALSE(runtimeScheduler_->getShouldYield());
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, normalTaskYieldsToSynchronousAccess) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  uint syncTaskExecutionCount = 0;
  uint normalTaskExecutionCount = 0;

  std::binary_semaphore signalTaskToSync{0};

  // No tasks scheduled, not yielding necessary.
  EXPECT_FALSE(runtimeScheduler_->getShouldYield());

  std::thread t1([this, &signalTaskToSync, &syncTaskExecutionCount]() {
    // Wait for the normal task to start executing
    signalTaskToSync.acquire();

    runtimeScheduler_->executeNowOnTheSameThread(
        [&syncTaskExecutionCount](jsi::Runtime& /*runtime*/) {
          syncTaskExecutionCount++;
        });
  });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority,
      [this, &normalTaskExecutionCount, &signalTaskToSync](
          jsi::Runtime& /*unused*/) {
        // Notify the "main" thread that it should request sync access.
        signalTaskToSync.release();

        // Wait for the sync access to request yielding
        while (!runtimeScheduler_->getShouldYield()) {
          // This is just to avoid the loop to take significant CPU while
          // waiting for the yield request.
          std::chrono::duration<int, std::milli> timespan(10);
          std::this_thread::sleep_for(timespan);
        }

        normalTaskExecutionCount++;
      });

  EXPECT_EQ(normalTaskExecutionCount, 0);
  EXPECT_EQ(syncTaskExecutionCount, 0);
  EXPECT_TRUE(runtimeScheduler_->getShouldYield());
  // Only the normal task has been scheduled at this point.
  EXPECT_EQ(stubQueue_->size(), 1);

  // This will start executing the normal task, which will unblock the thread
  // that will request sync access
  stubQueue_->tick();

  // The normal task yielded to the synchronous access, which is now waiting
  // to execute
  EXPECT_EQ(normalTaskExecutionCount, 1);
  EXPECT_EQ(syncTaskExecutionCount, 0);
  EXPECT_TRUE(runtimeScheduler_->getShouldYield());
  EXPECT_EQ(stubQueue_->size(), 1);

  // Execute the synchronous access and wait for completion
  stubQueue_->tick();
  t1.join();

  EXPECT_EQ(syncTaskExecutionCount, 1);
  EXPECT_EQ(normalTaskExecutionCount, 1); // It hasn't executed again
  EXPECT_FALSE(runtimeScheduler_->getShouldYield());
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, normalTaskYieldsToSynchronousAccessAndResumes) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  uint syncTaskExecutionCount = 0;
  uint normalTaskExecutionCount = 0;

  std::binary_semaphore signalTaskToSync{0};

  // Scheduling normal priority task.
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority,
      [&normalTaskExecutionCount](jsi::Runtime& /*unused*/) {
        normalTaskExecutionCount++;
      });

  // Only the normal task has been scheduled at this point.
  EXPECT_EQ(stubQueue_->size(), 1);

  // Scheduling sync task.
  std::thread t1([this, &syncTaskExecutionCount, &signalTaskToSync]() {
    signalTaskToSync.release();
    runtimeScheduler_->executeNowOnTheSameThread(
        [&syncTaskExecutionCount](jsi::Runtime& /*runtime*/) {
          syncTaskExecutionCount++;
        });
  });

  signalTaskToSync.acquire();

  // Wait until both tasks (the work item and synchronous access request)
  // are queued before proceeding with test assertions. Without this wait,
  // the test would be flaky in a multithreaded environment.
  stubQueue_->waitForTasks(2);

  // Normal priority task immediately yield in favour of the sync task.
  stubQueue_->tick();

  EXPECT_EQ(stubQueue_->size(), 1);
  EXPECT_EQ(normalTaskExecutionCount, 0);
  EXPECT_EQ(syncTaskExecutionCount, 0);

  // Execute sync task.
  stubQueue_->tick();
  t1.join();

  // After executing sync task, event loop resumes normal operation and normal
  // priority task is scheduled.
  EXPECT_EQ(stubQueue_->size(), 1);
  EXPECT_EQ(syncTaskExecutionCount, 1);
  EXPECT_EQ(normalTaskExecutionCount, 0);

  // Execute follow up normal priority task.
  stubQueue_->tick();

  EXPECT_EQ(stubQueue_->size(), 0);
  EXPECT_EQ(syncTaskExecutionCount, 1);
  EXPECT_EQ(normalTaskExecutionCount, 1);
}

TEST_P(RuntimeSchedulerTest, immediateTaskYieldsToSynchronousAccess) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  uint syncTaskExecutionCount = 0;
  uint normalTaskExecutionCount = 0;

  std::binary_semaphore signalTaskToSync{0};

  // No tasks scheduled, not yielding necessary.
  EXPECT_FALSE(runtimeScheduler_->getShouldYield());

  std::thread t1([this, &signalTaskToSync, &syncTaskExecutionCount]() {
    // Wait for the normal task to start executing
    signalTaskToSync.acquire();

    runtimeScheduler_->executeNowOnTheSameThread(
        [&syncTaskExecutionCount](jsi::Runtime& /*runtime*/) {
          syncTaskExecutionCount++;
        });
  });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::ImmediatePriority,
      [this, &normalTaskExecutionCount, &signalTaskToSync](
          jsi::Runtime& /*unused*/) {
        // Notify the "main" thread that it should request sync access.
        signalTaskToSync.release();

        // Wait for the sync access to request yielding
        while (!runtimeScheduler_->getShouldYield()) {
          // This is just to avoid the loop to take significant CPU while
          // waiting for the yield request.
          std::chrono::duration<int, std::milli> timespan(10);
          std::this_thread::sleep_for(timespan);
        }

        normalTaskExecutionCount++;
      });

  EXPECT_EQ(normalTaskExecutionCount, 0);
  EXPECT_EQ(syncTaskExecutionCount, 0);
  EXPECT_TRUE(runtimeScheduler_->getShouldYield());
  // Only the normal task has been scheduled at this point.
  EXPECT_EQ(stubQueue_->size(), 1);

  // This will start executing the normal task, which will unblock the thread
  // that will request sync access
  stubQueue_->tick();

  // The normal task yielded to the synchronous access, which is now waiting
  // to execute
  EXPECT_EQ(normalTaskExecutionCount, 1);
  EXPECT_EQ(syncTaskExecutionCount, 0);
  EXPECT_TRUE(runtimeScheduler_->getShouldYield());
  EXPECT_EQ(stubQueue_->size(), 1);

  // Execute the synchronous access and wait for completion
  stubQueue_->tick();
  t1.join();

  EXPECT_EQ(syncTaskExecutionCount, 1);
  EXPECT_EQ(normalTaskExecutionCount, 1); // It hasn't executed again
  EXPECT_FALSE(runtimeScheduler_->getShouldYield());
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, scheduleTaskFromTask) {
  bool didRunFirstTask = false;
  bool didRunSecondTask = false;
  auto firstCallback = createHostFunctionFromLambda(
      [this, &didRunFirstTask, &didRunSecondTask](bool didUserCallbackTimeout) {
        didRunFirstTask = true;
        EXPECT_FALSE(didUserCallbackTimeout);

        auto secondCallback = createHostFunctionFromLambda(
            [&didRunSecondTask](bool didUserCallbackTimeout) {
              didRunSecondTask = true;
              EXPECT_TRUE(didUserCallbackTimeout);
              return jsi::Value::undefined();
            });

        runtimeScheduler_->scheduleTask(
            SchedulerPriority::ImmediatePriority, std::move(secondCallback));
        return jsi::Value::undefined();
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(firstCallback));

  EXPECT_FALSE(didRunFirstTask);
  EXPECT_FALSE(didRunSecondTask);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_TRUE(didRunFirstTask);
  EXPECT_TRUE(didRunSecondTask);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, handlingError) {
  bool didRunTask = false;
  auto firstCallback = createHostFunctionFromLambda(
      [this, &didRunTask](bool /*unused*/) -> jsi::Value {
        didRunTask = true;
        throw jsi::JSError(*runtime_, "Test error");
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(firstCallback));

  EXPECT_FALSE(didRunTask);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_TRUE(didRunTask);
  EXPECT_EQ(stubQueue_->size(), 0);
  EXPECT_EQ(stubErrorUtils_->getReportFatalCallCount(), 1);
}

TEST_P(RuntimeSchedulerTest, clearsQueuesOnError) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  bool didRunThrowingTask = false;
  bool didRunQueuedTask = false;
  bool didRunRenderingUpdate = false;

  auto throwingCallback =
      createHostFunctionFromLambda([&](bool /*unused*/) -> jsi::Value {
        didRunThrowingTask = true;
        runtimeScheduler_->scheduleRenderingUpdate(
            0, [&]() { didRunRenderingUpdate = true; });
        throw jsi::JSError(*runtime_, "Test error");
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::ImmediatePriority, std::move(throwingCallback));
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::LowPriority,
      [&](jsi::Runtime& /*runtime*/) { didRunQueuedTask = true; });

  EXPECT_FALSE(didRunThrowingTask);
  EXPECT_FALSE(didRunQueuedTask);
  EXPECT_FALSE(didRunRenderingUpdate);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_TRUE(didRunThrowingTask);
  EXPECT_FALSE(didRunQueuedTask);
  EXPECT_FALSE(didRunRenderingUpdate);
  EXPECT_EQ(stubQueue_->size(), 0);
  EXPECT_EQ(stubErrorUtils_->getReportFatalCallCount(), 1);
}

TEST_P(RuntimeSchedulerTest, clearsQueuesOnErrorInMicrotask) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  bool didRunQueuedTask = false;
  bool didRunRenderingUpdate = false;

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::ImmediatePriority, [&](jsi::Runtime& runtime) {
        runtimeScheduler_->scheduleRenderingUpdate(
            0, [&]() { didRunRenderingUpdate = true; });
        runtime.queueMicrotask(
            jsi::Function::createFromHostFunction(
                runtime,
                jsi::PropNameID::forUtf8(runtime, "microtask"),
                0,
                [](jsi::Runtime& runtime,
                   const jsi::Value& /*thisValue*/,
                   const jsi::Value* /*arguments*/,
                   size_t /*count*/) -> jsi::Value {
                  throw jsi::JSError(runtime, "Test error");
                }));
      });
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::LowPriority,
      [&](jsi::Runtime& /*runtime*/) { didRunQueuedTask = true; });

  stubQueue_->tick();

  // An error in a task's microtask clears the queues, as an error in the task
  // itself does.
  EXPECT_FALSE(didRunQueuedTask);
  EXPECT_FALSE(didRunRenderingUpdate);
  EXPECT_EQ(stubQueue_->size(), 0);
  EXPECT_EQ(stubErrorUtils_->getReportFatalCallCount(), 1);
}

TEST_P(RuntimeSchedulerTest, clearQueuesAllowsTaskDestructorsToScheduleTasks) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  bool didRunScheduledFromDestructor = false;

  auto scheduleTask = [&]() {
    runtimeScheduler_->scheduleTask(
        SchedulerPriority::NormalPriority, [&](jsi::Runtime& /*runtime*/) {
          didRunScheduledFromDestructor = true;
        });
  };
  // Schedules a task when it is destroyed.
  auto scheduleOnDestroy =
      std::make_shared<OnScopeExit<decltype(scheduleTask)>>(
          std::move(scheduleTask));

  auto throwingCallback =
      createHostFunctionFromLambda([&](bool /*unused*/) -> jsi::Value {
        throw jsi::JSError(*runtime_, "Test error");
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::ImmediatePriority, std::move(throwingCallback));
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::LowPriority,
      [scheduleOnDestroy =
           std::move(scheduleOnDestroy)](jsi::Runtime& /*runtime*/) {});

  EXPECT_EQ(stubQueue_->size(), 1);

  // The throwing task clears the queues, which destroys the low priority task
  // and runs its capture's destructor. That must not deadlock, and the task it
  // schedules must still run.
  stubQueue_->tick();

  EXPECT_TRUE(didRunScheduledFromDestructor);
  EXPECT_EQ(stubErrorUtils_->getReportFatalCallCount(), 1);
}

TEST_P(RuntimeSchedulerTest, basicSameThreadExecution) {
  bool didRunSynchronousTask = false;
  std::thread t1([this, &didRunSynchronousTask]() {
    runtimeScheduler_->executeNowOnTheSameThread(
        [&didRunSynchronousTask](jsi::Runtime& /*rt*/) {
          didRunSynchronousTask = true;
        });
  });

  auto hasTask = stubQueue_->waitForTask();

  EXPECT_TRUE(hasTask);
  EXPECT_FALSE(didRunSynchronousTask);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  t1.join();

  EXPECT_TRUE(didRunSynchronousTask);
}

// Mirror of `basicSameThreadExecution` for the production call pattern: the
// caller is the UI thread (XCTest test methods run on the main NSThread on
// Apple), so `executeNowOnTheSameThread` routes through the coordinator path
// in `executeSynchronouslyOnSameThread_CAN_DEADLOCK`. The off-main `driver`
// thread drives the stub queue ("JS thread") so the main thread can wake up.
TEST_P(RuntimeSchedulerTest, basicUIThreadExecution) {
  bool didRunSynchronousTask = false;

  std::thread driver([this]() {
    stubQueue_->waitForTask();
    stubQueue_->tick();
  });

  runtimeScheduler_->executeNowOnTheSameThread(
      [&didRunSynchronousTask](jsi::Runtime& /*rt*/) {
        didRunSynchronousTask = true;
      });

  driver.join();

  EXPECT_TRUE(didRunSynchronousTask);
}

TEST_P(RuntimeSchedulerTest, sameThreadTaskCreatesImmediatePriorityTask) {
  bool didRunSynchronousTask = false;
  bool didRunSubsequentTask = false;
  std::thread t1([this, &didRunSynchronousTask, &didRunSubsequentTask]() {
    runtimeScheduler_->executeNowOnTheSameThread(
        [this, &didRunSynchronousTask, &didRunSubsequentTask](
            jsi::Runtime& /*runtime*/) {
          didRunSynchronousTask = true;

          auto callback = createHostFunctionFromLambda(
              [&didRunSubsequentTask](bool didUserCallbackTimeout) {
                didRunSubsequentTask = true;
                EXPECT_TRUE(didUserCallbackTimeout);
                return jsi::Value::undefined();
              });

          runtimeScheduler_->scheduleTask(
              SchedulerPriority::ImmediatePriority, std::move(callback));

          EXPECT_FALSE(didRunSubsequentTask);
        });
  });

  auto hasTask = stubQueue_->waitForTask();

  EXPECT_TRUE(hasTask);
  EXPECT_FALSE(didRunSynchronousTask);
  EXPECT_FALSE(didRunSubsequentTask);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  t1.join();

  EXPECT_TRUE(didRunSynchronousTask);
  EXPECT_FALSE(didRunSubsequentTask);

  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_TRUE(didRunSubsequentTask);

  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, syncAccessReentryProtection) {
  bool didRunFirstSyncTask = false;
  bool didRunSecondSyncTask = false;
  std::thread t1([this, &didRunFirstSyncTask, &didRunSecondSyncTask]() {
    runtimeScheduler_->executeNowOnTheSameThread(
        [this, &didRunFirstSyncTask, &didRunSecondSyncTask](
            jsi::Runtime& /*runtime*/) {
          didRunFirstSyncTask = true;
          runtimeScheduler_->executeNowOnTheSameThread(
              [&didRunSecondSyncTask](jsi::Runtime& /*runtime*/) {
                EXPECT_FALSE(didRunSecondSyncTask);
                didRunSecondSyncTask = true;
              });

          EXPECT_TRUE(didRunSecondSyncTask);
        });
  });

  auto hasTask = stubQueue_->waitForTask();

  EXPECT_TRUE(hasTask);
  EXPECT_FALSE(didRunFirstSyncTask);
  EXPECT_FALSE(didRunSecondSyncTask);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();
  t1.join();

  if (GetParam()) {
    EXPECT_EQ(stubQueue_->size(), 0);
  } else {
    // The legacy RuntimeScheduler always schedules a task and within the task
    // it checks if the task queue is empty. Unlike the modern RuntimeScheduler,
    // which bails out before scheduling a task.
    EXPECT_EQ(stubQueue_->size(), 1);
  }

  EXPECT_TRUE(didRunFirstSyncTask);
  EXPECT_TRUE(didRunSecondSyncTask);
  EXPECT_FALSE(runtimeScheduler_->getShouldYield());
}

TEST_P(RuntimeSchedulerTest, sameThreadTaskCreatesLowPriorityTask) {
  bool didRunSynchronousTask = false;
  bool didRunSubsequentTask = false;
  std::thread t1([this, &didRunSynchronousTask, &didRunSubsequentTask]() {
    runtimeScheduler_->executeNowOnTheSameThread(
        [this, &didRunSynchronousTask, &didRunSubsequentTask](
            jsi::Runtime& /*runtime*/) {
          didRunSynchronousTask = true;

          auto callback = createHostFunctionFromLambda(
              [&didRunSubsequentTask](bool didUserCallbackTimeout) {
                didRunSubsequentTask = true;
                EXPECT_FALSE(didUserCallbackTimeout);
                return jsi::Value::undefined();
              });

          runtimeScheduler_->scheduleTask(
              SchedulerPriority::LowPriority, std::move(callback));

          EXPECT_FALSE(didRunSubsequentTask);
        });
  });

  auto hasTask = stubQueue_->waitForTask();

  EXPECT_TRUE(hasTask);
  EXPECT_FALSE(didRunSynchronousTask);
  EXPECT_FALSE(didRunSubsequentTask);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  t1.join();

  EXPECT_TRUE(didRunSynchronousTask);
  EXPECT_FALSE(didRunSubsequentTask);

  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_TRUE(didRunSubsequentTask);

  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, legacyTwoThreadsRequestAccessToTheRuntime) {
  // Only for legacy runtime scheduler
  if (GetParam()) {
    return;
  }

  bool didRunSynchronousTask = false;
  bool didRunWork = false;

  runtimeScheduler_->scheduleWork(
      [&didRunWork](jsi::Runtime& /*unused*/) { didRunWork = true; });

  std::thread t1([this, &didRunSynchronousTask]() {
    runtimeScheduler_->executeNowOnTheSameThread(
        [&didRunSynchronousTask](jsi::Runtime& /*runtime*/) {
          didRunSynchronousTask = true;
        });
  });

  auto hasTask = stubQueue_->waitForTasks(2);

  EXPECT_TRUE(hasTask);
  EXPECT_FALSE(didRunWork);
  EXPECT_FALSE(didRunSynchronousTask);
  EXPECT_TRUE(runtimeScheduler_->getShouldYield());
  EXPECT_EQ(stubQueue_->size(), 2);

  stubQueue_->tick();

  EXPECT_TRUE(didRunWork);
  EXPECT_FALSE(didRunSynchronousTask);
  EXPECT_TRUE(runtimeScheduler_->getShouldYield());
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  t1.join();

  EXPECT_TRUE(didRunWork);
  EXPECT_TRUE(didRunSynchronousTask);
  EXPECT_FALSE(runtimeScheduler_->getShouldYield());
}

TEST_P(RuntimeSchedulerTest, modernTwoThreadsRequestAccessToTheRuntime) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  std::binary_semaphore signalTask1ToScheduleTask2{0};
  std::binary_semaphore signalTask2ToResumeTask1{0};

  bool didRunSynchronousTask1 = false;
  bool didRunSynchronousTask2 = false;

  std::thread t1([this,
                  &didRunSynchronousTask1,
                  &signalTask1ToScheduleTask2,
                  &signalTask2ToResumeTask1]() {
    runtimeScheduler_->executeNowOnTheSameThread(
        [&didRunSynchronousTask1,
         &signalTask1ToScheduleTask2,
         &signalTask2ToResumeTask1](jsi::Runtime& /*runtime*/) {
          // Notify that the second task can be scheduled.
          signalTask1ToScheduleTask2.release();

          // Wait for the second task to be scheduled before finishing this
          // task
          signalTask2ToResumeTask1.acquire();

          didRunSynchronousTask1 = true;
        });
  });

  std::thread t2([this,
                  &didRunSynchronousTask2,
                  &signalTask1ToScheduleTask2,
                  &signalTask2ToResumeTask1]() {
    // Wait for the first task to start executing before scheduling this one.
    signalTask1ToScheduleTask2.acquire();

    // Notify the first task that it can resume execution.
    // As we can't do this after the task this from thread has been scheduled
    // (because it's synchronous), we can just do a short wait instead in a
    // new thread.
    std::thread t3([&signalTask2ToResumeTask1]() {
      std::chrono::duration<int, std::milli> timespan(50);
      std::this_thread::sleep_for(timespan);
      signalTask2ToResumeTask1.release();
    });

    runtimeScheduler_->executeNowOnTheSameThread(
        [&didRunSynchronousTask2](jsi::Runtime& /*runtime*/) {
          didRunSynchronousTask2 = true;
        });

    t3.join();
  });

  auto hasTask = stubQueue_->waitForTasks(1);

  EXPECT_TRUE(hasTask);
  EXPECT_FALSE(didRunSynchronousTask1);
  EXPECT_FALSE(didRunSynchronousTask2);
  EXPECT_TRUE(runtimeScheduler_->getShouldYield());
  // Only the first task would have been scheduled at this point.
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();
  t1.join();

  EXPECT_TRUE(didRunSynchronousTask1);
  EXPECT_FALSE(didRunSynchronousTask2);
  EXPECT_TRUE(runtimeScheduler_->getShouldYield());
  // Now we've scheduled the second task.
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();
  t2.join();

  EXPECT_TRUE(didRunSynchronousTask1);
  EXPECT_TRUE(didRunSynchronousTask2);
  EXPECT_FALSE(runtimeScheduler_->getShouldYield());
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, errorInTaskShouldNotStopMicrotasks) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  auto microtaskRan = false;
  auto taskRan = false;

  auto callback =
      createHostFunctionFromLambda([&](bool /* unused */) -> jsi::Value {
        taskRan = true;

        auto microtaskCallback = jsi::Function::createFromHostFunction(
            *runtime_,
            jsi::PropNameID::forUtf8(*runtime_, "microtask1"),
            3,
            [&](jsi::Runtime& /*unused*/,
                const jsi::Value& /*unused*/,
                const jsi::Value* /*arguments*/,
                size_t /*unused*/) -> jsi::Value {
              microtaskRan = true;
              return jsi::Value::undefined();
            });

        runtime_->queueMicrotask(microtaskCallback);

        throw jsi::JSError(*runtime_, "Test error");
      });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callback));

  EXPECT_EQ(taskRan, false);
  EXPECT_EQ(microtaskRan, false);
  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  EXPECT_EQ(taskRan, 1);
  EXPECT_EQ(microtaskRan, 1);
  EXPECT_EQ(stubQueue_->size(), 0);
  EXPECT_EQ(stubErrorUtils_->getReportFatalCallCount(), 1);
}

TEST_P(RuntimeSchedulerTest, reportsLongTasks) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  HighResTimeStamp startTime = HighResTimeStamp::now();
  bool didRunTask1 = false;
  stubClock_->setTimePoint(startTime + HighResDuration::fromChrono(10ms));

  auto callback1 = createHostFunctionFromLambda([&](bool /* unused */) {
    didRunTask1 = true;

    stubClock_->advanceTimeBy(HighResDuration::fromChrono(10ms));

    return jsi::Value::undefined();
  });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callback1));

  stubQueue_->tick();

  EXPECT_EQ(didRunTask1, 1);
  EXPECT_EQ(stubQueue_->size(), 0);
  auto pendingEntries = performanceEntryReporter_->getEntries();
  EXPECT_EQ(pendingEntries.size(), 0);

  bool didRunTask2 = false;
  stubClock_->setTimePoint(startTime + HighResDuration::fromChrono(100ms));

  auto callback2 = createHostFunctionFromLambda([&](bool /* unused */) {
    didRunTask2 = true;

    stubClock_->advanceTimeBy(HighResDuration::fromChrono(50ms));

    return jsi::Value::undefined();
  });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callback2));

  stubQueue_->tick();

  EXPECT_EQ(didRunTask2, 1);
  EXPECT_EQ(stubQueue_->size(), 0);
  pendingEntries = performanceEntryReporter_->getEntries();
  EXPECT_EQ(pendingEntries.size(), 1);
  auto entry = pendingEntries[0];
  std::visit(
      [startTime](const auto& entryDetails) {
        EXPECT_EQ(entryDetails.entryType, PerformanceEntryType::LONGTASK);
        EXPECT_EQ(
            entryDetails.startTime.toDOMHighResTimeStamp(),
            startTime.toDOMHighResTimeStamp() + 100);
        EXPECT_EQ(entryDetails.duration, HighResDuration::fromMilliseconds(50));
      },
      entry);
}

TEST_P(RuntimeSchedulerTest, reportsLongTasksWithYielding) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  HighResTimeStamp startTime = HighResTimeStamp::now();
  bool didRunTask1 = false;
  stubClock_->setTimePoint(startTime + HighResDuration::fromChrono(10ms));

  auto callback1 = createHostFunctionFromLambda([&](bool /* unused */) {
    // The task executes for 80ms, but all the interval between getShouldYield
    // are shorter than 50ms
    didRunTask1 = true;

    stubClock_->advanceTimeBy(HighResDuration::fromChrono(20ms));

    runtimeScheduler_->getShouldYield();

    stubClock_->advanceTimeBy(HighResDuration::fromChrono(20ms));

    runtimeScheduler_->getShouldYield();

    stubClock_->advanceTimeBy(HighResDuration::fromChrono(20ms));

    runtimeScheduler_->getShouldYield();

    stubClock_->advanceTimeBy(HighResDuration::fromChrono(20ms));

    return jsi::Value::undefined();
  });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callback1));

  stubQueue_->tick();

  EXPECT_EQ(didRunTask1, 1);
  EXPECT_EQ(stubQueue_->size(), 0);
  auto pendingEntries = performanceEntryReporter_->getEntries();
  EXPECT_EQ(pendingEntries.size(), 0);

  bool didRunTask2 = false;
  stubClock_->setTimePoint(startTime + HighResDuration::fromChrono(100ms));

  auto callback2 = createHostFunctionFromLambda([&](bool /* unused */) {
    // The task executes for 100ms, and one of the intervals is longer than 50.
    didRunTask2 = true;

    stubClock_->advanceTimeBy(HighResDuration::fromChrono(20ms));

    runtimeScheduler_->getShouldYield();

    // Long period!
    stubClock_->advanceTimeBy(HighResDuration::fromChrono(60ms));

    runtimeScheduler_->getShouldYield();

    stubClock_->advanceTimeBy(HighResDuration::fromChrono(20ms));

    runtimeScheduler_->getShouldYield();

    stubClock_->advanceTimeBy(HighResDuration::fromChrono(20ms));

    return jsi::Value::undefined();
  });

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, std::move(callback2));

  stubQueue_->tick();

  EXPECT_EQ(didRunTask2, 1);
  EXPECT_EQ(stubQueue_->size(), 0);
  pendingEntries = performanceEntryReporter_->getEntries();
  EXPECT_EQ(pendingEntries.size(), 1);
  auto entry = pendingEntries[0];
  std::visit(
      [startTime](const auto& entryDetails) {
        EXPECT_EQ(entryDetails.entryType, PerformanceEntryType::LONGTASK);
        EXPECT_EQ(
            entryDetails.startTime.toDOMHighResTimeStamp(),
            startTime.toDOMHighResTimeStamp() + 100);
        EXPECT_EQ(
            entryDetails.duration, HighResDuration::fromMilliseconds(120));
      },
      entry);
}

/*
 * Stub delegates for the "update the rendering" step, used by the resize
 * observer tests below.
 *
 * Records every delivery of resize observations, together with the runtime it
 * was given, so tests can assert *which* runtime reached the delegate (resize
 * observations are broadcast to JS synchronously, so it has to be the runtime
 * the task ran with) and whether deliveries ever nest.
 */
class StubResizeObserverDelegate
    : public RuntimeSchedulerResizeObserverDelegate {
 public:
  void runResizeObservations(
      jsi::Runtime& runtime,
      const std::function<void()>& cleanUpAfterRunningScript) override {
    callCount++;
    lastRuntime = &runtime;

    concurrentInvocationCount++;
    maxConcurrentInvocationCount =
        std::max(maxConcurrentInvocationCount, concurrentInvocationCount);
    // Decrement even if the hook throws, so `maxConcurrentInvocationCount`
    // stays meaningful in the error tests.
    OnScopeExit onExit([this]() { concurrentInvocationCount--; });

    if (onRunResizeObservations != nullptr) {
      onRunResizeObservations(runtime, cleanUpAfterRunningScript);
    }
  }

  uint callCount{0};
  jsi::Runtime* lastRuntime{nullptr};
  uint concurrentInvocationCount{0};
  uint maxConcurrentInvocationCount{0};
  std::function<void(jsi::Runtime&, const std::function<void()>&)>
      onRunResizeObservations{nullptr};
};

class StubDeferredUpdatesDelegate
    : public RuntimeSchedulerDeferredUpdatesDelegate {
 public:
  void commitDeferredUpdates() override {
    callCount++;
    if (onCommitDeferredUpdates != nullptr) {
      onCommitDeferredUpdates();
    }
  }

  uint callCount{0};
  std::function<void()> onCommitDeferredUpdates{nullptr};
};

class StubEventTimingDelegate : public RuntimeSchedulerEventTimingDelegate {
 public:
  void dispatchPendingEventTimingEntries(
      HighResTimeStamp /*taskEndTime*/,
      const std::unordered_set<SurfaceId>&
      /*surfaceIdsWithPendingRenderingUpdates*/) override {
    callCount++;
    if (onDispatchPendingEventTimingEntries != nullptr) {
      onDispatchPendingEventTimingEntries();
    }
  }

  uint callCount{0};
  std::function<void()> onDispatchPendingEventTimingEntries{nullptr};
};

class StubIntersectionObserverDelegate
    : public RuntimeSchedulerIntersectionObserverDelegate {
 public:
  void updateIntersectionObservations(
      const std::unordered_set<SurfaceId>&
      /*surfaceIdsWithPendingRenderingUpdates*/) override {
    callCount++;
    if (onUpdateIntersectionObservations != nullptr) {
      onUpdateIntersectionObservations();
    }
  }

  uint callCount{0};
  std::function<void()> onUpdateIntersectionObservations{nullptr};
};

TEST_P(RuntimeSchedulerTest, resizeObservationsReceiveTheRuntimeOfTheTask) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  StubResizeObserverDelegate resizeObserverDelegate;
  runtimeScheduler_->setResizeObserverDelegate(&resizeObserverDelegate);

  jsi::Runtime* runtimeFromTask = nullptr;
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, [&](jsi::Runtime& runtime) {
        runtimeFromTask = &runtime;
        // Resize observations are part of the "update the rendering" step,
        // which runs after the task.
        EXPECT_EQ(resizeObserverDelegate.callCount, 0);
      });

  EXPECT_EQ(resizeObserverDelegate.callCount, 0);

  stubQueue_->tick();

  EXPECT_EQ(resizeObserverDelegate.callCount, 1);
  EXPECT_EQ(runtimeFromTask, static_cast<jsi::Runtime*>(runtime_.get()));
  // The crux of synchronous delivery: the delegate gets the very same runtime
  // instance the task ran with, so it can call into JS right away.
  EXPECT_EQ(resizeObserverDelegate.lastRuntime, runtimeFromTask);
}

TEST_P(RuntimeSchedulerTest, resizeObservationsRunSynchronouslyWithinTheTick) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  StubResizeObserverDelegate resizeObserverDelegate;
  runtimeScheduler_->setResizeObserverDelegate(&resizeObserverDelegate);

  bool didRunTask = false;
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority,
      [&](jsi::Runtime& /*runtime*/) { didRunTask = true; });

  EXPECT_EQ(stubQueue_->size(), 1);

  stubQueue_->tick();

  // Already delivered when the tick returns.
  EXPECT_TRUE(didRunTask);
  EXPECT_EQ(resizeObserverDelegate.callCount, 1);
  // And not deferred to a task on the JS queue: nothing is left to run.
  EXPECT_EQ(stubQueue_->size(), 0);

  stubQueue_->flush();

  EXPECT_EQ(resizeObserverDelegate.callCount, 1);
}

TEST_P(RuntimeSchedulerTest, updateRenderingStepRunsDelegatesInOrder) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  uint nextOperationPosition = 1;

  uint taskPosition = 0;
  uint eventTimingPosition = 0;
  uint resizeObservationsPosition = 0;
  uint intersectionObservationsPosition = 0;
  uint updateRenderingPosition = 0;

  StubEventTimingDelegate eventTimingDelegate;
  eventTimingDelegate.onDispatchPendingEventTimingEntries = [&]() {
    eventTimingPosition = nextOperationPosition;
    nextOperationPosition++;
  };

  StubResizeObserverDelegate resizeObserverDelegate;
  resizeObserverDelegate.onRunResizeObservations =
      [&](jsi::Runtime& /*runtime*/,
          const std::function<void()>& /*cleanUpAfterRunningScript*/) {
        resizeObservationsPosition = nextOperationPosition;
        nextOperationPosition++;
      };

  StubIntersectionObserverDelegate intersectionObserverDelegate;
  intersectionObserverDelegate.onUpdateIntersectionObservations = [&]() {
    intersectionObservationsPosition = nextOperationPosition;
    nextOperationPosition++;
  };

  runtimeScheduler_->setEventTimingDelegate(&eventTimingDelegate);
  runtimeScheduler_->setResizeObserverDelegate(&resizeObserverDelegate);
  runtimeScheduler_->setIntersectionObserverDelegate(
      &intersectionObserverDelegate);

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, [&](jsi::Runtime& /*runtime*/) {
        taskPosition = nextOperationPosition;
        nextOperationPosition++;

        runtimeScheduler_->scheduleRenderingUpdate(0, [&]() {
          updateRenderingPosition = nextOperationPosition;
          nextOperationPosition++;
        });
      });

  stubQueue_->tick();

  EXPECT_EQ(taskPosition, 1);
  EXPECT_EQ(eventTimingPosition, 2);
  EXPECT_EQ(resizeObservationsPosition, 3);
  EXPECT_EQ(intersectionObservationsPosition, 4);
  EXPECT_EQ(updateRenderingPosition, 5);
}

TEST_P(RuntimeSchedulerTest, resizeObservationsRunWithoutRenderingUpdates) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  StubResizeObserverDelegate resizeObserverDelegate;
  runtimeScheduler_->setResizeObserverDelegate(&resizeObserverDelegate);

  // No task below schedules a rendering update for any surface. Resize
  // observations still run on every tick, which is what makes the initial
  // delivery in `ResizeObserverManager::observe` prompt.
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, [](jsi::Runtime& /*runtime*/) {});

  stubQueue_->tick();

  EXPECT_EQ(resizeObserverDelegate.callCount, 1);
  EXPECT_EQ(stubQueue_->size(), 0);

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, [](jsi::Runtime& /*runtime*/) {});

  stubQueue_->tick();

  EXPECT_EQ(resizeObserverDelegate.callCount, 2);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, resizeObservationsStopAfterDelegateIsUnset) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  StubResizeObserverDelegate resizeObserverDelegate;
  runtimeScheduler_->setResizeObserverDelegate(&resizeObserverDelegate);

  bool didRunFirstTask = false;
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority,
      [&](jsi::Runtime& /*runtime*/) { didRunFirstTask = true; });

  stubQueue_->tick();

  EXPECT_TRUE(didRunFirstTask);
  EXPECT_EQ(resizeObserverDelegate.callCount, 1);

  // This is what happens when the last observer disconnects (or the surface
  // tears down): the scheduler is left without a delegate.
  runtimeScheduler_->setResizeObserverDelegate(nullptr);

  bool didRunSecondTask = false;
  bool didRunRenderingUpdate = false;
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, [&](jsi::Runtime& /*runtime*/) {
        didRunSecondTask = true;
        runtimeScheduler_->scheduleRenderingUpdate(
            0, [&]() { didRunRenderingUpdate = true; });
      });

  stubQueue_->tick();

  EXPECT_TRUE(didRunSecondTask);
  // The rest of the "update the rendering" step is unaffected.
  EXPECT_TRUE(didRunRenderingUpdate);
  EXPECT_EQ(resizeObserverDelegate.callCount, 1);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, resizeObservationsCanUnsetTheDelegateFromWithin) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  StubResizeObserverDelegate resizeObserverDelegate;
  StubIntersectionObserverDelegate intersectionObserverDelegate;

  // A resize callback can disconnect the last observer, which clears the
  // delegate from inside the delivery itself.
  resizeObserverDelegate.onRunResizeObservations =
      [&](jsi::Runtime& /*runtime*/,
          const std::function<void()>& /*cleanUpAfterRunningScript*/) {
        runtimeScheduler_->setResizeObserverDelegate(nullptr);
      };

  runtimeScheduler_->setResizeObserverDelegate(&resizeObserverDelegate);
  runtimeScheduler_->setIntersectionObserverDelegate(
      &intersectionObserverDelegate);

  bool didRunRenderingUpdate = false;
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, [&](jsi::Runtime& /*runtime*/) {
        runtimeScheduler_->scheduleRenderingUpdate(
            0, [&]() { didRunRenderingUpdate = true; });
      });

  stubQueue_->tick();

  EXPECT_EQ(resizeObserverDelegate.callCount, 1);
  // The rest of the step still runs after the delegate went away.
  EXPECT_EQ(intersectionObserverDelegate.callCount, 1);
  EXPECT_TRUE(didRunRenderingUpdate);

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, [](jsi::Runtime& /*runtime*/) {});

  stubQueue_->tick();

  EXPECT_EQ(resizeObserverDelegate.callCount, 1);
  EXPECT_EQ(intersectionObserverDelegate.callCount, 2);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, resizeObservationsSchedulingWorkDoesNotReenter) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  StubResizeObserverDelegate resizeObserverDelegate;
  runtimeScheduler_->setResizeObserverDelegate(&resizeObserverDelegate);

  uint nextOperationPosition = 1;

  uint firstResizeObservationsPosition = 0;
  uint renderingUpdateFromObservationsPosition = 0;
  uint taskFromObservationsPosition = 0;
  uint secondResizeObservationsPosition = 0;

  // Simulates a JS resize callback that commits and schedules more work.
  resizeObserverDelegate.onRunResizeObservations =
      [&](jsi::Runtime& /*runtime*/,
          const std::function<void()>& /*cleanUpAfterRunningScript*/) {
        EXPECT_EQ(resizeObserverDelegate.concurrentInvocationCount, 1);

        if (resizeObserverDelegate.callCount > 1) {
          secondResizeObservationsPosition = nextOperationPosition;
          nextOperationPosition++;
          return;
        }

        firstResizeObservationsPosition = nextOperationPosition;
        nextOperationPosition++;

        runtimeScheduler_->scheduleRenderingUpdate(0, [&]() {
          renderingUpdateFromObservationsPosition = nextOperationPosition;
          nextOperationPosition++;
        });

        runtimeScheduler_->scheduleTask(
            SchedulerPriority::NormalPriority, [&](jsi::Runtime& /*runtime*/) {
              taskFromObservationsPosition = nextOperationPosition;
              nextOperationPosition++;
            });
      };

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, [](jsi::Runtime& /*runtime*/) {});

  stubQueue_->tick();

  // The task scheduled from the observations runs as another tick of the event
  // loop that is already running, so it neither hangs nor needs another trip
  // through the JS queue.
  EXPECT_EQ(resizeObserverDelegate.callCount, 2);
  EXPECT_EQ(resizeObserverDelegate.maxConcurrentInvocationCount, 1);
  EXPECT_EQ(stubQueue_->size(), 0);

  EXPECT_EQ(firstResizeObservationsPosition, 1);
  // A rendering update scheduled from the observations is flushed by the same
  // "update the rendering" step, because it runs before the pending updates.
  EXPECT_EQ(renderingUpdateFromObservationsPosition, 2);
  // The task, on the other hand, is a new tick: it runs after the current
  // "update the rendering" step is done, and gets its own observations
  // afterwards. Not nested in the first one.
  EXPECT_EQ(taskFromObservationsPosition, 3);
  EXPECT_EQ(secondResizeObservationsPosition, 4);
}

TEST_P(RuntimeSchedulerTest, errorInResizeObservationsDoesNotStopUpdate) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  StubResizeObserverDelegate resizeObserverDelegate;
  resizeObserverDelegate.onRunResizeObservations =
      [](jsi::Runtime& runtime,
         const std::function<void()>& /*cleanUpAfterRunningScript*/) {
        throw jsi::JSError(runtime, "Test error");
      };

  StubIntersectionObserverDelegate intersectionObserverDelegate;

  runtimeScheduler_->setResizeObserverDelegate(&resizeObserverDelegate);
  runtimeScheduler_->setIntersectionObserverDelegate(
      &intersectionObserverDelegate);

  bool didRunRenderingUpdate = false;
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, [&](jsi::Runtime& /*runtime*/) {
        runtimeScheduler_->scheduleRenderingUpdate(
            0, [&]() { didRunRenderingUpdate = true; });
      });

  stubQueue_->tick();

  // Delivering observations to JS synchronously happens outside the error
  // boundary of the task, so the step handles the error itself and carries on.
  // In particular the error must not be routed through `handleTaskError`:
  // that clears the pending rendering updates this same step is about to
  // drain, and `didRunRenderingUpdate` below would be false.
  EXPECT_EQ(stubErrorUtils_->getReportFatalCallCount(), 1);
  EXPECT_EQ(resizeObserverDelegate.callCount, 1);
  EXPECT_EQ(intersectionObserverDelegate.callCount, 1);
  EXPECT_TRUE(didRunRenderingUpdate);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(
    RuntimeSchedulerTest,
    resizeObservationsCleanUpRunsMicrotasksBeforeRenderingUpdates) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  uint nextOperationPosition = 1;
  uint microtaskPosition = 0;
  uint updateRenderingPosition = 0;

  StubResizeObserverDelegate resizeObserverDelegate;
  resizeObserverDelegate.onRunResizeObservations =
      [&](jsi::Runtime& runtime,
          const std::function<void()>& cleanUpAfterRunningScript) {
        runtime.queueMicrotask(
            jsi::Function::createFromHostFunction(
                runtime,
                jsi::PropNameID::forUtf8(runtime, "microtask"),
                0,
                [&](jsi::Runtime& /*runtime*/,
                    const jsi::Value& /*thisValue*/,
                    const jsi::Value* /*arguments*/,
                    size_t /*count*/) -> jsi::Value {
                  microtaskPosition = nextOperationPosition;
                  nextOperationPosition++;
                  return jsi::Value::undefined();
                }));

        cleanUpAfterRunningScript();

        // The microtask a callback queues runs as part of the clean-up, not in
        // a later task.
        EXPECT_EQ(microtaskPosition, 1);
      };
  runtimeScheduler_->setResizeObserverDelegate(&resizeObserverDelegate);

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, [&](jsi::Runtime& /*runtime*/) {
        runtimeScheduler_->scheduleRenderingUpdate(0, [&]() {
          updateRenderingPosition = nextOperationPosition;
          nextOperationPosition++;
        });
      });

  stubQueue_->tick();

  EXPECT_EQ(microtaskPosition, 1);
  EXPECT_EQ(updateRenderingPosition, 2);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(
    RuntimeSchedulerTest,
    errorInResizeObservationsCleanUpDoesNotStopUpdate) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  bool didRunLaterMicrotask = false;
  StubResizeObserverDelegate resizeObserverDelegate;
  resizeObserverDelegate.onRunResizeObservations =
      [&](jsi::Runtime& runtime,
          const std::function<void()>& cleanUpAfterRunningScript) {
        runtime.queueMicrotask(
            jsi::Function::createFromHostFunction(
                runtime,
                jsi::PropNameID::forUtf8(runtime, "throwingMicrotask"),
                0,
                [](jsi::Runtime& runtime,
                   const jsi::Value& /*thisValue*/,
                   const jsi::Value* /*arguments*/,
                   size_t /*count*/) -> jsi::Value {
                  throw jsi::JSError(runtime, "Test error");
                }));
        runtime.queueMicrotask(
            jsi::Function::createFromHostFunction(
                runtime,
                jsi::PropNameID::forUtf8(runtime, "laterMicrotask"),
                0,
                [&](jsi::Runtime& /*runtime*/,
                    const jsi::Value& /*thisValue*/,
                    const jsi::Value* /*arguments*/,
                    size_t /*count*/) -> jsi::Value {
                  didRunLaterMicrotask = true;
                  return jsi::Value::undefined();
                }));

        cleanUpAfterRunningScript();

        // The error stays inside the clean-up, which goes on to run the other
        // microtasks.
        EXPECT_TRUE(didRunLaterMicrotask);
      };
  runtimeScheduler_->setResizeObserverDelegate(&resizeObserverDelegate);

  bool didRunRenderingUpdate = false;
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, [&](jsi::Runtime& /*runtime*/) {
        runtimeScheduler_->scheduleRenderingUpdate(
            0, [&]() { didRunRenderingUpdate = true; });
      });

  stubQueue_->tick();

  // As with an error in the observations themselves, the error is reported
  // without clearing the rendering updates this step is about to drain.
  EXPECT_EQ(stubErrorUtils_->getReportFatalCallCount(), 1);
  EXPECT_TRUE(didRunRenderingUpdate);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, resizeObserverDelegateIsIgnoredInLegacyScheduler) {
  // Only for the legacy scheduler, which has no "update the rendering" step.
  if (GetParam()) {
    return;
  }

  StubResizeObserverDelegate resizeObserverDelegate;
  runtimeScheduler_->setResizeObserverDelegate(&resizeObserverDelegate);

  bool didRunTask = false;
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority,
      [&](jsi::Runtime& /*runtime*/) { didRunTask = true; });

  stubQueue_->tick();

  EXPECT_TRUE(didRunTask);
  EXPECT_EQ(resizeObserverDelegate.callCount, 0);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, deferredUpdatesAreCommittedAfterRunningScript) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  uint nextOperationPosition = 1;
  uint taskPosition = 0;
  uint taskMicrotaskPosition = 0;
  uint observationsPosition = 0;
  uint observationsMicrotaskPosition = 0;
  uint updateRenderingPosition = 0;
  std::vector<uint> commitPositions;

  auto queueMicrotask = [&](jsi::Runtime& runtime, uint& position) {
    runtime.queueMicrotask(
        jsi::Function::createFromHostFunction(
            runtime,
            jsi::PropNameID::forUtf8(runtime, "microtask"),
            0,
            [&](jsi::Runtime& /*runtime*/,
                const jsi::Value& /*thisValue*/,
                const jsi::Value* /*arguments*/,
                size_t /*count*/) -> jsi::Value {
              position = nextOperationPosition;
              nextOperationPosition++;
              return jsi::Value::undefined();
            }));
  };

  StubDeferredUpdatesDelegate deferredUpdatesDelegate;
  deferredUpdatesDelegate.onCommitDeferredUpdates = [&]() {
    commitPositions.push_back(nextOperationPosition);
    nextOperationPosition++;
  };
  runtimeScheduler_->setDeferredUpdatesDelegate(&deferredUpdatesDelegate);

  StubResizeObserverDelegate resizeObserverDelegate;
  resizeObserverDelegate.onRunResizeObservations =
      [&](jsi::Runtime& runtime,
          const std::function<void()>& cleanUpAfterRunningScript) {
        observationsPosition = nextOperationPosition;
        nextOperationPosition++;
        queueMicrotask(runtime, observationsMicrotaskPosition);
        cleanUpAfterRunningScript();
      };
  runtimeScheduler_->setResizeObserverDelegate(&resizeObserverDelegate);

  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority, [&](jsi::Runtime& runtime) {
        taskPosition = nextOperationPosition;
        nextOperationPosition++;
        queueMicrotask(runtime, taskMicrotaskPosition);
        runtimeScheduler_->scheduleRenderingUpdate(0, [&]() {
          updateRenderingPosition = nextOperationPosition;
          nextOperationPosition++;
        });
      });

  stubQueue_->tick();

  // Before and after the microtasks of the task, and of the observers'
  // callbacks.
  EXPECT_EQ(taskPosition, 1);
  EXPECT_EQ(taskMicrotaskPosition, 3);
  EXPECT_EQ(observationsPosition, 5);
  EXPECT_EQ(observationsMicrotaskPosition, 7);
  EXPECT_EQ(commitPositions, (std::vector<uint>{2, 4, 6, 8}));
  EXPECT_EQ(updateRenderingPosition, 9);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(RuntimeSchedulerTest, errorInDeferredUpdatesDoesNotClearQueues) {
  // Only for event loop
  if (!GetParam()) {
    return;
  }

  StubDeferredUpdatesDelegate deferredUpdatesDelegate;
  deferredUpdatesDelegate.onCommitDeferredUpdates = [&]() {
    if (deferredUpdatesDelegate.callCount == 1) {
      throw std::runtime_error("Test error");
    }
  };
  runtimeScheduler_->setDeferredUpdatesDelegate(&deferredUpdatesDelegate);

  bool didRunRenderingUpdate = false;
  bool didRunQueuedTask = false;
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::ImmediatePriority, [&](jsi::Runtime& /*runtime*/) {
        runtimeScheduler_->scheduleRenderingUpdate(
            0, [&]() { didRunRenderingUpdate = true; });
      });
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::LowPriority,
      [&](jsi::Runtime& /*runtime*/) { didRunQueuedTask = true; });

  stubQueue_->tick();

  // Unlike an error in a task, a failed commit doesn't drop the task's
  // rendering updates or the tasks after it.
  EXPECT_EQ(stubErrorUtils_->getReportFatalCallCount(), 1);
  EXPECT_TRUE(didRunRenderingUpdate);
  EXPECT_TRUE(didRunQueuedTask);
  EXPECT_EQ(stubQueue_->size(), 0);
}

TEST_P(
    RuntimeSchedulerTest,
    deferredUpdatesDelegateIsIgnoredInLegacyScheduler) {
  // Only for the legacy scheduler, which commits nothing on its own.
  if (GetParam()) {
    return;
  }

  StubDeferredUpdatesDelegate deferredUpdatesDelegate;
  runtimeScheduler_->setDeferredUpdatesDelegate(&deferredUpdatesDelegate);

  bool didRunTask = false;
  runtimeScheduler_->scheduleTask(
      SchedulerPriority::NormalPriority,
      [&](jsi::Runtime& /*runtime*/) { didRunTask = true; });

  stubQueue_->tick();

  EXPECT_TRUE(didRunTask);
  EXPECT_EQ(deferredUpdatesDelegate.callCount, 0);
  EXPECT_EQ(stubQueue_->size(), 0);
}

#ifdef RCT_REMOVE_LEGACY_ARCH
INSTANTIATE_TEST_SUITE_P(
    UseModernRuntimeScheduler,
    RuntimeSchedulerTest,
    testing::Values(true));
#else
INSTANTIATE_TEST_SUITE_P(
    UseModernRuntimeScheduler,
    RuntimeSchedulerTest,
    testing::Values(false, true));
#endif

} // namespace facebook::react
