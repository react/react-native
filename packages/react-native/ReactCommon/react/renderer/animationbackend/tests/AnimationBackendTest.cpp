/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/animationbackend/AnimatedPropsBuilder.h>
#include <react/renderer/animationbackend/AnimationBackend.h>
#include <react/renderer/components/root/RootComponentDescriptor.h>
#include <react/renderer/components/root/RootShadowNode.h>
#include <react/renderer/components/text/TextShadowNode.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <react/renderer/mounting/ShadowTree.h>
#include <react/renderer/uimanager/UIManager.h>
#include <react/renderer/uimanager/UIManagerDelegate.h>
#include <react/utils/ContextContainer.h>
#include <atomic>
#include <thread>

namespace facebook::react {

namespace {

class FabricCommitBranchingEnabled : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableFabricCommitBranching() override {
    return true;
  }
};

class TestAnimationChoreographer : public AnimationChoreographer {
 public:
  void resume() override {}
  void pause() override {}
};

class RecordingUIManagerDelegate : public UIManagerDelegate {
 public:
  std::unordered_map<Tag, folly::dynamic> synchronousUpdates;

  void uiManagerShouldSynchronouslyUpdateViewOnUIThread(
      Tag tag,
      const folly::dynamic& props) override {
    synchronousUpdates.emplace(tag, props);
  }

  void uiManagerShouldSynchronouslyUpdateAnimatedProps(
      const std::unordered_map<Tag, AnimatedProps>& /*updates*/) override {}
  void uiManagerDidFinishTransaction(
      std::shared_ptr<const MountingCoordinator> /*mountingCoordinator*/,
      bool /*mountSynchronously*/) override {}
  void uiManagerDidCreateShadowNode(const ShadowNode& /*shadowNode*/) override {
  }
  void uiManagerDidDispatchCommand(
      const std::shared_ptr<const ShadowNode>& /*shadowNode*/,
      const std::string& /*commandName*/,
      const folly::dynamic& /*args*/) override {}
  void uiManagerDidSendAccessibilityEvent(
      const std::shared_ptr<const ShadowNode>& /*shadowNode*/,
      const std::string& /*eventType*/) override {}
  void uiManagerDidSetIsJSResponder(
      const std::shared_ptr<const ShadowNode>& /*shadowNode*/,
      bool /*isJSResponder*/,
      bool /*blockNativeResponder*/) override {}
  void uiManagerDidUpdateShadowTree(
      const std::unordered_map<Tag, folly::dynamic>& /*tagToProps*/) override {}
  void uiManagerShouldAddEventListener(
      std::shared_ptr<const EventListener> /*listener*/) override {}
  void uiManagerShouldRemoveEventListener(
      const std::shared_ptr<const EventListener>& /*listener*/) override {}
  void uiManagerDidStartSurface(const ShadowTree& /*shadowTree*/) override {}
  void uiManagerDidFinishReactCommit(
      const ShadowTree& /*shadowTree*/) override {}
  void uiManagerShouldAddOnSurfaceStartCallback(
      OnSurfaceStartCallback&& /*callback*/) override {}
  void uiManagerDidCaptureViewSnapshot(Tag /*tag*/, SurfaceId /*surfaceId*/)
      override {}
  void uiManagerDidSetViewSnapshot(
      Tag /*sourceTag*/,
      Tag /*targetTag*/,
      SurfaceId /*surfaceId*/) override {}
  void uiManagerDidClearPendingSnapshots() override {}
};

} // namespace

class AnimationBackendTest : public ::testing::Test {
 protected:
  std::shared_ptr<ContextContainer> contextContainer =
      std::make_shared<ContextContainer>();
  ComponentBuilder builder = simpleComponentBuilder(contextContainer);
  std::shared_ptr<ViewShadowNode> node =
      builder.build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  RecordingUIManagerDelegate delegate;
  std::shared_ptr<UIManager> uiManager = std::make_shared<UIManager>(
      [](std::function<void(jsi::Runtime&)>&& /*callback*/) {},
      contextContainer);
  std::shared_ptr<AnimationBackend> backend;

  void SetUp() override {
    ReactNativeFeatureFlags::dangerouslyReset();
    uiManager->setDelegate(&delegate);
    backend = std::make_shared<AnimationBackend>(
        std::make_shared<TestAnimationChoreographer>(), uiManager);
  }

  void TearDown() override {
    backend.reset();
    uiManager->setDelegate(nullptr);
    ReactNativeFeatureFlags::dangerouslyReset();
  }
};

TEST_F(AnimationBackendTest, layoutViewWritesNonLayoutPropsSynchronously) {
  backend->pushAnimationMutations([this](AnimationTimestamp /*timestamp*/) {
    AnimatedPropsBuilder propsBuilder;
    propsBuilder.setWidth(yoga::StyleSizeLength::points(100));
    propsBuilder.setOpacity(0.5);
    AnimationMutations mutations;
    mutations.batch.push_back(
        AnimationMutation{
            .tag = 10,
            .family = node->getFamilyShared(),
            .props = propsBuilder.get(),
            .hasLayoutUpdates = true});
    return mutations;
  });

  ASSERT_EQ(delegate.synchronousUpdates.size(), 1u);
  folly::dynamic expected = folly::dynamic::object("opacity", 0.5);
  EXPECT_EQ(delegate.synchronousUpdates.at(10), expected);
}

TEST_F(AnimationBackendTest, textOnlyMutationIsNotWrittenDirectly) {
  backend->pushAnimationMutations([this](AnimationTimestamp /*timestamp*/) {
    AnimatedPropsBuilder propsBuilder;
    propsBuilder.setText("text");
    AnimationMutations mutations;
    mutations.batch.push_back(
        AnimationMutation{
            .tag = node->getTag(),
            .family = node->getFamilyShared(),
            .props = propsBuilder.get(),
            .hasLayoutUpdates = false});
    return mutations;
  });

  EXPECT_TRUE(delegate.synchronousUpdates.empty());
}

TEST_F(AnimationBackendTest, commitOnlyMutationIsNotWrittenDirectly) {
  backend->pushAnimationMutations([this](AnimationTimestamp /*timestamp*/) {
    AnimatedPropsBuilder propsBuilder;
    folly::dynamic props = folly::dynamic::object("color", 0xff0000);
    propsBuilder.storeDynamic(props);
    AnimationMutations mutations;
    mutations.batch.push_back(
        AnimationMutation{
            .tag = node->getTag(),
            .family = node->getFamilyShared(),
            .props = propsBuilder.get(),
            .commitOnly = true});
    return mutations;
  });

  EXPECT_TRUE(delegate.synchronousUpdates.empty());
}

TEST_F(
    AnimationBackendTest,
    commitOnlyMutationKeepsTheWholeViewBatchOffTheDirectPath) {
  backend->pushAnimationMutations([this](AnimationTimestamp /*timestamp*/) {
    AnimatedPropsBuilder directPropsBuilder;
    folly::dynamic directProps =
        folly::dynamic::object("backgroundColor", 0x00ff00);
    directPropsBuilder.storeDynamic(directProps);
    AnimatedPropsBuilder commitOnlyPropsBuilder;
    folly::dynamic commitOnlyProps = folly::dynamic::object("color", 0xff0000);
    commitOnlyPropsBuilder.storeDynamic(commitOnlyProps);

    AnimationMutations mutations;
    mutations.batch.push_back(
        AnimationMutation{
            .tag = node->getTag(),
            .family = node->getFamilyShared(),
            .props = directPropsBuilder.get()});
    mutations.batch.push_back(
        AnimationMutation{
            .tag = node->getTag(),
            .family = node->getFamilyShared(),
            .props = commitOnlyPropsBuilder.get(),
            .commitOnly = true});
    return mutations;
  });

  EXPECT_TRUE(delegate.synchronousUpdates.empty());
}

TEST_F(
    AnimationBackendTest,
    commitOnlyMutationPacksOverridePropsBeforeCommitConsumesRawProps) {
  ReactNativeFeatureFlags::override(
      std::make_unique<FabricCommitBranchingEnabled>());
  backend->pushAnimationMutations([this](AnimationTimestamp /*timestamp*/) {
    AnimatedPropsBuilder directPropsBuilder;
    directPropsBuilder.setOpacity(0.8);
    AnimatedPropsBuilder commitOnlyPropsBuilder;
    folly::dynamic commitOnlyProps = folly::dynamic::object("color", 0xff0000);
    commitOnlyPropsBuilder.storeDynamic(commitOnlyProps);

    AnimationMutations mutations;
    mutations.batch.push_back(
        AnimationMutation{
            .tag = node->getTag(),
            .family = node->getFamilyShared(),
            .props = directPropsBuilder.get()});
    mutations.batch.push_back(
        AnimationMutation{
            .tag = node->getTag(),
            .family = node->getFamilyShared(),
            .props = commitOnlyPropsBuilder.get(),
            .commitOnly = true});
    return mutations;
  });

  ASSERT_EQ(delegate.synchronousUpdates.size(), 1u);
  const auto& directProps = delegate.synchronousUpdates.at(node->getTag());
  EXPECT_EQ(directProps.size(), 1u);
  EXPECT_NEAR(directProps["opacity"].asDouble(), 0.8, 1e-6);
}

TEST_F(
    AnimationBackendTest,
    concurrentCommitsAndRegistryClearDoNotCorruptHeap) {
  constexpr SurfaceId kSurfaceId = 1;
  constexpr int kNumViews = 32;
  constexpr int kIterations = 200;

  std::vector<std::shared_ptr<ViewShadowNode>> views(kNumViews);
  std::vector<ElementFragment> childElements;
  childElements.reserve(kNumViews);
  for (int i = 0; i < kNumViews; ++i) {
    childElements.push_back(
        Element<ViewShadowNode>()
            .surfaceId(kSurfaceId)
            .tag(100 + i)
            .reference(views[i]));
  }

  std::shared_ptr<RootShadowNode> initialRoot;
  builder.build(
      Element<RootShadowNode>()
          .surfaceId(kSurfaceId)
          .tag(1)
          .reference(initialRoot)
          .children(std::move(childElements)));

  auto localUiManager = std::make_shared<UIManager>(
      [](std::function<void(jsi::Runtime&)>&& /*callback*/) {},
      contextContainer);
  RecordingUIManagerDelegate localDelegate;
  localUiManager->setDelegate(&localDelegate);

  auto shadowTree = std::make_unique<ShadowTree>(
      kSurfaceId,
      LayoutConstraints{},
      LayoutContext{},
      *localUiManager,
      *contextContainer);
  auto* shadowTreePtr = shadowTree.get();

  shadowTree->commit(
      [&initialRoot](const RootShadowNode& /*oldRootShadowNode*/) {
        return initialRoot;
      },
      {.mountSynchronously = true});

  localUiManager->startEmptySurface(std::move(shadowTree));
  auto localBackend = std::make_shared<AnimationBackend>(
      std::make_shared<TestAnimationChoreographer>(), localUiManager);
  localUiManager->unstable_setAnimationBackend(localBackend);

  std::atomic<bool> start{false};

  std::thread mainThread([&]() {
    while (!start.load(std::memory_order_acquire)) {
    }
    for (int iter = 0; iter < kIterations; ++iter) {
      localBackend->pushAnimationMutations(
          [&, iter](AnimationTimestamp /*ts*/) {
            AnimationMutations mutations;
            for (int i = 0; i < kNumViews; ++i) {
              AnimatedPropsBuilder propsBuilder;
              propsBuilder.setOpacity(
                  static_cast<Float>((iter + i) % 100) / 100.0f);
              folly::dynamic raw = folly::dynamic::object(
                  "opacity", (iter + i) % 100 / 100.0)("zIndex", iter + i);
              propsBuilder.storeDynamic(raw);
              mutations.batch.push_back(
                  AnimationMutation{
                      .tag = views[i]->getTag(),
                      .family = views[i]->getFamilyShared(),
                      .props = propsBuilder.get(),
                      .hasLayoutUpdates = false});
            }
            return mutations;
          });

      shadowTreePtr->commit(
          [](const RootShadowNode& oldRootShadowNode) {
            return std::make_shared<RootShadowNode>(
                oldRootShadowNode, ShadowNodeFragment{});
          },
          {
              .mountSynchronously = true,
              .source = ShadowTreeCommitSource::ReactRevisionMerge,
          });
    }
  });

  std::thread jsThread([&]() {
    while (!start.load(std::memory_order_acquire)) {
    }
    for (int iter = 0; iter < kIterations * 2; ++iter) {
      shadowTreePtr->commit(
          [](const RootShadowNode& oldRootShadowNode) {
            return std::make_shared<RootShadowNode>(
                oldRootShadowNode, ShadowNodeFragment{});
          },
          {
              .mountSynchronously = false,
              .source = (iter % 2 == 0)
                  ? ShadowTreeCommitSource::React
                  : ShadowTreeCommitSource::AnimationEndSync,
          });
      localBackend->clearRegistry(kSurfaceId);
    }
  });

  start.store(true, std::memory_order_release);
  mainThread.join();
  jsThread.join();

  localUiManager->stopSurface(kSurfaceId);
  localUiManager->setDelegate(nullptr);
}

TEST_F(AnimationBackendTest, destroyingBackendUnregistersCommitHook) {
  constexpr SurfaceId kSurfaceId = 2;
  std::shared_ptr<RootShadowNode> initialRoot;
  builder.build(
      Element<RootShadowNode>()
          .surfaceId(kSurfaceId)
          .tag(1)
          .reference(initialRoot));

  auto localUiManager = std::make_shared<UIManager>(
      [](std::function<void(jsi::Runtime&)>&& /*callback*/) {},
      contextContainer);
  RecordingUIManagerDelegate localDelegate;
  localUiManager->setDelegate(&localDelegate);

  auto shadowTree = std::make_unique<ShadowTree>(
      kSurfaceId,
      LayoutConstraints{},
      LayoutContext{},
      *localUiManager,
      *contextContainer);
  auto* shadowTreePtr = shadowTree.get();
  localUiManager->startEmptySurface(std::move(shadowTree));

  {
    auto temporaryBackend = std::make_shared<AnimationBackend>(
        std::make_shared<TestAnimationChoreographer>(), localUiManager);
  }

  auto status = shadowTreePtr->commit(
      [&initialRoot](const RootShadowNode& /*oldRootShadowNode*/) {
        return initialRoot;
      },
      {.source = ShadowTreeCommitSource::React});
  EXPECT_EQ(status, ShadowTree::CommitStatus::Succeeded);

  localUiManager->stopSurface(kSurfaceId);
  localUiManager->setDelegate(nullptr);
}

TEST_F(AnimationBackendTest, skipsTypedViewPropsForNonViewShadowNodes) {
  constexpr SurfaceId kSurfaceId = 3;
  std::shared_ptr<TextShadowNode> textNode;
  std::shared_ptr<RootShadowNode> initialRoot;
  builder.build(
      Element<RootShadowNode>()
          .surfaceId(kSurfaceId)
          .tag(1)
          .reference(initialRoot)
          .children({Element<TextShadowNode>()
                         .surfaceId(kSurfaceId)
                         .tag(20)
                         .reference(textNode)}));

  auto localUiManager = std::make_shared<UIManager>(
      [](std::function<void(jsi::Runtime&)>&& /*callback*/) {},
      contextContainer);
  RecordingUIManagerDelegate localDelegate;
  localUiManager->setDelegate(&localDelegate);

  auto shadowTree = std::make_unique<ShadowTree>(
      kSurfaceId,
      LayoutConstraints{},
      LayoutContext{},
      *localUiManager,
      *contextContainer);
  auto* shadowTreePtr = shadowTree.get();

  shadowTree->commit(
      [&initialRoot](const RootShadowNode& /*oldRootShadowNode*/) {
        return initialRoot;
      },
      {.mountSynchronously = true});

  localUiManager->startEmptySurface(std::move(shadowTree));
  auto localBackend = std::make_shared<AnimationBackend>(
      std::make_shared<TestAnimationChoreographer>(), localUiManager);

  localBackend->pushAnimationMutations([&textNode](AnimationTimestamp /*ts*/) {
    AnimatedPropsBuilder propsBuilder;
    propsBuilder.setOpacity(0.5);
    AnimationMutations mutations;
    mutations.batch.push_back(
        AnimationMutation{
            .tag = textNode->getTag(),
            .family = textNode->getFamilyShared(),
            .props = propsBuilder.get(),
            .hasLayoutUpdates = true});
    return mutations;
  });

  auto status = shadowTreePtr->commit(
      [](const RootShadowNode& oldRootShadowNode) {
        return std::make_shared<RootShadowNode>(
            oldRootShadowNode, ShadowNodeFragment{});
      },
      {.source = ShadowTreeCommitSource::React});
  EXPECT_EQ(status, ShadowTree::CommitStatus::Succeeded);

  localUiManager->stopSurface(kSurfaceId);
  localUiManager->setDelegate(nullptr);
}

TEST_F(
    AnimationBackendTest,
    clonesTypedPropsThroughComponentDescriptorWithoutMutatingDefaultProps) {
  constexpr SurfaceId kSurfaceId = 4;
  std::shared_ptr<ViewShadowNode> viewNode;
  std::shared_ptr<RootShadowNode> initialRoot;
  builder.build(
      Element<RootShadowNode>()
          .surfaceId(kSurfaceId)
          .tag(1)
          .reference(initialRoot)
          .children({Element<ViewShadowNode>()
                         .surfaceId(kSurfaceId)
                         .tag(30)
                         .reference(viewNode)}));

  ASSERT_EQ(viewNode->getProps(), ViewShadowNode::defaultSharedProps());
  ASSERT_EQ(ViewShadowNode::defaultSharedProps()->opacity, 1.0f);

  auto localUiManager = std::make_shared<UIManager>(
      [](std::function<void(jsi::Runtime&)>&& /*callback*/) {},
      contextContainer);
  RecordingUIManagerDelegate localDelegate;
  localUiManager->setDelegate(&localDelegate);

  auto shadowTree = std::make_unique<ShadowTree>(
      kSurfaceId,
      LayoutConstraints{},
      LayoutContext{},
      *localUiManager,
      *contextContainer);
  auto* shadowTreePtr = shadowTree.get();

  shadowTree->commit(
      [&initialRoot](const RootShadowNode& /*oldRootShadowNode*/) {
        return initialRoot;
      },
      {.mountSynchronously = true});

  localUiManager->startEmptySurface(std::move(shadowTree));
  auto localBackend = std::make_shared<AnimationBackend>(
      std::make_shared<TestAnimationChoreographer>(), localUiManager);

  localBackend->pushAnimationMutations([&viewNode](AnimationTimestamp /*ts*/) {
    AnimatedPropsBuilder propsBuilder;
    propsBuilder.setOpacity(0.4f);
    propsBuilder.setWidth(yoga::StyleSizeLength::points(120.0f));
    propsBuilder.setHeight(yoga::StyleSizeLength::percent(50.0f));
    CascadedRectangleEdges<yoga::StyleLength> margin;
    margin.left = yoga::StyleLength::points(12.0f);
    propsBuilder.setMargin(margin);
    CascadedBorderRadii radii;
    radii.topLeft = ValueUnit(25.0f, UnitType::Percent);
    propsBuilder.setBorderRadii(radii);
    TransformOrigin origin;
    origin.xy[0] = ValueUnit(50.0f, UnitType::Percent);
    origin.xy[1] = ValueUnit(10.0f, UnitType::Point);
    origin.z = 5.0f;
    propsBuilder.setTransformOrigin(origin);
    propsBuilder.setZIndex(7);
    propsBuilder.setDisplay(yoga::Display::None);

    AnimationMutations mutations;
    mutations.batch.push_back(
        AnimationMutation{
            .tag = viewNode->getTag(),
            .family = viewNode->getFamilyShared(),
            .props = propsBuilder.get(),
            .hasLayoutUpdates = true});
    return mutations;
  });

  auto verifyProps = [&](const RootShadowNode& root) {
    ASSERT_EQ(root.getChildren().size(), 1);
    auto clonedViewProps = std::dynamic_pointer_cast<const BaseViewProps>(
        root.getChildren()[0]->getProps());
    ASSERT_NE(clonedViewProps, nullptr);
    EXPECT_NE(clonedViewProps, ViewShadowNode::defaultSharedProps());
    EXPECT_FLOAT_EQ(clonedViewProps->opacity, 0.4f);
    EXPECT_EQ(
        clonedViewProps->yogaStyle.dimension(yoga::Dimension::Width),
        yoga::StyleSizeLength::points(120.0f));
    EXPECT_EQ(
        clonedViewProps->yogaStyle.dimension(yoga::Dimension::Height),
        yoga::StyleSizeLength::percent(50.0f));
    EXPECT_EQ(
        clonedViewProps->yogaStyle.margin(yoga::Edge::Left),
        yoga::StyleLength::points(12.0f));
    EXPECT_EQ(
        clonedViewProps->borderRadii.topLeft,
        ValueUnit(25.0f, UnitType::Percent));
    EXPECT_EQ(
        clonedViewProps->transformOrigin.xy[0],
        ValueUnit(50.0f, UnitType::Percent));
    EXPECT_EQ(
        clonedViewProps->transformOrigin.xy[1],
        ValueUnit(10.0f, UnitType::Point));
    EXPECT_FLOAT_EQ(clonedViewProps->transformOrigin.z, 5.0f);
    EXPECT_EQ(clonedViewProps->zIndex, 7);
    EXPECT_EQ(clonedViewProps->yogaStyle.display(), yoga::Display::None);
    EXPECT_EQ(ViewShadowNode::defaultSharedProps()->opacity, 1.0f);
    EXPECT_EQ(
        ViewShadowNode::defaultSharedProps()->yogaStyle.display(),
        yoga::Display::Flex);
  };

  verifyProps(*shadowTreePtr->getCurrentRevision().rootShadowNode);

  auto status = shadowTreePtr->commit(
      [&initialRoot](const RootShadowNode& /*oldRootShadowNode*/) {
        return std::make_shared<RootShadowNode>(
            *initialRoot, ShadowNodeFragment{});
      },
      {.source = ShadowTreeCommitSource::React});
  EXPECT_EQ(status, ShadowTree::CommitStatus::Succeeded);
  verifyProps(*shadowTreePtr->getCurrentRevision().rootShadowNode);

  // Replacing BORDER_RADII with only `all` set must clear previously-set
  // per-corner radii from the prior frame.
  localBackend->pushAnimationMutations([&viewNode](AnimationTimestamp /*ts*/) {
    AnimatedPropsBuilder propsBuilder;
    CascadedBorderRadii radii;
    radii.all = ValueUnit(5.0f, UnitType::Point);
    propsBuilder.setBorderRadii(radii);
    AnimationMutations mutations;
    mutations.batch.push_back(
        AnimationMutation{
            .tag = viewNode->getTag(),
            .family = viewNode->getFamilyShared(),
            .props = propsBuilder.get(),
            .hasLayoutUpdates = true});
    return mutations;
  });

  auto replacedRadiiProps = std::dynamic_pointer_cast<const BaseViewProps>(
      shadowTreePtr->getCurrentRevision()
          .rootShadowNode->getChildren()[0]
          ->getProps());
  ASSERT_NE(replacedRadiiProps, nullptr);
  EXPECT_EQ(replacedRadiiProps->borderRadii.topLeft, std::nullopt);
  EXPECT_EQ(
      replacedRadiiProps->borderRadii.all, ValueUnit(5.0f, UnitType::Point));

  localUiManager->stopSurface(kSurfaceId);
  localUiManager->setDelegate(nullptr);
}

} // namespace facebook::react
