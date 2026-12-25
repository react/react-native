/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "MountingCoordinator.h"

#include <cxxreact/TraceSection.h>
#include <react/debug/react_native_assert.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/renderer/mounting/ShadowViewMutation.h>
#include <react/utils/LowPriorityExecutor.h>
#include <condition_variable>
#include "updateMountedFlag.h"

#ifdef RN_SHADOW_TREE_INTROSPECTION
#include <glog/logging.h>
#include <sstream>
#endif

namespace facebook::react {

namespace {

constexpr int64_t kScrollActiveWindowMs = 450;
constexpr int64_t kHeavyDiffWindowMs = 2000;
constexpr int64_t kHeavyDiffThresholdUs = 400;

int64_t monotonicNowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

} // namespace

MountingCoordinator::MountingCoordinator(const ShadowTreeRevision& baseRevision)
    : surfaceId_(baseRevision.rootShadowNode->getSurfaceId()),
      baseRevision_(baseRevision),
      telemetryController_(*this) {
#ifdef RN_SHADOW_TREE_INTROSPECTION
  stubViewTree_ = buildStubViewTreeWithoutUsingDifferentiator(
      *baseRevision_.rootShadowNode);
#endif
}

SurfaceId MountingCoordinator::getSurfaceId() const {
  return surfaceId_;
}

void MountingCoordinator::push(ShadowTreeRevision revision) const {
  {
    std::scoped_lock lock(mutex_);

    // ShadowTree releases its commit lock before pushing. Another thread may
    // already have diffed a newer revision, even when lastRevision_ is empty.
    // Never recreate removed views by diffing backwards from that newer base.
    if (revision.number < baseRevision_.number) {
      return;
    }

    react_native_assert(
        !lastRevision_.has_value() || revision.number != lastRevision_->number);

    if (!lastRevision_.has_value() || lastRevision_->number < revision.number) {
      cancelPreDiff_.store(true, std::memory_order_release);
      preparedMutations_.reset();
      if (revision.telemetry.getAffectedLayoutNodesCount() > 0) {
        pendingLayout_.store(true, std::memory_order_relaxed);
      }
      lastRevision_ = std::move(revision);
    }
  }

  signal_.notify_all();
}

void MountingCoordinator::noteScrollActivity() const {
  scrollDeadlineMs_.store(
      monotonicNowMs() + kScrollActiveWindowMs, std::memory_order_relaxed);
}

bool MountingCoordinator::isScrollActive() const {
  const auto deadline = scrollDeadlineMs_.load(std::memory_order_relaxed);
  return deadline != 0 && monotonicNowMs() < deadline;
}

bool MountingCoordinator::shouldPreDiff(PreDiffGate gate) const {
  if (!ReactNativeFeatureFlags::enableFabricScrollPreDiff()) {
    return false;
  }
  const auto now = monotonicNowMs();
  const auto scrollDeadline = scrollDeadlineMs_.load(std::memory_order_relaxed);
  if (scrollDeadline == 0 || now >= scrollDeadline) {
    return false;
  }
  if (gate == PreDiffGate::LayoutDirty) {
    return pendingLayout_.load(std::memory_order_relaxed);
  }
  const auto heavyDeadline =
      heavyDiffDeadlineMs_.load(std::memory_order_relaxed);
  return heavyDeadline != 0 && now < heavyDeadline;
}

bool MountingCoordinator::trySchedulePreDiff() const {
  return !preDiffScheduled_.exchange(true, std::memory_order_acq_rel);
}

bool MountingCoordinator::hasPreDiffScheduled() const {
  return preDiffScheduled_.load(std::memory_order_acquire);
}

MountingCoordinator::PreDiffStatus MountingCoordinator::precomputeMutations(
    bool enableCancellation) const {
  return precomputeMutations(enableCancellation, PreparedMutationsCallback{});
}

MountingCoordinator::PreDiffStatus MountingCoordinator::precomputeMutations(
    bool enableCancellation,
    const PreparedMutationsCallback& onPrepared) const {
  std::lock_guard lifetimeLock(preDiffMutex_);
  RootShadowNode::Shared base;
  RootShadowNode::Shared target;
  {
    std::lock_guard lock(mutex_);
    // Clear the single-flight flag before snapshotting `lastRevision_` so any
    // push arriving after this point can arm a follow-up worker.
    preDiffScheduled_.store(false, std::memory_order_release);
    if (!lastRevision_ || !baseRevision_.rootShadowNode) {
      return PreDiffStatus::NothingToDiff;
    }
    if (preparedMutations_ &&
        preparedMutations_->baseRoot == baseRevision_.rootShadowNode &&
        preparedMutations_->targetRoot == lastRevision_->rootShadowNode) {
      return PreDiffStatus::AlreadyPrepared;
    }
    if (enableCancellation) {
      // `preDiffMutex_` serializes workers, so only the start of a new
      // pre-diff traversal clears the cooperative cancellation token.
      cancelPreDiff_.store(false, std::memory_order_release);
    }
    base = baseRevision_.rootShadowNode;
    target = lastRevision_->rootShadowNode;
  }

  TraceSection section("MountingCoordinator::precomputeMutations");
  const auto diffStart = std::chrono::steady_clock::now();
  auto mutations = calculateShadowViewMutations(
      *base, *target, enableCancellation ? &cancelPreDiff_ : nullptr);
  if (enableCancellation && cancelPreDiff_.load(std::memory_order_acquire)) {
    return PreDiffStatus::Obsolete;
  }
  const auto diffUs = std::chrono::duration_cast<std::chrono::microseconds>(
                          std::chrono::steady_clock::now() - diffStart)
                          .count();
  if (diffUs >= kHeavyDiffThresholdUs) {
    heavyDiffDeadlineMs_.store(
        monotonicNowMs() + kHeavyDiffWindowMs, std::memory_order_relaxed);
  }

  std::shared_ptr<ShadowViewMutation::List> callbackMutations;
  int callbackRevision = 0;
  {
    std::lock_guard lock(mutex_);
    if (enableCancellation && cancelPreDiff_.load(std::memory_order_acquire)) {
      return PreDiffStatus::Obsolete;
    }
    if (baseRevision_.rootShadowNode == base && lastRevision_ &&
        lastRevision_->rootShadowNode == target) {
      auto mutationsPtr =
          std::make_shared<ShadowViewMutation::List>(std::move(mutations));
      bool hasActiveOverride = false;
      for (const auto& delegate : mountingOverrideDelegates_) {
        if (auto locked = delegate.lock();
            locked && locked->shouldOverridePullTransaction()) {
          hasActiveOverride = true;
          break;
        }
      }
      const bool runCallback =
          static_cast<bool>(onPrepared) && !hasActiveOverride;
      if (runCallback) {
        callbackMutations = mutationsPtr;
        callbackRevision = lastRevision_->telemetry.getRevisionNumber();
      }
      preparedMutations_ = PreparedMutations{
          std::move(base),
          std::move(target),
          std::move(mutationsPtr),
          runCallback};
    } else {
      return PreDiffStatus::Obsolete;
    }
  }

  if (callbackMutations) {
    onPrepared(
        surfaceId_,
        callbackRevision,
        *callbackMutations,
        enableCancellation ? &cancelPreDiff_ : nullptr);
    std::lock_guard lock(mutex_);
    if (preparedMutations_ &&
        preparedMutations_->mutations == callbackMutations) {
      preparedMutations_->inUseByCallback = false;
    }
  }
  return PreDiffStatus::Computed;
}

void MountingCoordinator::revoke() const {
  cancelPreDiff_.store(true, std::memory_order_release);
  std::lock_guard lifetimeLock(preDiffMutex_);
  scrollDeadlineMs_.store(0, std::memory_order_relaxed);
  heavyDiffDeadlineMs_.store(0, std::memory_order_relaxed);
  pendingLayout_.store(false, std::memory_order_relaxed);
  preDiffScheduled_.store(false, std::memory_order_release);
  std::scoped_lock lock(mutex_);
  preparedMutations_.reset();
  // We have two goals here.
  // 1. We need to stop retaining `ShadowNode`s to not prolong their lifetime
  // to prevent them from overliving `ComponentDescriptor`s.
  // 2. A possible call to `pullTransaction()` should return empty optional.
  baseRevision_.rootShadowNode.reset();
  lastRevision_.reset();
}

bool MountingCoordinator::waitForTransaction(
    std::chrono::duration<double> timeout) const {
  std::unique_lock<std::mutex> lock(mutex_);
  return signal_.wait_for(
      lock, timeout, [this]() { return lastRevision_.has_value(); });
}

std::optional<MountingTransaction> MountingCoordinator::pullTransaction(
    bool willPerformAsynchronously) const {
  TraceSection section("MountingCoordinator::pullTransaction");

  std::scoped_lock lock(mutex_);

  auto transaction = std::optional<MountingTransaction>{};

  // Base case
  if (lastRevision_.has_value()) {
    cancelPreDiff_.store(true, std::memory_order_release);
    pendingLayout_.store(false, std::memory_order_relaxed);
    number_++;

    auto telemetry = lastRevision_->telemetry;

    telemetry.willDiff();

    ShadowViewMutation::List mutations;
    if (preparedMutations_.has_value() &&
        preparedMutations_->baseRoot == baseRevision_.rootShadowNode &&
        preparedMutations_->targetRoot == lastRevision_->rootShadowNode) {
      mutations = preparedMutations_->inUseByCallback
          ? *preparedMutations_->mutations
          : std::move(*preparedMutations_->mutations);
    } else {
      const bool trackHeavyDiff =
          ReactNativeFeatureFlags::enableFabricScrollPreDiff();
      const auto diffStart = trackHeavyDiff
          ? std::chrono::steady_clock::now()
          : std::chrono::steady_clock::time_point{};
      mutations = calculateShadowViewMutations(
          *baseRevision_.rootShadowNode, *lastRevision_->rootShadowNode);
      if (trackHeavyDiff) {
        const auto diffUs =
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - diffStart)
                .count();
        if (diffUs >= kHeavyDiffThresholdUs) {
          heavyDiffDeadlineMs_.store(
              monotonicNowMs() + kHeavyDiffWindowMs, std::memory_order_relaxed);
        }
      }
    }
    preparedMutations_.reset();

    telemetry.didDiff();

    transaction = MountingTransaction{
        surfaceId_, number_, std::move(mutations), telemetry};
  }

  // Override case
#ifdef RN_SHADOW_TREE_INTROSPECTION
  bool didOverridePullTransaction = false;
#endif
  for (const auto& delegate : mountingOverrideDelegates_) {
    auto mountingOverrideDelegate = delegate.lock();
    auto shouldOverridePullTransaction = mountingOverrideDelegate &&
        mountingOverrideDelegate->shouldOverridePullTransaction();

    if (shouldOverridePullTransaction) {
      TraceSection section2("MountingCoordinator::overridePullTransaction");

      auto mutations = ShadowViewMutation::List{};
      auto telemetry = TransactionTelemetry{};

      if (transaction.has_value()) {
        mutations = transaction->getMutations();
        telemetry = transaction->getTelemetry();
      } else {
        number_++;
        telemetry.willLayout();
        telemetry.didLayout();
        telemetry.willCommit();
        telemetry.didCommit();
        telemetry.willDiff();
        telemetry.didDiff();
      }

      transaction = mountingOverrideDelegate->pullTransaction(
          surfaceId_, number_, telemetry, std::move(mutations));
#ifdef RN_SHADOW_TREE_INTROSPECTION
      didOverridePullTransaction = true;
#endif
    }
  }

#ifdef RN_SHADOW_TREE_INTROSPECTION
  if (transaction.has_value()) {
    TraceSection section2("MountingCoordinator::verifyMutationsForDebugging");

    // We have something to validate.
    auto mutations = transaction->getMutations();

    // No matter what the source of the transaction is, it must be able to
    // mutate the existing stub view tree.
    stubViewTree_.mutate(mutations);

    // If the transaction was overridden, we don't have a model of the shadow
    // tree therefore we cannot validate the validity of the mutation
    // instructions.
    if (!didOverridePullTransaction && lastRevision_.has_value()) {
      auto stubViewTree = buildStubViewTreeWithoutUsingDifferentiator(
          *lastRevision_->rootShadowNode);

      bool treesEqual = stubViewTree_ == stubViewTree;

      if (!treesEqual) {
        // Display debug info
        auto line = std::string{};
        std::stringstream ssOldTree(
            baseRevision_.rootShadowNode->getDebugDescription());
        while (std::getline(ssOldTree, line, '\n')) {
          LOG(ERROR) << "Old tree:" << line;
        }

        std::stringstream ssMutations(getDebugDescription(mutations, {}));
        while (std::getline(ssMutations, line, '\n')) {
          LOG(ERROR) << "Mutations:" << line;
        }

        std::stringstream ssNewTree(
            lastRevision_->rootShadowNode->getDebugDescription());
        while (std::getline(ssNewTree, line, '\n')) {
          LOG(ERROR) << "New tree:" << line;
        }
      }

      react_native_assert(
          (treesEqual) && "Incorrect set of mutations detected.");
    }
  }
#endif

  if (lastRevision_.has_value()) {
    if (ReactNativeFeatureFlags::enableDestroyShadowTreeRevisionAsync()) {
      LowPriorityExecutor::execute([toDelete = std::move(baseRevision_)]() {});
    }
    baseRevision_ = std::move(*lastRevision_);
    lastRevision_.reset();

    hasPendingTransactionsOverride_ = willPerformAsynchronously;
  }
  return transaction;
}

bool MountingCoordinator::hasPendingTransactions() const {
  std::scoped_lock lock(mutex_);
  return lastRevision_.has_value() || hasPendingTransactionsOverride_;
}

void MountingCoordinator::didPerformAsyncTransactions() const {
  std::scoped_lock lock(mutex_);
  hasPendingTransactionsOverride_ = false;
}

const TelemetryController& MountingCoordinator::getTelemetryController() const {
  return telemetryController_;
}

ShadowTreeRevision MountingCoordinator::getBaseRevision() const {
  std::scoped_lock lock(mutex_);
  return baseRevision_;
}

void MountingCoordinator::setMountingOverrideDelegate(
    std::weak_ptr<const MountingOverrideDelegate> delegate) const {
  std::scoped_lock lock(mutex_);
  mountingOverrideDelegates_.insert(
      mountingOverrideDelegates_.end(), std::move(delegate));
}

} // namespace facebook::react
