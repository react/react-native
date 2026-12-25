/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <algorithm>
#include <memory>
#include <utility>

#include <gtest/gtest.h>

#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <react/renderer/mounting/MountingCoordinator.h>

namespace facebook::react {

class MountingCoordinatorTest : public ::testing::Test {
 protected:
  ComponentBuilder builder_{simpleComponentBuilder()};
  RootShadowNode::Unshared withChild_;
  RootShadowNode::Unshared withoutChild_;

  void SetUp() override {
    auto props = std::make_shared<ViewProps>();
    props->collapsable = false;
    withChild_ = builder_.build(
        Element<RootShadowNode>().tag(1).surfaceId(1).children(
            {Element<ViewShadowNode>().tag(2).surfaceId(1).props(props)}));
    withChild_->layoutIfNeeded();
    withoutChild_ =
        std::static_pointer_cast<RootShadowNode>(withChild_->ShadowNode::clone(
            {.children = ShadowNode::emptySharedShadowNodeSharedList()}));
    withoutChild_->layoutIfNeeded();
  }

  static void push(
      const MountingCoordinator& coordinator,
      ShadowTreeRevision revision) {
    coordinator.push(std::move(revision));
  }

  static void revoke(const MountingCoordinator& coordinator) {
    coordinator.revoke();
  }

  static bool hasPreparedMutations(const MountingCoordinator& coordinator) {
    std::lock_guard lock(coordinator.mutex_);
    return coordinator.preparedMutations_.has_value();
  }

  static bool isCancelSignaled(const MountingCoordinator& coordinator) {
    return coordinator.cancelPreDiff_.load(std::memory_order_acquire);
  }

  static TransactionTelemetry layoutTelemetry(int affectedNodes = 1) {
    TransactionTelemetry telemetry;
    telemetry.willLayout();
    telemetry.didLayout(affectedNodes);
    return telemetry;
  }

  static void armHeavyDiff(const MountingCoordinator& coordinator) {
    coordinator.heavyDiffDeadlineMs_.store(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
                .count() +
            2000,
        std::memory_order_relaxed);
  }

  static bool hasMutation(
      const MountingTransaction& transaction,
      ShadowViewMutation::Type type) {
    const auto& mutations = transaction.getMutations();
    return std::any_of(
        mutations.begin(), mutations.end(), [&](const auto& mutation) {
          return mutation.type == type &&
              (mutation.oldChildShadowView.tag == 2 ||
               mutation.newChildShadowView.tag == 2);
        });
  }
};

TEST_F(MountingCoordinatorTest, lateRevisionDoesNotRecreateRemovedView) {
  MountingCoordinator coordinator{{withChild_, 1, {}}};

  // Revision 3 removes the view while revision 2 is delayed between commit
  // and push. Pulling clears lastRevision_, but revision 3 remains the base.
  push(coordinator, {withoutChild_, 3, {}});
  auto removal = coordinator.pullTransaction();
  ASSERT_TRUE(removal.has_value());
  ASSERT_TRUE(hasMutation(*removal, ShadowViewMutation::Type::Delete));

  push(coordinator, {withChild_, 2, {}});
  EXPECT_FALSE(coordinator.pullTransaction().has_value());
  EXPECT_EQ(coordinator.getBaseRevision().number, 3);
  EXPECT_EQ(coordinator.getBaseRevision().rootShadowNode, withoutChild_);

  // A subsequent navigation may legitimately create the view again.
  push(coordinator, {withChild_, 4, {}});
  auto insertion = coordinator.pullTransaction();
  ASSERT_TRUE(insertion.has_value());
  EXPECT_TRUE(hasMutation(*insertion, ShadowViewMutation::Type::Create));
  EXPECT_EQ(coordinator.getBaseRevision().number, 4);
}

TEST_F(MountingCoordinatorTest, lateRevisionPreservesNewerPendingRevision) {
  MountingCoordinator coordinator{{withChild_, 1, {}}};
  push(coordinator, {withoutChild_, 3, {}});
  push(coordinator, {withChild_, 2, {}});

  auto removal = coordinator.pullTransaction();
  ASSERT_TRUE(removal.has_value());
  EXPECT_TRUE(hasMutation(*removal, ShadowViewMutation::Type::Delete));
  EXPECT_EQ(coordinator.getBaseRevision().number, 3);
  EXPECT_EQ(coordinator.getBaseRevision().rootShadowNode, withoutChild_);
  EXPECT_FALSE(coordinator.pullTransaction().has_value());
}

TEST_F(MountingCoordinatorTest, scrollActivityAndAdaptiveGateAreLocal) {
  class PreDiffFlags : public ReactNativeFeatureFlagsDefaults {
   public:
    bool enableFabricScrollPreDiff() override {
      return true;
    }
  };

  MountingCoordinator first{{withChild_, 1, {}}};
  MountingCoordinator second{{withChild_, 1, {}}};
  EXPECT_FALSE(first.isScrollActive());
  EXPECT_FALSE(first.shouldPreDiff());
  first.noteScrollActivity();
  EXPECT_TRUE(first.isScrollActive());
  // Trivial surface with no recent heavy diff stays off the background queue.
  EXPECT_FALSE(first.shouldPreDiff());
  armHeavyDiff(first);
  // Disabled by default behind `enableFabricScrollPreDiff`.
  EXPECT_FALSE(first.shouldPreDiff());

  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<PreDiffFlags>());
  EXPECT_TRUE(first.shouldPreDiff());
  EXPECT_FALSE(second.isScrollActive());
  EXPECT_FALSE(second.shouldPreDiff());
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST_F(MountingCoordinatorTest, singleFlightCoalescesBurstPushes) {
  MountingCoordinator coordinator{{withChild_, 1, {}}};
  EXPECT_FALSE(coordinator.hasPreDiffScheduled());
  EXPECT_TRUE(coordinator.trySchedulePreDiff());
  EXPECT_TRUE(coordinator.hasPreDiffScheduled());
  // Second push while a worker is already queued must coalesce.
  EXPECT_FALSE(coordinator.trySchedulePreDiff());

  push(coordinator, {withoutChild_, 2, {}});
  EXPECT_EQ(
      coordinator.precomputeMutations(),
      MountingCoordinator::PreDiffStatus::Computed);
  // Precompute cleared the single-flight flag before snapshotting.
  EXPECT_FALSE(coordinator.hasPreDiffScheduled());
  EXPECT_TRUE(coordinator.trySchedulePreDiff());
}

TEST_F(MountingCoordinatorTest, preDiffDoesNotConsumePendingTransaction) {
  MountingCoordinator coordinator{{withChild_, 1, {}}};
  push(coordinator, {withoutChild_, 2, {}});
  EXPECT_EQ(
      coordinator.precomputeMutations(),
      MountingCoordinator::PreDiffStatus::Computed);
  ASSERT_TRUE(hasPreparedMutations(coordinator));
  EXPECT_EQ(coordinator.getBaseRevision().number, 1);
  auto transaction = coordinator.pullTransaction();
  ASSERT_TRUE(transaction.has_value());
  EXPECT_TRUE(hasMutation(*transaction, ShadowViewMutation::Type::Delete));
  EXPECT_FALSE(hasPreparedMutations(coordinator));
  EXPECT_FALSE(coordinator.pullTransaction().has_value());
}

TEST_F(MountingCoordinatorTest, newerRevisionInvalidatesPreparedMutations) {
  MountingCoordinator coordinator{{withChild_, 1, {}}};
  push(coordinator, {withoutChild_, 2, {}});
  EXPECT_EQ(
      coordinator.precomputeMutations(),
      MountingCoordinator::PreDiffStatus::Computed);
  ASSERT_TRUE(hasPreparedMutations(coordinator));
  // A newer push invalidates the prepared snapshot so Pull Model coalescing
  // semantics stay exact and only the latest revision is mounted.
  push(coordinator, {withChild_, 3, {}});
  EXPECT_FALSE(hasPreparedMutations(coordinator));

  auto tx = coordinator.pullTransaction();
  ASSERT_TRUE(tx.has_value());
  EXPECT_EQ(coordinator.getBaseRevision().number, 3);
  EXPECT_FALSE(coordinator.hasPendingTransactions());
}

TEST_F(MountingCoordinatorTest, layoutDirtyGateAndCooperativeCancellation) {
  class PreDiffFlags : public ReactNativeFeatureFlagsDefaults {
   public:
    bool enableFabricScrollPreDiff() override {
      return true;
    }
  };

  // Explicit cancellation token aborts Differentiator traversal immediately.
  std::atomic<bool> alreadyCancelled{true};
  auto aborted = calculateShadowViewMutations(
      *withChild_, *withoutChild_, &alreadyCancelled);
  EXPECT_TRUE(aborted.empty());

  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<PreDiffFlags>());

  MountingCoordinator coordinator{{withChild_, 1, {}}};
  coordinator.noteScrollActivity();
  push(coordinator, {withoutChild_, 2, {}});
  EXPECT_FALSE(
      coordinator.shouldPreDiff(MountingCoordinator::PreDiffGate::LayoutDirty));

  push(coordinator, {withChild_, 3, layoutTelemetry(3)});
  EXPECT_TRUE(
      coordinator.shouldPreDiff(MountingCoordinator::PreDiffGate::LayoutDirty));
  EXPECT_EQ(
      coordinator.precomputeMutations(/* enableCancellation = */ true),
      MountingCoordinator::PreDiffStatus::Computed);
  EXPECT_TRUE(hasPreparedMutations(coordinator));
  EXPECT_FALSE(isCancelSignaled(coordinator));

  // Newer push invalidates cached mutations and signals cooperative cancel.
  push(coordinator, {withoutChild_, 4, {}});
  EXPECT_FALSE(hasPreparedMutations(coordinator));
  EXPECT_TRUE(isCancelSignaled(coordinator));

  ASSERT_TRUE(coordinator.pullTransaction().has_value());
  EXPECT_FALSE(
      coordinator.shouldPreDiff(MountingCoordinator::PreDiffGate::LayoutDirty));
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST_F(
    MountingCoordinatorTest,
    precomputeCallbackFiresWithInactiveOverrideAndSkipsOnActiveOverrideOrRevoke) {
  class StubOverrideDelegate : public MountingOverrideDelegate {
   public:
    bool active{false};
    bool shouldOverridePullTransaction() const override {
      return active;
    }
    std::optional<MountingTransaction> pullTransaction(
        SurfaceId surfaceId,
        MountingTransaction::Number number,
        const TransactionTelemetry& telemetry,
        ShadowViewMutationList mutations) const override {
      return MountingTransaction{
          surfaceId, number, std::move(mutations), telemetry};
    }
  };

  auto overrideDelegate = std::make_shared<StubOverrideDelegate>();
  MountingCoordinator coordinator{{withChild_, 1, {}}};
  coordinator.setMountingOverrideDelegate(overrideDelegate);
  push(coordinator, {withoutChild_, 2, layoutTelemetry(2)});

  int callbackCount = 0;
  size_t observedMutations = 0;
  EXPECT_EQ(
      coordinator.precomputeMutations(
          true,
          [&](SurfaceId surfaceId,
              int /*revisionNumber*/,
              const ShadowViewMutation::List& mutations,
              const std::atomic<bool>* cancelToken) {
            EXPECT_EQ(surfaceId, coordinator.getSurfaceId());
            EXPECT_NE(cancelToken, nullptr);
            callbackCount++;
            observedMutations = mutations.size();
          }),
      MountingCoordinator::PreDiffStatus::Computed);
  EXPECT_EQ(callbackCount, 1);
  EXPECT_GT(observedMutations, 0u);
  ASSERT_TRUE(coordinator.pullTransaction().has_value());

  // When a LayoutAnimation override is actively animating, skip callback.
  overrideDelegate->active = true;
  push(coordinator, {withChild_, 3, layoutTelemetry(1)});
  EXPECT_EQ(
      coordinator.precomputeMutations(
          true,
          [&](SurfaceId,
              int,
              const ShadowViewMutation::List&,
              const std::atomic<bool>*) { callbackCount++; }),
      MountingCoordinator::PreDiffStatus::Computed);
  EXPECT_EQ(callbackCount, 1);
  ASSERT_TRUE(coordinator.pullTransaction().has_value());

  revoke(coordinator);
  EXPECT_EQ(
      coordinator.precomputeMutations(
          true,
          [&](SurfaceId,
              int,
              const ShadowViewMutation::List&,
              const std::atomic<bool>*) { callbackCount++; }),
      MountingCoordinator::PreDiffStatus::NothingToDiff);
  EXPECT_EQ(callbackCount, 1);
}

TEST_F(MountingCoordinatorTest, revokingDiscardsPendingAndPreparedWork) {
  MountingCoordinator coordinator{{withChild_, 1, {}}};
  push(coordinator, {withoutChild_, 2, {}});
  EXPECT_TRUE(coordinator.trySchedulePreDiff());
  EXPECT_EQ(
      coordinator.precomputeMutations(),
      MountingCoordinator::PreDiffStatus::Computed);
  coordinator.noteScrollActivity();
  armHeavyDiff(coordinator);
  revoke(coordinator);
  EXPECT_EQ(
      coordinator.precomputeMutations(),
      MountingCoordinator::PreDiffStatus::NothingToDiff);
  EXPECT_FALSE(hasPreparedMutations(coordinator));
  EXPECT_FALSE(coordinator.isScrollActive());
  EXPECT_FALSE(coordinator.shouldPreDiff());
  EXPECT_FALSE(coordinator.hasPreDiffScheduled());
  EXPECT_FALSE(coordinator.pullTransaction().has_value());
}

} // namespace facebook::react
