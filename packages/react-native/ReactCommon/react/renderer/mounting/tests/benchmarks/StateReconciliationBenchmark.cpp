/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <benchmark/benchmark.h>
#include <react/renderer/components/root/RootShadowNode.h>
#include <react/renderer/components/scrollview/ScrollViewShadowNode.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <react/renderer/mounting/MountingCoordinator.h>
#include <react/renderer/mounting/ShadowTree.h>
#include <react/renderer/mounting/ShadowTreeDelegate.h>
#include <react/utils/ContextContainer.h>
#include <memory>
#include <vector>

namespace facebook::react {

namespace {

using ShadowNodeList = std::vector<std::shared_ptr<const ShadowNode>>;

constexpr int kScrollViewCount = 200;

class NoopShadowTreeDelegate final : public ShadowTreeDelegate {
 public:
  RootShadowNode::Unshared shadowTreeWillCommit(
      const ShadowTree& /*shadowTree*/,
      const RootShadowNode::Shared& /*oldRootShadowNode*/,
      const RootShadowNode::Unshared& newRootShadowNode,
      const ShadowTree::CommitOptions& /*commitOptions*/) const override {
    return newRootShadowNode;
  }

  void shadowTreeDidFinishTransaction(
      std::shared_ptr<const MountingCoordinator> /*mountingCoordinator*/,
      bool /*mountSynchronously*/) const override {}

  void shadowTreeDidFinishReactCommit(
      const ShadowTree& /*shadowTree*/) const override {}
};

/*
 * A root with 200 scroll views, each with its own state. The state of one of
 * them was updated after React last rendered, so the trees React commits
 * carry its previous state.
 */
class StatefulTree {
 public:
  StatefulTree() : builder_(simpleComponentBuilder()) {
    std::vector<ElementFragment> children;
    scrollViews_.resize(kScrollViewCount);
    for (int i = 0; i < kScrollViewCount; ++i) {
      children.push_back(
          Element<ScrollViewShadowNode>()
              .surfaceId(1)
              .tag(static_cast<Tag>(10 + i))
              .reference(scrollViews_[i]));
    }
    builder_.build(
        Element<RootShadowNode>().surfaceId(1).tag(1).reference(root_).children(
            std::move(children)));

    auto& updatedScrollView = *scrollViews_[kScrollViewCount / 2];
    newerState_ = updatedScrollView.getComponentDescriptor().createState(
        updatedScrollView.getFamily(),
        std::make_shared<const ScrollViewState>());
  }

  const std::vector<std::shared_ptr<ScrollViewShadowNode>>& scrollViews()
      const {
    return scrollViews_;
  }

  // Commits the initial tree and then the state update to `shadowTree`
  void commitInitialTreeAndStateUpdate(ShadowTree& shadowTree) const {
    auto initialRoot =
        std::static_pointer_cast<RootShadowNode>(root_->ShadowNode::clone({}));
    shadowTree.commit(
        [&](const RootShadowNode& /*oldRootShadowNode*/) {
          return initialRoot;
        },
        {.enableStateReconciliation = false});
    auto& updatedFamily = scrollViews_[kScrollViewCount / 2]->getFamily();
    auto updatedRoot = std::static_pointer_cast<RootShadowNode>(
        root_->cloneTree(updatedFamily, [&](const ShadowNode& oldShadowNode) {
          return oldShadowNode.clone({.state = newerState_});
        }));
    shadowTree.commit(
        [&](const RootShadowNode& /*oldRootShadowNode*/) {
          return updatedRoot;
        },
        {.enableStateReconciliation = false});
  }

  // A tree as React renders it, with a new clone of every scroll view
  std::shared_ptr<RootShadowNode> reactRender() const {
    auto children = std::make_shared<ShadowNodeList>();
    children->reserve(kScrollViewCount);
    for (const auto& scrollView : scrollViews_) {
      children->push_back(scrollView->clone({}));
    }
    return std::static_pointer_cast<RootShadowNode>(
        root_->ShadowNode::clone({.children = children}));
  }

 private:
  ComponentBuilder builder_;
  std::shared_ptr<RootShadowNode> root_;
  std::vector<std::shared_ptr<ScrollViewShadowNode>> scrollViews_;
  State::Shared newerState_;
};

// Commits React renders of the tree, whose one outdated state the commit
// replaces with the newer one
void commitWithStateReconciliation(benchmark::State& state) {
  StatefulTree tree;
  ContextContainer contextContainer;
  NoopShadowTreeDelegate delegate;
  ShadowTree shadowTree{
      SurfaceId{1},
      LayoutConstraints{},
      LayoutContext{},
      delegate,
      contextContainer};
  tree.commitInitialTreeAndStateUpdate(shadowTree);

  // Alternate two renders so that every commit compares different nodes
  std::shared_ptr<RootShadowNode> renders[] = {
      tree.reactRender(), tree.reactRender()};
  size_t renderIndex = 0;
  for (auto _ : state) {
    auto root = std::static_pointer_cast<RootShadowNode>(
        renders[renderIndex++ % 2]->ShadowNode::clone({}));
    auto status = shadowTree.commit(
        [&](const RootShadowNode& /*oldRootShadowNode*/) { return root; },
        {.enableStateReconciliation = true});
    benchmark::DoNotOptimize(status);
  }
}

// Asks each scroll view's state whether a newer state replaced it
void checkForNewerStates(benchmark::State& state) {
  StatefulTree tree;
  ContextContainer contextContainer;
  NoopShadowTreeDelegate delegate;
  ShadowTree shadowTree{
      SurfaceId{1},
      LayoutConstraints{},
      LayoutContext{},
      delegate,
      contextContainer};
  tree.commitInitialTreeAndStateUpdate(shadowTree);

  std::vector<State::Shared> states;
  states.reserve(kScrollViewCount);
  int outdatedCount = 0;
  for (const auto& scrollView : tree.scrollViews()) {
    states.push_back(scrollView->getState());
    if (states.back()->getMostRecentStateIfObsolete() != nullptr) {
      ++outdatedCount;
    }
  }
  if (outdatedCount != 1) {
    state.SkipWithError("Expected exactly one outdated state");
    return;
  }
  for (auto _ : state) {
    for (const auto& scrollViewState : states) {
      benchmark::DoNotOptimize(scrollViewState->getMostRecentStateIfObsolete());
    }
  }
}

// Creates and mounts 200 views without state, as a commit does for new views
void createAndMountStatelessViews(benchmark::State& state) {
  ViewComponentDescriptor descriptor{ComponentDescriptorParameters{
      .eventDispatcher = EventDispatcher::Weak{},
      .contextContainer = std::make_shared<const ContextContainer>()}};
  std::vector<ShadowNodeFamily::Shared> families;
  families.reserve(kScrollViewCount);
  for (int i = 0; i < kScrollViewCount; ++i) {
    families.push_back(descriptor.createFamily(
        {.tag = static_cast<Tag>(1000 + i),
         .surfaceId = 1,
         .instanceHandle = nullptr}));
  }
  for (auto _ : state) {
    for (const auto& family : families) {
      auto view = descriptor.createShadowNode(
          ShadowNodeFragment{.props = ViewShadowNode::defaultSharedProps()},
          family);
      view->setMounted(true);
      benchmark::DoNotOptimize(view);
    }
  }
}

} // namespace

BENCHMARK(commitWithStateReconciliation);
BENCHMARK(checkForNewerStates);
BENCHMARK(createAndMountStatelessViews);

} // namespace facebook::react

BENCHMARK_MAIN();
