/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/components/root/RootComponentDescriptor.h>
#include <react/renderer/components/root/RootShadowNode.h>
#include <react/renderer/mounting/ShadowTree.h>
#include <atomic>
#include <thread>
#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/animationbackend/BinaryAnimatedProps.h>
#endif
#ifdef RN_SERIALIZABLE_STATE
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#endif
#include <react/renderer/animationbackend/AnimatedPropsBuilder.h>
#include <react/renderer/animationbackend/AnimationBackend.h>
#include <react/renderer/components/root/RootComponentDescriptor.h>
#include <react/renderer/components/root/RootShadowNode.h>
#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/animationbackend/AnimationFrame.h>
#include <react/renderer/animationbackend/BinaryAnimatedProps.h>
#endif
#include <react/renderer/components/text/TextShadowNode.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <react/renderer/uimanager/UIManager.h>
#include <react/renderer/uimanager/UIManagerDelegate.h>
#include <react/utils/ContextContainer.h>

namespace facebook::react {

namespace {

class TestAnimationChoreographer : public AnimationChoreographer {
 public:
  void resume() override {}
  void pause() override {}
};

class RecordingUIManagerDelegate : public UIManagerDelegate {
 public:
  std::unordered_map<Tag, folly::dynamic> synchronousUpdates;
  std::vector<OnSurfaceStartCallback> surfaceStartCallbacks;
#ifdef RN_SERIALIZABLE_STATE
  std::function<void(const AnimationFrame&)> onRecords;
  std::function<void()> onRelease;
  void uiManagerShouldReleaseAnimatedRecords() override {
    if (onRelease)
      onRelease();
  }
  void uiManagerShouldSynchronouslyUpdateAnimatedRecords(
      const AnimationFrame& frame) override {
    if (!frame.empty()) {
      synchronousBatchCount++;
      for (const auto& slot : frame.records.slots) {
        auto records = frame.records.records(slot);
        binaryUpdates[slot.tag].assign(records.begin(), records.end());
      }
    }
    if (onRecords)
      onRecords(frame);
  }
  size_t synchronousBatchCount{0};
  std::unordered_map<Tag, std::vector<int32_t>> binaryUpdates;
#endif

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
      OnSurfaceStartCallback&& callback) override {
    surfaceStartCallbacks.push_back(std::move(callback));
  }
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
    uiManager->setDelegate(&delegate);
    backend = std::make_shared<AnimationBackend>(
        std::make_shared<TestAnimationChoreographer>(), uiManager);
  }

  void TearDown() override {
    backend.reset();
    uiManager->setDelegate(nullptr);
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

#ifdef RN_SERIALIZABLE_STATE
class BinaryBackendFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableBinaryPropsAndroid() override {
    return true;
  }
  bool enablePropsUpdateReconciliationAndroid() override {
    return true;
  }
};

TEST_F(
    AnimationBackendTest,
    BinaryLastCallbackStopReleasesBuffersWithoutAnotherFrame) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<BinaryBackendFlags>());
  for (bool stopInCallback : {false, true}) {
    int releases = 0;
    delegate.onRelease = [&] { ++releases; };
    delegate.onRecords = [&](const AnimationFrame& frame) {
      EXPECT_NE(frame.records.find(10), nullptr);
      EXPECT_GT(frame.records.retainedBytes(), 0u);
    };
    CallbackId id;
    id = backend->startAnimationFrame(
        [&](AnimationTimestamp, AnimationFrame& frame) {
          AnimatedPropsBuilder props;
          props.setOpacity(0.5f);
          auto values = std::exchange(props.records, {});
          frame.write(10, node->getFamilyShared(), values);
          if (stopInCallback) {
            backend->stop(id);
            EXPECT_EQ(releases, 0);
            EXPECT_NE(frame.records.find(10), nullptr);
          }
        });
    backend->trigger();
    if (!stopInCallback) {
      EXPECT_EQ(releases, 0);
      backend->stop(id);
    }
    EXPECT_EQ(releases, 1);
  }
  delegate.onRecords = {};
  delegate.onRelease = {};
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST_F(
    AnimationBackendTest,
    BinaryHostPauseReleasesBuffersWithCallbacksRegistered) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<BinaryBackendFlags>());
  int releases = 0;
  delegate.onRelease = [&] { ++releases; };
  auto id = backend->startAnimationFrame(
      [&](AnimationTimestamp, AnimationFrame& frame) {
        AnimatedPropsBuilder props;
        props.setOpacity(0.5f);
        auto values = std::exchange(props.records, {});
        frame.write(10, node->getFamilyShared(), values);
      });
  backend->trigger();
  backend->onAnimationPause();
  EXPECT_EQ(releases, 1);
  backend->trigger();
  backend->stop(id);
  EXPECT_EQ(releases, 2);
  delegate.onRecords = {};
  delegate.onRelease = {};
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST_F(AnimationBackendTest, BinaryReentrantHostPauseWaitsForTheActiveFrame) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<BinaryBackendFlags>());
  int releases = 0;
  delegate.onRelease = [&] { ++releases; };
  auto id = backend->startAnimationFrame(
      [&](AnimationTimestamp, AnimationFrame& frame) {
        AnimatedPropsBuilder props;
        props.setOpacity(0.5f);
        auto values = std::exchange(props.records, {});
        frame.write(10, node->getFamilyShared(), values);
        backend->onAnimationPause();
        EXPECT_EQ(releases, 0);
        EXPECT_NE(frame.records.find(10), nullptr);
      });
  backend->trigger();
  EXPECT_EQ(releases, 1);
  backend->stop(id);
  delegate.onRecords = {};
  delegate.onRelease = {};
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST_F(AnimationBackendTest, BinaryCallbackFailureReleasesTheFrame) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<BinaryBackendFlags>());
  int releases = 0;
  delegate.onRelease = [&] { ++releases; };
  EXPECT_THROW(
      backend->pushAnimationFrame(
          [&](AnimationTimestamp, AnimationFrame& frame) {
            AnimatedPropsBuilder props;
            props.setOpacity(0.25f);
            auto values = std::exchange(props.records, {});
            frame.write(10, node->getFamilyShared(), values);
            throw std::runtime_error("callback failure");
          }),
      std::runtime_error);
  EXPECT_GT(releases, 0);
  backend->pushAnimationFrame([&](AnimationTimestamp, AnimationFrame& frame) {
    AnimatedPropsBuilder props;
    props.setOpacity(0.75f);
    auto values = std::exchange(props.records, {});
    frame.write(10, node->getFamilyShared(), values);
  });
  EXPECT_EQ(delegate.synchronousBatchCount, 1);
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST_F(AnimationBackendTest, BinaryReentrantPushKeepsTheOuterFrame) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<BinaryBackendFlags>());
  bool nested = false;
  delegate.onRecords = [&](const AnimationFrame& outer) {
    if (nested || outer.empty())
      return;
    nested = true;
    backend->pushAnimationFrame([&](AnimationTimestamp, AnimationFrame& frame) {
      AnimatedPropsBuilder props;
      props.setOpacity(0.75f);
      auto values = std::exchange(props.records, {});
      frame.write(20, node->getFamilyShared(), values);
    });
    auto slot = outer.records.find(10);
    ASSERT_NE(slot, nullptr);
    auto raw = decodeBinaryAnimatedProps(outer.records.records(*slot));
    EXPECT_EQ(raw["opacity"], 0.25);
  };
  backend->pushAnimationFrame([&](AnimationTimestamp, AnimationFrame& frame) {
    AnimatedPropsBuilder props;
    props.setOpacity(0.25f);
    auto values = std::exchange(props.records, {});
    frame.write(10, node->getFamilyShared(), values);
  });
  EXPECT_TRUE(nested);
  EXPECT_EQ(delegate.synchronousBatchCount, 2);
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST_F(
    AnimationBackendTest,
    BinaryNestedTextUsesItsDescriptorOnCommitAndReplay) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<BinaryBackendFlags>());
  std::shared_ptr<TextShadowNode> text;
  auto root = builder.build(
      Element<RootShadowNode>().surfaceId(1).tag(1).children(
          {Element<TextShadowNode>().surfaceId(1).tag(2).children(
              {Element<TextShadowNode>().surfaceId(1).tag(3).reference(
                  text)})}));
  auto tree = std::make_unique<ShadowTree>(
      1, LayoutConstraints{}, LayoutContext{}, *uiManager, *contextContainer);
  auto* shadowTree = tree.get();
  tree->commit([&](const RootShadowNode&) { return root; }, {});
  uiManager->startSurface(
      std::move(tree), "test", folly::dynamic::object(), DisplayMode::Visible);
  for (const auto& callback : delegate.surfaceStartCallbacks)
    callback(*shadowTree);
  auto color = colorFromRGBA(12, 34, 56, 255);
  backend->pushAnimationMutations([&](AnimationTimestamp) {
    AnimatedPropsBuilder props;
    props.setBackgroundColor(color);
    AnimationMutations mutations;
    props.addMutation(mutations, 3, text->getFamilyShared(), true);
    return mutations;
  });
  auto currentProps = [&]() -> const TextProps& {
    return static_cast<const TextProps&>(*shadowTree->getCurrentRevision()
                                              .rootShadowNode->getChildren()
                                              .front()
                                              ->getChildren()
                                              .front()
                                              ->getProps());
  };
  EXPECT_EQ(currentProps().textAttributes.backgroundColor, color);
  shadowTree->commit(
      [&](const RootShadowNode&) {
        return std::static_pointer_cast<RootShadowNode>(
            root->ShadowNode::clone({}));
      },
      {.source = ShadowTreeCommitSource::React});
  EXPECT_EQ(currentProps().textAttributes.backgroundColor, color);
  uiManager->stopSurface(1);
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST_F(AnimationBackendTest, BinaryDirectAndCommittedViewsShareOneFrameBatch) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<BinaryBackendFlags>());
  auto second = builder.build(Element<ViewShadowNode>().surfaceId(2).tag(20));
  backend->pushAnimationMutations([&](AnimationTimestamp) {
    AnimatedPropsBuilder props;
    props.setWidth(yoga::Style::SizeLength::points(100));
    props.setOpacity(0.25f);
    AnimationMutations mutations;
    props.addMutation(mutations, 10, node->getFamilyShared(), true);
    props.setOpacity(0.75f);
    props.addMutation(mutations, 20, second->getFamilyShared());
    props.setOpacity(0.5f);
    props.addMutation(mutations, 10, node->getFamilyShared());
    return mutations;
  });
  EXPECT_EQ(delegate.synchronousBatchCount, 1);
  ASSERT_EQ(delegate.binaryUpdates.size(), 2);
  BaseViewProps props;
  applyBinaryAnimatedProps(props, delegate.binaryUpdates.at(10));
  EXPECT_EQ(props.opacity, 0.5f);
  EXPECT_EQ(
      props.yogaStyle.dimension(yoga::Dimension::Width),
      yoga::Style::SizeLength::points(100));
  applyBinaryAnimatedProps(props, delegate.binaryUpdates.at(20));
  EXPECT_EQ(props.opacity, 0.75f);
  EXPECT_TRUE(delegate.synchronousUpdates.empty());
  ReactNativeFeatureFlags::dangerouslyReset();
}
#endif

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

} // namespace facebook::react
