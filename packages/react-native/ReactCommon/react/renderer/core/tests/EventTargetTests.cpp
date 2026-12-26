/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <hermes/hermes.h>
#include <react/renderer/core/EventTarget.h>
#include <react/renderer/core/InstanceHandle.h>

using namespace facebook;
using namespace facebook::react;

TEST(EventTargetTests, getInstanceHandle) {
  auto runtime = facebook::hermes::makeHermesRuntime();
  auto object = jsi::Object(*runtime);
  auto instanceHandle = std::make_shared<InstanceHandle>(
      *runtime, jsi::Value(*runtime, object), 1);

  EXPECT_EQ(instanceHandle->getTag(), 1);

  auto eventTarget = EventTarget(std::move(instanceHandle), 41);

  EXPECT_EQ(eventTarget.getTag(), 1);

  EXPECT_EQ(eventTarget.getSurfaceId(), 41);

  EXPECT_TRUE(eventTarget.getInstanceHandle(*runtime).isNull());

  eventTarget.retain(*runtime);

  EXPECT_TRUE(eventTarget.getInstanceHandle(*runtime).isNull());

  eventTarget.setEnabled(true);

  eventTarget.retain(*runtime);

  EXPECT_FALSE(eventTarget.getInstanceHandle(*runtime).isNull());

  eventTarget.release(*runtime);

  EXPECT_TRUE(eventTarget.getInstanceHandle(*runtime).isNull());
}

TEST(EventTargetTests, releaseWhileDisabledDoesNotCorruptRetainCount) {
  // retain() is a no-op while the target is disabled, but the matching
  // release() still runs. release() must tolerate a zero retain count without
  // underflowing, so that a later enable + retain still populates the strong
  // instance handle.
  auto runtime = facebook::hermes::makeHermesRuntime();
  auto object = jsi::Object(*runtime);
  auto instanceHandle = std::make_shared<InstanceHandle>(
      *runtime, jsi::Value(*runtime, object), 1);

  auto eventTarget = EventTarget(std::move(instanceHandle), 41);

  // Disabled by default: retain is a no-op, release sees a zero count.
  eventTarget.retain(*runtime);
  eventTarget.release(*runtime);

  // After enabling, a fresh retain must succeed in acquiring the handle.
  eventTarget.setEnabled(true);
  eventTarget.retain(*runtime);
  EXPECT_FALSE(eventTarget.getInstanceHandle(*runtime).isNull());

  // And the matching release must drop it again.
  eventTarget.release(*runtime);
  EXPECT_TRUE(eventTarget.getInstanceHandle(*runtime).isNull());
}

TEST(EventTargetTests, jsiInstanceHandleHasNoOpaqueHostNodeId) {
  auto runtime = facebook::hermes::makeHermesRuntime();
  auto object = jsi::Object(*runtime);
  auto instanceHandle = std::make_shared<InstanceHandle>(
      *runtime, jsi::Value(*runtime, object), 1);

  EXPECT_FALSE(instanceHandle->getOpaqueHostNodeId().has_value());

  auto eventTarget = EventTarget(std::move(instanceHandle), 41);
  EXPECT_FALSE(eventTarget.getOpaqueHostNodeId().has_value());
}

TEST(EventTargetTests, opaqueInstanceHandle) {
  auto runtime = facebook::hermes::makeHermesRuntime();
  constexpr uint64_t kHostNodeId = 0x123456789abcdef0ULL;
  auto instanceHandle = InstanceHandle::createOpaque(12, kHostNodeId);

  EXPECT_EQ(instanceHandle->getTag(), 12);
  EXPECT_EQ(
      instanceHandle->getOpaqueHostNodeId(),
      std::optional<uint64_t>{kHostNodeId});
  EXPECT_TRUE(instanceHandle->getInstanceHandle(*runtime).isNull());

  auto eventTarget = EventTarget(std::move(instanceHandle), 41);

  EXPECT_EQ(eventTarget.getTag(), 12);
  EXPECT_EQ(eventTarget.getSurfaceId(), 41);
  EXPECT_EQ(
      eventTarget.getOpaqueHostNodeId(), std::optional<uint64_t>{kHostNodeId});
  EXPECT_TRUE(eventTarget.getInstanceHandle(*runtime).isNull());

  eventTarget.setEnabled(true);
  eventTarget.retain(*runtime);
  EXPECT_TRUE(eventTarget.getInstanceHandle(*runtime).isNull());

  eventTarget.release(*runtime);
  EXPECT_TRUE(eventTarget.getInstanceHandle(*runtime).isNull());
}

TEST(EventTargetTests, opaqueInstanceHandleOutlivesRuntime) {
  constexpr uint64_t kHostNodeId = 99;
  auto instanceHandle = InstanceHandle::createOpaque(7, kHostNodeId);
  auto releasedTarget = EventTarget(instanceHandle, 41);
  auto retainedTarget = EventTarget(instanceHandle, 41);

  {
    auto runtime = facebook::hermes::makeHermesRuntime();

    releasedTarget.setEnabled(true);
    releasedTarget.retain(*runtime);
    releasedTarget.release(*runtime);

    retainedTarget.setEnabled(true);
    retainedTarget.retain(*runtime);
    EXPECT_TRUE(retainedTarget.getInstanceHandle(*runtime).isNull());
  }

  // Destroying opaque handles and their EventTargets after the runtime shuts
  // down must not touch JSI.
  EXPECT_EQ(instanceHandle->getTag(), 7);
  EXPECT_EQ(
      instanceHandle->getOpaqueHostNodeId(),
      std::optional<uint64_t>{kHostNodeId});
  EXPECT_EQ(
      releasedTarget.getOpaqueHostNodeId(),
      std::optional<uint64_t>{kHostNodeId});
  EXPECT_EQ(
      retainedTarget.getOpaqueHostNodeId(),
      std::optional<uint64_t>{kHostNodeId});
}
