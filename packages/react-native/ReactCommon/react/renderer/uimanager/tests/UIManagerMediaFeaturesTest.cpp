/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <memory>
#include <optional>
#include <thread>

#include <folly/json.h>
#include <gtest/gtest.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/components/root/RootComponentDescriptor.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/core/MediaFeatures.h>
#include <react/renderer/uimanager/UIManager.h>
#include <react/renderer/uimanager/UIManagerCommitHook.h>

namespace facebook::react {

namespace {

const MediaFeatures kDark{.colorScheme = ColorScheme::Dark};

class ConditionalStyleValuesFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableConditionalStyleValues() override {
    return true;
  }

  bool enableCppPropsIteratorSetter() override {
    return true;
  }
};

class UIManagerMediaFeaturesTest : public ::testing::Test {
 protected:
  UIManagerMediaFeaturesTest() {
    ReactNativeFeatureFlags::dangerouslyReset();
    contextContainer_->insert(kMediaFeaturesStoreKey, store_);
  }

  ~UIManagerMediaFeaturesTest() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }

  std::unique_ptr<UIManager> createUIManager() {
    RuntimeExecutor runtimeExecutor =
        [](std::function<void(jsi::Runtime & runtime)>&& /*callback*/) {};
    return std::make_unique<UIManager>(runtimeExecutor, contextContainer_);
  }

  std::shared_ptr<ContextContainer> contextContainer_ =
      std::make_shared<ContextContainer>();
  std::shared_ptr<MediaFeaturesStore> store_ =
      std::make_shared<MediaFeaturesStore>();
};

} // namespace

TEST_F(UIManagerMediaFeaturesTest, setsTheMediaFeaturesOfTheStore) {
  ReactNativeFeatureFlags::override(
      std::make_unique<ConditionalStyleValuesFlags>());
  auto uiManager = createUIManager();

  uiManager->setMediaFeatures(kDark);
  EXPECT_EQ(store_->get(), kDark);
  EXPECT_EQ(getMediaFeatures(contextContainer_.get()), kDark);

  uiManager->setMediaFeatures({});
  EXPECT_EQ(store_->get(), MediaFeatures{});
}

TEST_F(UIManagerMediaFeaturesTest, doesNothingWhenTheFeatureFlagIsOff) {
  auto uiManager = createUIManager();

  uiManager->setMediaFeatures(kDark);
  EXPECT_EQ(store_->get(), MediaFeatures{});
}

namespace {

// Changes the media features on another thread, like the UI thread does,
// while a commit runs.
class SetMediaFeaturesDuringCommitHook : public UIManagerCommitHook {
 public:
  void commitHookWasRegistered(const UIManager& uiManager) noexcept override {
    uiManager_ = &uiManager;
  }

  void commitHookWasUnregistered(
      const UIManager& /*uiManager*/) noexcept override {
    uiManager_ = nullptr;
  }

  RootShadowNode::Unshared shadowTreeWillCommit(
      const ShadowTree& /*shadowTree*/,
      const std::shared_ptr<const RootShadowNode>& /*oldRootShadowNode*/,
      const RootShadowNode::Unshared& newRootShadowNode) noexcept override {
    if (mediaFeatures && uiManager_ != nullptr) {
      auto newMediaFeatures = *mediaFeatures;
      mediaFeatures.reset();
      std::thread([&] {
        uiManager_->setMediaFeatures(newMediaFeatures);
      }).join();
    }
    return newRootShadowNode;
  }

  std::optional<MediaFeatures> mediaFeatures;

 private:
  const UIManager* uiManager_{nullptr};
};

class CancelCommitHook : public UIManagerCommitHook {
 public:
  void commitHookWasRegistered(
      const UIManager& /*uiManager*/) noexcept override {}

  void commitHookWasUnregistered(
      const UIManager& /*uiManager*/) noexcept override {}

  RootShadowNode::Unshared shadowTreeWillCommit(
      const ShadowTree& /*shadowTree*/,
      const std::shared_ptr<const RootShadowNode>& /*oldRootShadowNode*/,
      const RootShadowNode::Unshared& newRootShadowNode) noexcept override {
    if (cancelNextCommit) {
      cancelNextCommit = false;
      return nullptr;
    }
    return newRootShadowNode;
  }

  bool cancelNextCommit{false};
};

class CommitBranchingFlags : public ConditionalStyleValuesFlags {
 public:
  bool enableFabricCommitBranching() override {
    return true;
  }
};

} // namespace

// Commits a view with conditional values to a surface.
class UIManagerMediaFeaturesCommitTest : public UIManagerMediaFeaturesTest {
 protected:
  explicit UIManagerMediaFeaturesCommitTest(
      std::unique_ptr<ReactNativeFeatureFlagsProvider> flags =
          std::make_unique<ConditionalStyleValuesFlags>()) {
    // Set the flags before the shadow tree reads them.
    ReactNativeFeatureFlags::override(std::move(flags));

    ComponentDescriptorProviderRegistry componentDescriptorProviderRegistry{};
    auto componentDescriptorRegistry =
        componentDescriptorProviderRegistry.createComponentDescriptorRegistry(
            ComponentDescriptorParameters{
                .eventDispatcher = EventDispatcher::Shared{},
                .contextContainer = contextContainer_,
                .flavor = nullptr});
    componentDescriptorProviderRegistry.add(
        concreteComponentDescriptorProvider<RootComponentDescriptor>());
    componentDescriptorProviderRegistry.add(
        concreteComponentDescriptorProvider<ViewComponentDescriptor>());

    uiManager_ = createUIManager();
    uiManager_->setComponentDescriptorRegistry(componentDescriptorRegistry);

    auto shadowTree = std::make_unique<ShadowTree>(
        surfaceId_,
        LayoutConstraints{},
        LayoutContext{},
        *uiManager_,
        *contextContainer_);
    shadowTree_ = shadowTree.get();
    uiManager_->startSurface(
        std::move(shadowTree),
        "test",
        folly::dynamic::object,
        DisplayMode::Visible);
  }

  ~UIManagerMediaFeaturesCommitTest() override {
    uiManager_->stopSurface(surfaceId_);
  }

  // A view with opacity 1 in light mode and 0.5 in dark mode.
  std::shared_ptr<const ShadowNode> createView() {
    return createView(R"json({
      "$conditional": {
        "opacity": {"default": 1, "@media (prefers-color-scheme: dark)": 0.5}
      }
    })json");
  }

  std::shared_ptr<const ShadowNode> createView(const char* json) {
    return createView(viewTag_, json);
  }

  std::shared_ptr<const ShadowNode> createView(Tag tag, const char* json) {
    return uiManager_->createNode(
        tag, "View", surfaceId_, RawProps(folly::parseJson(json)), nullptr);
  }

  void reactCommit(const std::shared_ptr<const ShadowNode>& view) {
    reactCommitChildren({view});
  }

  void reactCommitChildren(
      std::vector<std::shared_ptr<const ShadowNode>> views) {
    uiManager_->completeSurface(
        surfaceId_,
        std::make_shared<std::vector<std::shared_ptr<const ShadowNode>>>(
            std::move(views)),
        // The options of `completeRoot` in `UIManagerBinding`.
        {.enableStateReconciliation = true,
         .mountSynchronously = false,
         .source = ShadowTree::CommitSource::React});
  }

  std::shared_ptr<const ShadowNode> committedView() const {
    return shadowTree_->getCurrentRevision()
        .rootShadowNode->getChildren()
        .front();
  }

  Float committedOpacity() const {
    return static_cast<const ViewProps&>(*committedView()->getProps()).opacity;
  }

  SurfaceId surfaceId_{1};
  Tag viewTag_{42};
  std::unique_ptr<UIManager> uiManager_;
  ShadowTree* shadowTree_{nullptr};
};

TEST_F(UIManagerMediaFeaturesCommitTest, aChangeCommitsTheResolvedValues) {
  reactCommit(createView());
  EXPECT_FLOAT_EQ(committedOpacity(), 1);

  uiManager_->setMediaFeatures(kDark);
  EXPECT_FLOAT_EQ(committedOpacity(), 0.5);

  uiManager_->setMediaFeatures({});
  EXPECT_FLOAT_EQ(committedOpacity(), 1);
}

TEST_F(UIManagerMediaFeaturesCommitTest, theSameMediaFeaturesDoNotCommit) {
  reactCommit(createView());
  auto revisionNumber = shadowTree_->getCurrentRevision().number;

  uiManager_->setMediaFeatures({});
  EXPECT_EQ(shadowTree_->getCurrentRevision().number, revisionNumber);
}

TEST_F(UIManagerMediaFeaturesCommitTest, reactCommitResolvesAChangeBeforeIt) {
  auto view = createView();
  reactCommit(view);
  EXPECT_FLOAT_EQ(committedOpacity(), 1);

  // React still holds the view that is resolved for light mode.
  uiManager_->setMediaFeatures(kDark);
  reactCommit(view);
  EXPECT_FLOAT_EQ(committedOpacity(), 0.5);

  uiManager_->setMediaFeatures({});
  reactCommit(view);
  EXPECT_FLOAT_EQ(committedOpacity(), 1);
}

TEST_F(UIManagerMediaFeaturesCommitTest, reactCommitResolvesAChangeDuringIt) {
  auto view = createView();
  reactCommit(view);
  EXPECT_FLOAT_EQ(committedOpacity(), 1);

  // React commits its light view again. During that commit, the color scheme
  // changes and its update commits first, so the React commit runs again.
  SetMediaFeaturesDuringCommitHook commitHook;
  commitHook.mediaFeatures = kDark;
  uiManager_->registerCommitHook(commitHook);
  reactCommit(view);
  uiManager_->unregisterCommitHook(commitHook);

  EXPECT_FALSE(commitHook.mediaFeatures.has_value());
  EXPECT_FLOAT_EQ(committedOpacity(), 0.5);
}

TEST_F(
    UIManagerMediaFeaturesCommitTest,
    firstConditionalViewResolvesAChangeDuringItsCommit) {
  // The committed tree has no conditional values yet, only the React commit.
  SetMediaFeaturesDuringCommitHook commitHook;
  commitHook.mediaFeatures = kDark;
  uiManager_->registerCommitHook(commitHook);
  reactCommit(createView());
  uiManager_->unregisterCommitHook(commitHook);

  EXPECT_FALSE(commitHook.mediaFeatures.has_value());
  EXPECT_FLOAT_EQ(committedOpacity(), 0.5);
}

TEST_F(
    UIManagerMediaFeaturesCommitTest,
    aCancelledReactCommitDoesNotKeepTheChange) {
  auto view = createView();
  reactCommit(view);
  uiManager_->setMediaFeatures(kDark);
  EXPECT_FLOAT_EQ(committedOpacity(), 0.5);

  // The next React commit is cancelled, so the next one must resolve again.
  CancelCommitHook commitHook;
  commitHook.cancelNextCommit = true;
  uiManager_->registerCommitHook(commitHook);
  reactCommit(view);
  uiManager_->unregisterCommitHook(commitHook);
  EXPECT_FALSE(commitHook.cancelNextCommit);

  reactCommit(view);
  EXPECT_FLOAT_EQ(committedOpacity(), 0.5);
}

TEST_F(UIManagerMediaFeaturesCommitTest, aCommitOfAnOlderTreeResolvesAChange) {
  reactCommit(createView());
  auto olderRootShadowNode = shadowTree_->getCurrentRevision().rootShadowNode;

  uiManager_->setMediaFeatures(kDark);
  EXPECT_FLOAT_EQ(committedOpacity(), 0.5);

  // Like `updateShadowTree`, which commits a tree that it made earlier.
  shadowTree_->commit(
      [&](const RootShadowNode& /*oldRootShadowNode*/) {
        return std::make_shared<RootShadowNode>(
            *olderRootShadowNode, ShadowNodeFragment{});
      },
      {});
  EXPECT_FLOAT_EQ(committedOpacity(), 0.5);
}

TEST_F(
    UIManagerMediaFeaturesCommitTest,
    aChangeDoesNotCloneViewsWithoutConditionalValues) {
  reactCommit(createView(R"({"opacity": 1})"));
  auto revisionBeforeChange = shadowTree_->getCurrentRevision();

  // The change commits only a new root.
  uiManager_->setMediaFeatures(kDark);
  auto revision = shadowTree_->getCurrentRevision();
  EXPECT_EQ(revision.number, revisionBeforeChange.number + 1);
  EXPECT_EQ(
      committedView(),
      revisionBeforeChange.rootShadowNode->getChildren().front());
}

TEST_F(UIManagerMediaFeaturesCommitTest, aChangeKeepsThePropsOfOtherViews) {
  auto conditionalView = createView();
  auto plainView = uiManager_->createNode(
      viewTag_ + 1,
      "View",
      surfaceId_,
      RawProps(folly::parseJson(R"({"opacity": 1})")),
      nullptr);
  uiManager_->completeSurface(
      surfaceId_,
      std::make_shared<std::vector<std::shared_ptr<const ShadowNode>>>(
          std::vector<std::shared_ptr<const ShadowNode>>{
              conditionalView, plainView}),
      {.enableStateReconciliation = true,
       .mountSynchronously = false,
       .source = ShadowTree::CommitSource::React});
  auto childrenBeforeChange =
      shadowTree_->getCurrentRevision().rootShadowNode->getChildren();

  uiManager_->setMediaFeatures(kDark);
  const auto& children =
      shadowTree_->getCurrentRevision().rootShadowNode->getChildren();
  EXPECT_FLOAT_EQ(committedOpacity(), 0.5);
  // Layout can clone the other view, but its props stay the same.
  EXPECT_EQ(children[1]->getProps(), childrenBeforeChange[1]->getProps());
}

bool hasConditionalChildren(const ShadowNode& shadowNode) {
  return shadowNode.getTraits().check(
      ShadowNodeTraits::Trait::ChildrenHaveConditionalValues);
}

// The root has a plain parent with a conditional view, and a plain view.
TEST_F(
    UIManagerMediaFeaturesCommitTest,
    theTraitMarksTheAncestorsOfConditionalViews) {
  auto parent = createView(viewTag_ + 1, R"({"opacity": 1})");
  uiManager_->appendChild(parent, createView());
  auto plainView = createView(viewTag_ + 2, R"({"opacity": 1})");
  reactCommitChildren({parent, plainView});

  const auto& root = *shadowTree_->getCurrentRevision().rootShadowNode;
  EXPECT_TRUE(hasConditionalChildren(root));
  EXPECT_TRUE(hasConditionalChildren(*root.getChildren()[0]));
  EXPECT_FALSE(root.getChildren()[0]->getChildren()[0]->getTraits().check(
      ShadowNodeTraits::Trait::ChildrenHaveConditionalValues));
  EXPECT_TRUE(
      root.getChildren()[0]->getChildren()[0]->subtreeHasConditionalValues());
  EXPECT_FALSE(root.getChildren()[1]->subtreeHasConditionalValues());
}

TEST_F(UIManagerMediaFeaturesCommitTest, theTraitIsRemovedWithTheLastView) {
  auto parent = createView(viewTag_ + 1, R"({"opacity": 1})");
  uiManager_->appendChild(parent, createView());
  reactCommitChildren({parent});
  EXPECT_TRUE(hasConditionalChildren(
      *shadowTree_->getCurrentRevision().rootShadowNode));

  // React replaces the children of the parent with a plain view.
  auto newParent = uiManager_->cloneNode(
      *parent,
      std::make_shared<std::vector<std::shared_ptr<const ShadowNode>>>(
          std::vector<std::shared_ptr<const ShadowNode>>{
              createView(viewTag_ + 2, R"({"opacity": 1})")}),
      RawProps());
  reactCommitChildren({newParent});

  const auto& root = *shadowTree_->getCurrentRevision().rootShadowNode;
  EXPECT_FALSE(hasConditionalChildren(root));
  EXPECT_FALSE(root.getChildren()[0]->subtreeHasConditionalValues());
}

TEST_F(UIManagerMediaFeaturesCommitTest, aChangeResolvesANestedView) {
  auto parent = createView(viewTag_ + 1, R"({"opacity": 1})");
  uiManager_->appendChild(parent, createView());
  reactCommitChildren({parent});

  auto nestedOpacity = [&]() {
    const auto& view = *shadowTree_->getCurrentRevision()
                            .rootShadowNode->getChildren()[0]
                            ->getChildren()[0];
    return static_cast<const ViewProps&>(*view.getProps()).opacity;
  };
  EXPECT_FLOAT_EQ(nestedOpacity(), 1);

  uiManager_->setMediaFeatures(kDark);
  EXPECT_FLOAT_EQ(nestedOpacity(), 0.5);
}

class UIManagerMediaFeaturesBranchingTest
    : public UIManagerMediaFeaturesCommitTest {
 protected:
  UIManagerMediaFeaturesBranchingTest()
      : UIManagerMediaFeaturesCommitTest(
            std::make_unique<CommitBranchingFlags>()) {}
};

// With commit branching, a React commit is put on screen by a later merge.
TEST_F(UIManagerMediaFeaturesBranchingTest, mergeKeepsAChangeBeforeIt) {
  auto view = createView();
  reactCommit(view);
  shadowTree_->promoteReactRevision();
  shadowTree_->mergeReactRevision();
  EXPECT_FLOAT_EQ(committedOpacity(), 1);

  // React commits its light view again, and the change comes before the merge.
  reactCommit(view);
  shadowTree_->promoteReactRevision();
  uiManager_->setMediaFeatures(kDark);
  EXPECT_FLOAT_EQ(committedOpacity(), 0.5);

  shadowTree_->mergeReactRevision();
  EXPECT_FLOAT_EQ(committedOpacity(), 0.5);
}

} // namespace facebook::react
