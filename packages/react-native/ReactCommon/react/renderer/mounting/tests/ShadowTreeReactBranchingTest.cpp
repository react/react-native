/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <functional>
#include <memory>

#include <gtest/gtest.h>

#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <react/renderer/mounting/MountingCoordinator.h>
#include <react/renderer/mounting/ShadowTree.h>
#include <react/renderer/mounting/ShadowTreeDelegate.h>

using namespace facebook::react;

namespace {

class BranchingEnabledFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableFabricCommitBranching() override {
    return true;
  }
};

class DummyShadowTreeDelegate : public ShadowTreeDelegate {
 public:
  RootShadowNode::Unshared shadowTreeWillCommit(
      const ShadowTree& /*shadowTree*/,
      const RootShadowNode::Shared& /*oldRootShadowNode*/,
      const RootShadowNode::Unshared& newRootShadowNode,
      const ShadowTree::CommitOptions& commitOptions) const override {
    if (commitOptions.source == ShadowTreeCommitSource::ReactRevisionMerge &&
        onMerge && !onMerge()) {
      return nullptr;
    }
    return newRootShadowNode;
  }

  void shadowTreeDidFinishTransaction(
      std::shared_ptr<const MountingCoordinator> /*mountingCoordinator*/,
      bool /*mountSynchronously*/) const override {}

  void shadowTreeDidFinishReactCommit(
      const ShadowTree& /*shadowTree*/) const override {}

  // Runs while a merge is in flight, without the revision lock held, so it
  // stands in for the JS thread racing a merge on the main thread. Returning
  // `false` cancels the merge.
  std::function<bool()> onMerge;
};

} // namespace

class ShadowTreeReactBranchingTest : public ::testing::Test {
 protected:
  void SetUp() override {
    // Must override before any component construction reads a flag.
    ReactNativeFeatureFlags::dangerouslyReset();
    ReactNativeFeatureFlags::override(
        std::make_unique<BranchingEnabledFlags>());
  }

  void TearDown() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }

  // Commits a distinct root node and returns it.
  static RootShadowNode::Shared commit(
      const ShadowTree& shadowTree,
      ShadowTreeCommitSource source) {
    auto rootShadowNode = std::static_pointer_cast<RootShadowNode>(
        shadowTree.getCurrentRevision().rootShadowNode->ShadowNode::clone({}));
    shadowTree.commit(
        [&](const RootShadowNode& /*oldRootShadowNode*/) {
          return rootShadowNode;
        },
        {.enableStateReconciliation = false,
         .mountSynchronously = false,
         .source = source});
    return rootShadowNode;
  }

  DummyShadowTreeDelegate shadowTreeDelegate_{};
  ContextContainer contextContainer_{};
};

// Two React revisions committed before a merge share a revision number.
// Merging the first must not clear the second: the old number-based comparison
// cleared it (dropping a pending update); the fix compares root node identity.
TEST_F(ShadowTreeReactBranchingTest, mergeDoesNotDropNewerReactRevision) {
  // clang-format off
  auto element =
      Element<RootShadowNode>()
        .children({
          Element<ViewShadowNode>()
        });
  // clang-format on

  ContextContainer contextContainer{};
  auto builder = simpleComponentBuilder();
  auto initialRootShadowNode = builder.build(element);
  auto shadowTreeDelegate = DummyShadowTreeDelegate{};

  ShadowTree shadowTree{
      SurfaceId{11},
      LayoutConstraints{},
      LayoutContext{},
      shadowTreeDelegate,
      contextContainer};

  // Initial (non-React) commit establishes `currentRevision_`.
  shadowTree.commit(
      [&](const RootShadowNode& /*oldRootShadowNode*/) {
        return std::static_pointer_cast<RootShadowNode>(initialRootShadowNode);
      },
      {.enableStateReconciliation = false});

  // First React revision (R1).
  auto rootR1 = std::static_pointer_cast<RootShadowNode>(
      initialRootShadowNode->ShadowNode::clone({}));
  shadowTree.commit(
      [&](const RootShadowNode& /*oldRootShadowNode*/) { return rootR1; },
      {.enableStateReconciliation = false,
       .mountSynchronously = false,
       .source = ShadowTreeCommitSource::React});

  auto revisionAfterR1 = shadowTree.getCurrentReactRevision();
  ASSERT_TRUE(revisionAfterR1.has_value());

  // Promote R1 (end-of-tick), but do not merge it yet.
  shadowTree.promoteReactRevision();

  // Second React revision (R2) lands before the merge. The main revision has
  // not advanced, so R2 gets R1's revision number but is a distinct tree.
  auto rootR2 = std::static_pointer_cast<RootShadowNode>(
      initialRootShadowNode->ShadowNode::clone({}));
  shadowTree.commit(
      [&](const RootShadowNode& /*oldRootShadowNode*/) { return rootR2; },
      {.enableStateReconciliation = false,
       .mountSynchronously = false,
       .source = ShadowTreeCommitSource::React});

  auto revisionAfterR2 = shadowTree.getCurrentReactRevision();
  ASSERT_TRUE(revisionAfterR2.has_value());

  // Precondition for the bug: same number, different revisions.
  EXPECT_EQ(revisionAfterR1->number, revisionAfterR2->number);
  EXPECT_NE(revisionAfterR2->rootShadowNode, revisionAfterR1->rootShadowNode);

  // Merging R1 must not clear R2.
  shadowTree.mergeReactRevision();

  auto revisionAfterMerge = shadowTree.getCurrentReactRevision();
  ASSERT_TRUE(revisionAfterMerge.has_value())
      << "Newer React revision (R2) was incorrectly dropped while merging R1";
  EXPECT_EQ(
      revisionAfterMerge->rootShadowNode, revisionAfterR2->rootShadowNode);
}

// Every React commit in a task schedules a promotion, and each one promotes
// whichever React revision is current when it runs. The second promotion can
// run while the main thread is already merging that revision.
TEST_F(ShadowTreeReactBranchingTest, revisionIsNotPromotedAgainDuringMerge) {
  ShadowTree shadowTree{
      SurfaceId{11},
      LayoutConstraints{},
      LayoutContext{},
      shadowTreeDelegate_,
      contextContainer_};

  int merges = 0;
  bool promotedDuringMerge = false;
  shadowTreeDelegate_.onMerge = [&]() {
    if (++merges == 1) {
      promotedDuringMerge = shadowTree.promoteReactRevision();
    }
    return true;
  };

  commit(shadowTree, ShadowTreeCommitSource::React);
  commit(shadowTree, ShadowTreeCommitSource::React);

  EXPECT_TRUE(shadowTree.promoteReactRevision());
  shadowTree.mergeReactRevision();

  EXPECT_FALSE(promotedDuringMerge);
  EXPECT_FALSE(shadowTree.getCurrentReactRevision().has_value());

  // A repeated merge would replace this commit with the older React revision.
  auto nativeRoot = commit(shadowTree, ShadowTreeCommitSource::Unknown);
  shadowTree.mergeReactRevision();

  EXPECT_EQ(merges, 1);
  EXPECT_EQ(shadowTree.getCurrentRevision().rootShadowNode, nativeRoot);
}

TEST_F(ShadowTreeReactBranchingTest, revisionIsPromotedOnceBeforeMerge) {
  ShadowTree shadowTree{
      SurfaceId{11},
      LayoutConstraints{},
      LayoutContext{},
      shadowTreeDelegate_,
      contextContainer_};

  EXPECT_FALSE(shadowTree.promoteReactRevision());

  commit(shadowTree, ShadowTreeCommitSource::React);
  EXPECT_TRUE(shadowTree.promoteReactRevision());
  EXPECT_FALSE(shadowTree.promoteReactRevision());

  // A newer revision replaces the one waiting to be merged.
  commit(shadowTree, ShadowTreeCommitSource::React);
  EXPECT_TRUE(shadowTree.promoteReactRevision());

  shadowTree.mergeReactRevision();
  EXPECT_FALSE(shadowTree.getCurrentReactRevision().has_value());
  EXPECT_FALSE(shadowTree.promoteReactRevision());
}

TEST_F(ShadowTreeReactBranchingTest, newerRevisionCanBePromotedDuringMerge) {
  ShadowTree shadowTree{
      SurfaceId{11},
      LayoutConstraints{},
      LayoutContext{},
      shadowTreeDelegate_,
      contextContainer_};

  int merges = 0;
  RootShadowNode::Shared newerRoot;
  shadowTreeDelegate_.onMerge = [&]() {
    if (++merges == 1) {
      newerRoot = commit(shadowTree, ShadowTreeCommitSource::React);
      EXPECT_TRUE(shadowTree.promoteReactRevision());
    }
    return true;
  };

  commit(shadowTree, ShadowTreeCommitSource::React);
  shadowTree.promoteReactRevision();
  shadowTree.mergeReactRevision();

  ASSERT_TRUE(shadowTree.getCurrentReactRevision().has_value());
  EXPECT_EQ(shadowTree.getCurrentReactRevision()->rootShadowNode, newerRoot);
  // Finishing the older merge must not make the newer revision promotable
  // again.
  EXPECT_FALSE(shadowTree.promoteReactRevision());

  shadowTree.mergeReactRevision();
  EXPECT_EQ(merges, 2);
  EXPECT_FALSE(shadowTree.getCurrentReactRevision().has_value());
}

TEST_F(ShadowTreeReactBranchingTest, cancelledMergeCanBePromotedAgain) {
  ShadowTree shadowTree{
      SurfaceId{11},
      LayoutConstraints{},
      LayoutContext{},
      shadowTreeDelegate_,
      contextContainer_};

  int merges = 0;
  shadowTreeDelegate_.onMerge = [&]() { return ++merges > 1; };

  auto root = commit(shadowTree, ShadowTreeCommitSource::React);
  shadowTree.promoteReactRevision();
  shadowTree.mergeReactRevision();

  ASSERT_TRUE(shadowTree.getCurrentReactRevision().has_value());
  EXPECT_EQ(shadowTree.getCurrentReactRevision()->rootShadowNode, root);

  EXPECT_TRUE(shadowTree.promoteReactRevision());
  shadowTree.mergeReactRevision();
  EXPECT_EQ(merges, 2);
  EXPECT_FALSE(shadowTree.getCurrentReactRevision().has_value());
}
