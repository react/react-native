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
#include <react/renderer/animationbackend/AnimationBackendCommitHook.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <utility>

namespace facebook::react {

namespace {

class ViewComponentDescriptorWithCallback : public ViewComponentDescriptor {
 public:
  using ViewComponentDescriptor::ViewComponentDescriptor;
  mutable std::function<void()> onCloneProps;

  Props::Shared cloneProps(
      const PropsParserContext& context,
      const Props::Shared& props,
      RawProps rawProps) const override {
    if (onCloneProps) {
      auto callback = std::exchange(onCloneProps, {});
      callback();
    }
    return ViewComponentDescriptor::cloneProps(
        context, props, std::move(rawProps));
  }
};

} // namespace

class SnapshotFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableBinaryPropsAndroid() override {
    return true;
  }
  bool enablePropsUpdateReconciliationAndroid() override {
    return true;
  }
};
class AnimationBackendCommitHookTest
    : public ::testing::TestWithParam<
          std::tuple<bool, ShadowTreeCommitSource>> {
 protected:
  void SetUp() override {
    ReactNativeFeatureFlags::dangerouslyReset();
    if (std::get<0>(GetParam()))
      ReactNativeFeatureFlags::override(std::make_unique<SnapshotFlags>());
  }
  void TearDown() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }
};
INSTANTIATE_TEST_SUITE_P(
    Replay,
    AnimationBackendCommitHookTest,
    ::testing::Combine(
        ::testing::Bool(),
        ::testing::Values(
            ShadowTreeCommitSource::React,
            ShadowTreeCommitSource::ReactRevisionMerge,
            ShadowTreeCommitSource::AnimationEndSync)));

TEST_P(AnimationBackendCommitHookTest, updateDuringCloneDoesNotChangeSnapshot) {
  auto contextContainer = std::make_shared<ContextContainer>();
  auto builder = simpleComponentBuilder(contextContainer);
  auto root = builder.build(Element<RootShadowNode>().surfaceId(1).tag(1));
  ViewComponentDescriptorWithCallback descriptor(
      {.eventDispatcher = {},
       .contextContainer = contextContainer,
       .flavor = nullptr});
  auto node = descriptor.createShadowNode(
      {.props = std::make_shared<ViewProps>()},
      descriptor.createFamily(
          {.tag = 10, .surfaceId = 1, .instanceHandle = nullptr}));
  root->appendChild(node);

  UIManager uiManager(
      [](std::function<void(jsi::Runtime&)>&& /*callback*/) {},
      contextContainer);
  auto registry = std::make_shared<AnimatedPropsRegistry>();
  registry->initializeSurface(1);
  AnimationBackendCommitHook hook(uiManager, registry);
  ShadowTree shadowTree(1, {}, {}, uiManager, *contextContainer);

  auto update = [&](float opacity) {
    AnimatedPropsBuilder props;
    props.setOpacity(opacity);
    std::vector<AnimationMutations> batches(1);
    batches[0].batch.push_back(
        {.tag = 10, .family = node->getFamilyShared(), .props = props.get()});
    registry->update(batches);
  };
  auto opacity = [](const RootShadowNode& root) {
    return static_cast<const ViewProps&>(*root.getChildren().at(0)->getProps())
        .opacity;
  };

  update(0.25);
  RootShadowNode::Unshared mergedRoot;
  descriptor.onCloneProps = [&] {
    update(0.75);
    mergedRoot = hook.shadowTreeWillCommit(
        shadowTree,
        root,
        root,
        {.source = ShadowTreeCommitSource::ReactRevisionMerge});
  };
  auto committedRoot = hook.shadowTreeWillCommit(
      shadowTree, root, root, {.source = std::get<1>(GetParam())});

  ASSERT_NE(mergedRoot, nullptr);
  EXPECT_FLOAT_EQ(opacity(*mergedRoot), 0.75);
  EXPECT_FLOAT_EQ(opacity(*committedRoot), 0.25);

  auto retriedRoot = hook.shadowTreeWillCommit(
      shadowTree, root, root, {.source = std::get<1>(GetParam())});
  EXPECT_FLOAT_EQ(opacity(*retriedRoot), 0.75);
  registry->clear(1);
  EXPECT_EQ(registry->getMap(1).second, nullptr);
  registry->clearOnSurfaceStop(1);
  update(0.5);
  EXPECT_EQ(
      hook.shadowTreeWillCommit(
          shadowTree,
          root,
          root,
          {.source = ShadowTreeCommitSource::AnimationEndSync}),
      root);
  registry->initializeSurface(1);
  EXPECT_EQ(registry->getMap(1).second, nullptr);
  uiManager.unregisterCommitHook(hook);
}

} // namespace facebook::react
