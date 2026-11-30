/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#ifdef RN_SERIALIZABLE_STATE
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/animated/nodes/PropsAnimatedNode.h>
#include <react/renderer/animationbackend/AnimationFrame.h>
#include <react/renderer/animationbackend/BinaryAnimatedProps.h>
#include <react/renderer/components/view/BinaryPropIds.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include "AnimationTestsBase.h"

namespace facebook::react {
namespace {
class BinaryNodeFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableBinaryPropsAndroid() override {
    return true;
  }
  bool enablePropsUpdateReconciliationAndroid() override {
    return true;
  }
};
class FakeAnimationBackend : public UIManagerAnimationBackend {
 public:
  AnimationTimestamp pushTimestamp{0};

  void onAnimationFrame(AnimationTimestamp /*timestamp*/) override {}
  CallbackId start(const Callback& /*callback*/) override {
    return 0;
  }
  void stop(CallbackId /*callbackId*/) override {}
  void clearRegistry(SurfaceId /*surfaceId*/) override {}
  void clearRegistryOnSurfaceStop(SurfaceId /*surfaceId*/) override {}
  void trigger() override {}
  void pushAnimationMutations(const Callback& callback) override {
    callback(pushTimestamp);
  }
  void registerJSInvoker(std::shared_ptr<CallInvoker> /*jsInvoker*/) override {}
};
} // namespace

class BinaryAnimatedNodeTests : public AnimationTestsBase,
                                public testing::WithParamInterface<bool> {
 protected:
  void SetUp() override {
    ReactNativeFeatureFlags::dangerouslyReset();
    ReactNativeFeatureFlags::override(std::make_unique<BinaryNodeFlags>());
    initNodesManager();
    nodesManager_ = std::make_shared<NativeAnimatedNodesManager>(
        std::make_shared<FakeAnimationBackend>());
  }
  void TearDown() override {
    nodesManager_.reset();
    ReactNativeFeatureFlags::dangerouslyReset();
  }
  std::shared_ptr<const ContextContainer> context_ =
      std::make_shared<ContextContainer>();
  ComponentBuilder builder_ = simpleComponentBuilder(context_);
  std::shared_ptr<ViewShadowNode> view_ =
      builder_.build(Element<ViewShadowNode>().tag(42).surfaceId(1));

  void graph(const char* extra = nullptr) {
    nodesManager_->createAnimatedNode(
        1,
        folly::dynamic::object("type", "value")("value", 0.123456789)(
            "offset", 0));
    nodesManager_->createAnimatedNode(
        2,
        folly::dynamic::object("type", "transform")(
            "transforms",
            folly::dynamic::array(
                folly::dynamic::object("type", "animated")("property", "scale")(
                    "nodeTag", 1),
                folly::dynamic::object("type", "static")(
                    "property", "translateX")("value", 12))));
    folly::dynamic style = folly::dynamic::object("opacity", 1)("transform", 2);
    if (extra)
      style[extra] = 1;
    nodesManager_->createAnimatedNode(
        3, folly::dynamic::object("type", "style")("style", style));
    nodesManager_->createAnimatedNode(
        4,
        folly::dynamic::object("type", "props")(
            "props", folly::dynamic::object("style", 3)));
    nodesManager_->connectAnimatedNodes(1, 2);
    nodesManager_->connectAnimatedNodes(1, 3);
    nodesManager_->connectAnimatedNodes(2, 3);
    nodesManager_->connectAnimatedNodes(3, 4);
    nodesManager_->connectAnimatedNodeToView(4, 42);
    nodesManager_->connectAnimatedNodeToShadowNodeFamily(
        4, view_->getFamilyShared());
  }
  AnimationMutations frame() {
    if (GetParam() && ReactNativeFeatureFlags::enableBinaryPropsAndroid()) {
      AnimationFrame frame;
      nodesManager_->pullAnimationFrame(AnimationTimestamp{1000}, frame);
      return frame.takeMutations();
    }
    return nodesManager_->pullAnimationMutations(AnimationTimestamp{1000});
  }
};

TEST_P(BinaryAnimatedNodeTests, SupportedGraphEmitsRecordsAndLiveManagedProps) {
  graph();
  EXPECT_DOUBLE_EQ(
      nodesManager_->getManagedProps(42)["opacity"].asDouble(), 0.123456789);
  for (double value : {0.123456789, 0.7, 1.0}) {
    nodesManager_->setAnimatedNodeValue(1, value);
    auto mutations = frame();
    EXPECT_TRUE(mutations.batch.empty());
    ASSERT_EQ(mutations.records.size(), 1);
    const auto& records = mutations.records[0].records;
    EXPECT_FALSE(records.empty());
    EXPECT_FALSE(mutations.records[0].hasLayoutUpdates);
    auto raw = decodeBinaryAnimatedProps(records);
    EXPECT_DOUBLE_EQ(raw["opacity"].asDouble(), value);
    EXPECT_DOUBLE_EQ(raw["transform"][0]["scale"].asDouble(), value);
    EXPECT_EQ(nodesManager_->getManagedProps(42), raw);
    BaseViewProps replay;
    applyBinaryAnimatedProps(replay, records);
    EXPECT_FLOAT_EQ(replay.opacity, value);
    EXPECT_FLOAT_EQ(replay.resolveTransform({}).matrix[0], value);
    EXPECT_FLOAT_EQ(replay.resolveTransform({}).matrix[12], value * 12);
  }
}

TEST_P(BinaryAnimatedNodeTests, UnsupportedPropFallsBackForTheWholeView) {
  graph("width");
  auto mutations = frame();
  ASSERT_EQ(mutations.batch.size(), 1);
  const auto& props = mutations.batch[0].props;
  EXPECT_TRUE(mutations.records.empty());
  ASSERT_NE(props.rawProps, nullptr);
  EXPECT_EQ(props.rawProps->toDynamic(), nodesManager_->getManagedProps(42));
  EXPECT_TRUE(mutations.batch[0].hasLayoutUpdates);
}

TEST_P(BinaryAnimatedNodeTests, GateOffKeepsDynamicProps) {
  ReactNativeFeatureFlags::dangerouslyReset();
  graph();
  auto mutations = frame();
  ASSERT_EQ(mutations.batch.size(), 1);
  EXPECT_TRUE(mutations.records.empty());
  ASSERT_NE(mutations.batch[0].props.rawProps, nullptr);
  EXPECT_EQ(
      mutations.batch[0].props.rawProps->toDynamic(),
      nodesManager_->getManagedProps(42));
}

TEST_P(BinaryAnimatedNodeTests, BinaryStagingMergesRepeatedPropsAndRawUpdates) {
  graph();
  frame();
  std::vector<int32_t> records;
  BinaryPropsWriter writer{records};
  writer.set(ViewPropId::Opacity, 0.8);
  for (bool binaryFirst : {true, false}) {
    auto backend = std::make_shared<NativeAnimatedNodesManager>(
        std::make_shared<FakeAnimationBackend>());
    folly::dynamic raw = folly::dynamic::object("opacity", 0.2)("unknown", 7);
    if (binaryFirst)
      backend->scheduleBinaryPropsCommit(
          42, records, false, view_->getFamilyShared());
    backend->schedulePropsCommit(
        42, raw, false, false, view_->getFamilyShared());
    if (!binaryFirst)
      backend->scheduleBinaryPropsCommit(
          42, records, false, view_->getFamilyShared());
    AnimatedPropsBuilder builder;
    auto mutations =
        backend->onAnimationFrameForBackend(builder, AnimationTimestamp{1000});
    ASSERT_EQ(mutations.batch.size(), 1);
    ASSERT_NE(mutations.batch[0].props.rawProps, nullptr);
    auto merged = mutations.batch[0].props.rawProps->toDynamic();
    EXPECT_DOUBLE_EQ(merged["opacity"].asDouble(), binaryFirst ? 0.2 : 0.8);
    EXPECT_EQ(merged["unknown"], 7);
  }
}
TEST_P(
    BinaryAnimatedNodeTests,
    BinaryStagingMergesRecordsAndClearsBetweenFrames) {
  graph();
  frame();
  auto backend = std::make_shared<NativeAnimatedNodesManager>(
      std::make_shared<FakeAnimationBackend>());
  AnimatedPropsBuilder builder;
  for (double opacity : {0.2, 0.8}) {
    std::vector<int32_t> records;
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::Opacity, opacity);
    backend->scheduleBinaryPropsCommit(
        42, records, false, view_->getFamilyShared());
  }
  auto first =
      backend->onAnimationFrameForBackend(builder, AnimationTimestamp{1000});
  ASSERT_EQ(first.records.size(), 1);
  EXPECT_DOUBLE_EQ(
      decodeBinaryAnimatedProps(first.records[0].records)["opacity"].asDouble(),
      0.8);
  auto second =
      backend->onAnimationFrameForBackend(builder, AnimationTimestamp{2000});
  EXPECT_TRUE(second.batch.empty());
  EXPECT_TRUE(second.records.empty());
}

TEST_P(
    BinaryAnimatedNodeTests,
    StagingRetainsCompactValuesAcrossRecordsAndRawFallback) {
  auto backend = std::make_shared<NativeAnimatedNodesManager>(
      std::make_shared<FakeAnimationBackend>());
  backend->createAnimatedNode(
      1, folly::dynamic::object("type", "value")("value", 0)("offset", 0));
  AnimatedPropsBuilder source;
  source.setShadowOffset(Size{3.5f, 4.25f});
  source.setBoxShadow(std::vector<BoxShadow>{{.offsetX = 2, .offsetY = 3}});
  AnimationMutations initial;
  source.addMutation(initial, 42, view_->getFamilyShared());
  ASSERT_EQ(initial.records.size(), 1);
  auto records = initial.records.front().records;
  auto expected = decodeBinaryAnimatedProps(records);
  EXPECT_EQ(records[0] & 0xff, 11);
  auto second = binaryTokenSize(records, 0);
  EXPECT_EQ(records[second] & 0xff, 12);
  backend->scheduleBinaryPropsCommit(
      42, records, false, view_->getFamilyShared());
  records.assign(records.size(), 0);
  AnimatedPropsBuilder builder;
  auto collect = [&](AnimationTimestamp timestamp) {
    if (GetParam()) {
      backend->setAnimatedNodeValue(1, timestamp.count());
      AnimationFrame frame;
      backend->pullAnimationFrame(timestamp, frame);
      return frame.takeMutations();
    }
    return backend->onAnimationFrameForBackend(builder, timestamp);
  };
  auto frame = collect(AnimationTimestamp{1000});
  ASSERT_EQ(frame.records.size(), 1);
  EXPECT_EQ(decodeBinaryAnimatedProps(frame.records.front().records), expected);
  BaseViewProps props;
  applyBinaryAnimatedProps(props, frame.records.front().records);
  EXPECT_EQ(props.shadowOffset, (Size{3.5f, 4.25f}));
  ASSERT_EQ(props.boxShadow.size(), 1);
  EXPECT_EQ(props.boxShadow.front().offsetX, 2);
  backend->scheduleBinaryPropsCommit(
      42, frame.records.front().records, false, view_->getFamilyShared());
  folly::dynamic raw = folly::dynamic::object("unknown", 7);
  backend->schedulePropsCommit(42, raw, false, false, view_->getFamilyShared());
  auto fallback = collect(AnimationTimestamp{2000});
  ASSERT_EQ(fallback.batch.size(), 1);
  ASSERT_NE(fallback.batch.front().props.rawProps, nullptr);
  expected["unknown"] = 7;
  EXPECT_EQ(fallback.batch.front().props.rawProps->toDynamic(), expected);
}

INSTANTIATE_TEST_SUITE_P(
    FrameAndMutationPaths,
    BinaryAnimatedNodeTests,
    testing::Bool());

} // namespace facebook::react
#endif
