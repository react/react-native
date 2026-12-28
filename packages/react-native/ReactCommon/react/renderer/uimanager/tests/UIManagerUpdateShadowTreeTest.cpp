/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <functional>
#include <memory>
#include <thread>
#include <unordered_map>
#include <utility>

#include <gtest/gtest.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include <react/renderer/core/PropsParserContext.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <react/renderer/uimanager/UIManager.h>
#include <react/renderer/uimanager/UIManagerCommitHook.h>
#include <react/utils/OnScopeExit.h>

namespace facebook::react {

namespace {

// Commits `concurrentCommit` from another thread the first time a commit
// reaches the hooks, and waits for it. The commit that reached the hooks has
// already run its transaction, so this is what happens when another thread
// commits while that transaction runs: its revision check fails and the
// transaction runs again on the newer tree.
class InterleavingCommitHook : public UIManagerCommitHook {
 public:
  explicit InterleavingCommitHook(std::function<void()> concurrentCommit)
      : concurrentCommit_(std::move(concurrentCommit)) {}

  void commitHookWasRegistered(
      const UIManager& /*uiManager*/) noexcept override {}
  void commitHookWasUnregistered(
      const UIManager& /*uiManager*/) noexcept override {}

  RootShadowNode::Unshared shadowTreeWillCommit(
      const ShadowTree& /*shadowTree*/,
      const RootShadowNode::Shared& /*oldRootShadowNode*/,
      const RootShadowNode::Unshared& newRootShadowNode,
      const ShadowTreeCommitOptions& /*commitOptions*/) noexcept override {
    if (concurrentCommit_ && std::this_thread::get_id() == ownerThreadId_) {
      auto concurrentCommit = std::move(concurrentCommit_);
      concurrentCommit_ = nullptr;
      std::thread(concurrentCommit).join();
    }
    return newRootShadowNode;
  }

 private:
  std::function<void()> concurrentCommit_;
  std::thread::id ownerThreadId_{std::this_thread::get_id()};
};

} // namespace

class UIManagerUpdateShadowTreeTest : public ::testing::Test {
 public:
  UIManagerUpdateShadowTreeTest() {
    contextContainer_ = std::make_shared<ContextContainer>();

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

    builder_ = std::make_unique<ComponentBuilder>(componentDescriptorRegistry);

    RuntimeExecutor runtimeExecutor =
        [](std::function<void(
               facebook::jsi::Runtime & runtime)>&& /*callback*/) {};
    uiManager_ =
        std::make_unique<UIManager>(runtimeExecutor, contextContainer_);
    uiManager_->setComponentDescriptorRegistry(componentDescriptorRegistry);

    buildAndCommitTree();
  }

  void TearDown() override {
    uiManager_->stopSurface(surfaceId_);
  }

 protected:
  void buildAndCommitTree() {
    std::shared_ptr<RootShadowNode> rootNode;

    // clang-format off
    auto element =
        Element<RootShadowNode>()
          .tag(1)
          .surfaceId(surfaceId_)
          .reference(rootNode)
          .props([this] {
            auto sharedProps = std::make_shared<RootProps>();
            sharedProps->layoutConstraints = initialLayoutConstraints_;
            return sharedProps;
          })
          .children({
            Element<ViewShadowNode>()
              .tag(animatedViewTag_)
              .surfaceId(surfaceId_)
              .props([] {
                auto sharedProps = std::make_shared<ViewShadowNodeProps>();
                sharedProps->opacity = 1.0;
                return sharedProps;
              }),
            Element<ViewShadowNode>()
              .tag(siblingViewTag_)
              .surfaceId(surfaceId_)
              .props([] {
                auto sharedProps = std::make_shared<ViewShadowNodeProps>();
                sharedProps->nativeId = "initial";
                return sharedProps;
              })
          });
    // clang-format on

    builder_->build(element);

    auto shadowTree = std::make_unique<ShadowTree>(
        surfaceId_,
        initialLayoutConstraints_,
        LayoutContext{},
        *uiManager_,
        *contextContainer_);

    shadowTreePtr_ = shadowTree.get();

    shadowTree->commit(
        [&rootNode](const RootShadowNode& /*oldRootShadowNode*/) {
          return std::static_pointer_cast<RootShadowNode>(rootNode);
        },
        {true});

    uiManager_->startSurface(
        std::move(shadowTree),
        "test",
        folly::dynamic::object,
        DisplayMode::Visible);
  }

  // What `SurfaceHandler::constraintLayout` commits when the surface is
  // resized.
  void commitLayoutConstraints(const LayoutConstraints& layoutConstraints) {
    shadowTreePtr_->commit(
        [&](const RootShadowNode& oldRootShadowNode) {
          PropsParserContext propsParserContext{surfaceId_, *contextContainer_};
          return oldRootShadowNode.clone(
              propsParserContext, layoutConstraints, LayoutContext{});
        },
        {});
  }

  std::shared_ptr<const RootShadowNode> currentRoot() const {
    return shadowTreePtr_->getCurrentRevision().rootShadowNode;
  }

  // The root's children are `[animatedView, siblingView]`.
  const ViewProps& viewPropsInTree(Tag tag) const {
    const auto& children = currentRoot()->getChildren();
    const auto& child =
        tag == animatedViewTag_ ? children.front() : children.back();
    EXPECT_EQ(child->getTag(), tag);
    return static_cast<const ViewProps&>(*child->getProps());
  }

  SurfaceId surfaceId_{0};
  Tag animatedViewTag_{42};
  Tag siblingViewTag_{43};
  LayoutConstraints initialLayoutConstraints_{
      .minimumSize = {.width = 0, .height = 0},
      .maximumSize = {.width = 500, .height = 800}};
  std::shared_ptr<ContextContainer> contextContainer_;
  std::unique_ptr<ComponentBuilder> builder_;
  std::unique_ptr<UIManager> uiManager_;
  ShadowTree* shadowTreePtr_{nullptr};
};

TEST_F(UIManagerUpdateShadowTreeTest, UpdatesProps) {
  uiManager_->updateShadowTree(
      {{animatedViewTag_, folly::dynamic::object("opacity", 0.5)}});

  EXPECT_FLOAT_EQ(viewPropsInTree(animatedViewTag_).opacity, 0.5);
  EXPECT_EQ(viewPropsInTree(siblingViewTag_).nativeId, "initial");
}

TEST_F(UIManagerUpdateShadowTreeTest, IgnoresTagsNotInTree) {
  auto rootBefore = currentRoot();

  uiManager_->updateShadowTree(
      {{1234, folly::dynamic::object("opacity", 0.5)}});

  EXPECT_EQ(currentRoot(), rootBefore);
}

// The surface is resized (fold, rotation, split screen) while
// `updateShadowTree` commits props for a native-driven animation.
TEST_F(
    UIManagerUpdateShadowTreeTest,
    KeepsLayoutConstraintsCommittedConcurrently) {
  auto resizedLayoutConstraints = LayoutConstraints{
      .minimumSize = {.width = 0, .height = 0},
      .maximumSize = {.width = 800, .height = 500}};

  InterleavingCommitHook commitHook{
      [&] { commitLayoutConstraints(resizedLayoutConstraints); }};
  uiManager_->registerCommitHook(commitHook);
  auto unregisterCommitHook =
      OnScopeExit([&]() { uiManager_->unregisterCommitHook(commitHook); });

  uiManager_->updateShadowTree(
      {{animatedViewTag_, folly::dynamic::object("opacity", 0.5)}});

  EXPECT_EQ(
      currentRoot()->getConcreteProps().layoutConstraints,
      resizedLayoutConstraints);
  EXPECT_FLOAT_EQ(viewPropsInTree(animatedViewTag_).opacity, 0.5);
}

TEST_F(UIManagerUpdateShadowTreeTest, KeepsNodesCommittedConcurrently) {
  InterleavingCommitHook commitHook{[&] {
    shadowTreePtr_->commit(
        [&](const RootShadowNode& oldRootShadowNode) {
          auto& siblingFamily =
              oldRootShadowNode.getChildren().back()->getFamily();
          return std::static_pointer_cast<RootShadowNode>(
              oldRootShadowNode.cloneTree(
                  siblingFamily, [&](const ShadowNode& oldShadowNode) {
                    PropsParserContext propsParserContext{
                        surfaceId_, *contextContainer_};
                    return oldShadowNode.clone(
                        {.props =
                             oldShadowNode.getComponentDescriptor().cloneProps(
                                 propsParserContext,
                                 oldShadowNode.getProps(),
                                 RawProps(
                                     folly::dynamic::object(
                                         "nativeID", "concurrent")))});
                  }));
        },
        {});
  }};
  uiManager_->registerCommitHook(commitHook);
  auto unregisterCommitHook =
      OnScopeExit([&]() { uiManager_->unregisterCommitHook(commitHook); });

  uiManager_->updateShadowTree(
      {{animatedViewTag_, folly::dynamic::object("opacity", 0.5)}});

  EXPECT_EQ(viewPropsInTree(siblingViewTag_).nativeId, "concurrent");
  EXPECT_FLOAT_EQ(viewPropsInTree(animatedViewTag_).opacity, 0.5);
}

} // namespace facebook::react
