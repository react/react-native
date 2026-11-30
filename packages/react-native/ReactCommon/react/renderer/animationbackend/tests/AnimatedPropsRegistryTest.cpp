/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#ifdef RN_SERIALIZABLE_STATE
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/animationbackend/AnimationFrame.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#endif
#include <hermes/hermes.h>
#include <react/renderer/animationbackend/AnimatedPropsBuilder.h>
#include <react/renderer/animationbackend/AnimatedPropsRegistry.h>
#include <react/renderer/components/text/RawTextProps.h>
#include <react/renderer/components/text/RawTextShadowNode.h>
#include <react/renderer/components/text/TextShadowNode.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <react/utils/ContextContainer.h>

namespace facebook::react {

class AnimatedPropsRegistryTest : public ::testing::Test {
 protected:
  ComponentBuilder builder =
      simpleComponentBuilder(std::make_shared<ContextContainer>());
  std::shared_ptr<ViewShadowNode> node =
      builder.build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  AnimatedPropsRegistry registry;
  std::shared_ptr<const SurfaceSnapshot> snapshots;

  void SetUp() override {
    registry.initializeSurface(1);
  }

  void update(AnimatedProps props) {
    std::vector<AnimationMutations> batches(1);
    batches[0].batch.push_back(
        AnimationMutation{
            .tag = 10,
            .family = node->getFamilyShared(),
            .props = std::move(props)});
    registry.update(batches);
  }

  void updateRaw(folly::dynamic props) {
    update(
        {.props = {},
         .rawProps = std::make_unique<RawProps>(std::move(props))});
  }

  void expectRawProps(const folly::dynamic& expected) {
    EXPECT_EQ(*snapshot().rawProps, expected);
  }

  const PropsSnapshot& snapshot() {
    snapshots = registry.getMap(1);
    return *snapshots->map.at(10);
  }
};

TEST_F(AnimatedPropsRegistryTest, rawUpdatesDoNotAllocateTypedProps) {
  for (int frame = 0; frame < 10; frame++) {
    updateRaw(folly::dynamic::object("opacity", frame / 10.0));
    auto& props = snapshot();
    EXPECT_EQ(props.props, nullptr);
    EXPECT_TRUE(props.propNames.empty());
    EXPECT_EQ((*props.rawProps)["opacity"], frame / 10.0);
  }
}

TEST_F(AnimatedPropsRegistryTest, updatePreservesInputForSynchronousMount) {
  folly::dynamic rawProps = folly::dynamic::object("opacity", 0.25)(
      "transform",
      folly::dynamic::array(folly::dynamic::object("translateX", 10)));
  std::vector<AnimationMutations> batches(1);
  batches[0].batch.push_back(
      AnimationMutation{
          .tag = 10,
          .family = node->getFamilyShared(),
          .props = AnimatedProps{
              .props = {}, .rawProps = std::make_unique<RawProps>(rawProps)}});
  registry.update(batches);
  registry.update(batches);
  EXPECT_EQ(batches[0].batch[0].props.rawProps->toDynamic(), rawProps);
  EXPECT_EQ(*snapshot().rawProps, rawProps);
}

TEST_F(AnimatedPropsRegistryTest, mergesPendingUpdatesPerKey) {
  updateRaw(
      folly::dynamic::object("opacity", 0.25)(
          "shadowOffset", folly::dynamic::object("width", 2)("height", 3)));
  updateRaw(
      folly::dynamic::object(
          "shadowOffset", folly::dynamic::object("width", 7)));
  expectRawProps(
      folly::dynamic::object("opacity", 0.25)(
          "shadowOffset", folly::dynamic::object("width", 7)));
}

TEST_F(AnimatedPropsRegistryTest, mergesCommittedUpdatesPerKey) {
  updateRaw(
      folly::dynamic::object("opacity", 0.25)(
          "shadowOffset", folly::dynamic::object("width", 2)("height", 3)));
  snapshot();
  updateRaw(
      folly::dynamic::object(
          "shadowOffset", folly::dynamic::object("width", 7)));
  expectRawProps(
      folly::dynamic::object("opacity", 0.25)(
          "shadowOffset", folly::dynamic::object("width", 7)));
}

TEST_F(AnimatedPropsRegistryTest, nullResetsArePreservedInPendingProps) {
  updateRaw(folly::dynamic::object("opacity", 0.25)("borderRadius", 4));
  updateRaw(folly::dynamic::object("opacity", nullptr));
  expectRawProps(folly::dynamic::object("opacity", nullptr)("borderRadius", 4));
}

TEST_F(AnimatedPropsRegistryTest, nullResetsArePreservedInCommittedProps) {
  updateRaw(folly::dynamic::object("opacity", 0.25)("borderRadius", 4));
  snapshot();
  updateRaw(folly::dynamic::object("opacity", nullptr));
  expectRawProps(folly::dynamic::object("opacity", nullptr)("borderRadius", 4));
  updateRaw(folly::dynamic::object("opacity", 0.5));
  expectRawProps(folly::dynamic::object("opacity", 0.5)("borderRadius", 4));
}

TEST_F(AnimatedPropsRegistryTest, arraysReplaceInsteadOfMerging) {
  updateRaw(
      folly::dynamic::object(
          "transform",
          folly::dynamic::array(
              folly::dynamic::object("translateX", 2),
              folly::dynamic::object("scale", 3))));
  snapshot();
  auto transform =
      folly::dynamic::array(folly::dynamic::object("rotate", "1rad"));
  updateRaw(folly::dynamic::object("transform", transform));
  EXPECT_EQ((*snapshot().rawProps)["transform"], transform);
}

TEST_F(AnimatedPropsRegistryTest, valuesReplaceRegardlessOfType) {
  updateRaw(folly::dynamic::object("value", 5));
  snapshot();
  folly::dynamic object = folly::dynamic::object("width", 2)("height", nullptr);
  updateRaw(folly::dynamic::object("value", object));
  expectRawProps(folly::dynamic::object("value", object));
  updateRaw(folly::dynamic::object("value", 7));
  expectRawProps(folly::dynamic::object("value", 7));
}

TEST_F(AnimatedPropsRegistryTest, typedPropsCanFollowRawProps) {
  updateRaw(folly::dynamic::object("opacity", 0.25));
  snapshot();
  AnimatedPropsBuilder builder;
  builder.setOpacity(0.75);
  update(builder.get());
  auto& props = snapshot();
  ASSERT_NE(props.props, nullptr);
  EXPECT_FLOAT_EQ(props.props->opacity, 0.75);
  EXPECT_TRUE(props.propNames.contains(OPACITY));
  EXPECT_EQ((*props.rawProps)["opacity"], 0.25);
  BaseViewProps viewProps;
  updateProp(OPACITY, viewProps, props);
  EXPECT_FLOAT_EQ(viewProps.opacity, 0.75);
}

TEST_F(AnimatedPropsRegistryTest, rawPropsCanFollowTypedProps) {
  AnimatedPropsBuilder builder;
  builder.setOpacity(0.75);
  update(builder.get());
  snapshot();
  updateRaw(folly::dynamic::object("opacity", 0.25));
  auto& props = snapshot();
  ASSERT_NE(props.props, nullptr);
  EXPECT_FLOAT_EQ(props.props->opacity, 0.75);
  EXPECT_TRUE(props.propNames.contains(OPACITY));
  EXPECT_EQ((*props.rawProps)["opacity"], 0.25);
}

TEST_F(AnimatedPropsRegistryTest, mergesTypedUpdatesAcrossCommits) {
  AnimatedPropsBuilder builder;
  builder.setOpacity(0.75);
  builder.setShadowRadius(2);
  update(builder.get());
  snapshot();
  builder.setOpacity(0.5);
  update(builder.get());
  auto& props = snapshot();
  ASSERT_NE(props.props, nullptr);
  EXPECT_FLOAT_EQ(props.props->opacity, 0.5);
  EXPECT_FLOAT_EQ(props.props->shadowRadius, 2);
  EXPECT_EQ(props.propNames.size(), 2u);
}

TEST_F(AnimatedPropsRegistryTest, jsiRawPropsAreConverted) {
  auto runtime = hermes::makeHermesRuntime();
  {
    auto object = jsi::Object(*runtime);
    object.setProperty(*runtime, "opacity", 0.25);
    update(
        {.props = {},
         .rawProps = std::make_unique<RawProps>(
             *runtime, jsi::Value(*runtime, object))});
    object.setProperty(*runtime, "opacity", 0.5);
    update(
        {.props = {},
         .rawProps = std::make_unique<RawProps>(
             *runtime, jsi::Value(*runtime, object))});
  }
  runtime.reset();
  expectRawProps(folly::dynamic::object("opacity", 0.5));
  EXPECT_EQ(snapshot().props, nullptr);
}

TEST_F(AnimatedPropsRegistryTest, stoppedSurfacesIgnoreUpdates) {
  registry.clearOnSurfaceStop(1);
  EXPECT_TRUE(registry.getMap(1) == nullptr);
  updateRaw(folly::dynamic::object("opacity", 0.5));
  registry.initializeSurface(1);
  EXPECT_TRUE(registry.getMap(1) == nullptr);
}

TEST_F(AnimatedPropsRegistryTest, unchangedReadsReuseSnapshot) {
  updateRaw(folly::dynamic::object("opacity", 0.25));
  auto committed = registry.getMap(1);
  for (int retry = 0; retry < 3; retry++) {
    EXPECT_EQ(registry.getMap(1), committed);
  }
}

TEST_F(AnimatedPropsRegistryTest, promotionAndClearKeepOutstandingReaders) {
  auto otherNode =
      builder.build(Element<ViewShadowNode>().surfaceId(1).tag(11));
  AnimatedPropsBuilder props;
  props.setOpacity(0.25);
  auto animated = props.get();
  animated.rawProps =
      std::make_unique<RawProps>(folly::dynamic::object("borderRadius", 4));
  animated.text = "old";
  update(std::move(animated));
  std::vector<AnimationMutations> batches(1);
  batches[0].batch.push_back(
      {.tag = 11,
       .family = otherNode->getFamilyShared(),
       .props = props.get()});
  registry.update(batches);
  auto committed = registry.getMap(1);

  props.setOpacity(0.75);
  animated = props.get();
  animated.rawProps =
      std::make_unique<RawProps>(folly::dynamic::object("borderRadius", 8));
  animated.text = "new";
  update(std::move(animated));
  auto next = registry.getMap(1);
  EXPECT_NE(next, committed);
  EXPECT_NE(next->map.at(10), committed->map.at(10));
  EXPECT_EQ(next->map.at(11), committed->map.at(11));
  registry.clear(1);

  EXPECT_FLOAT_EQ(committed->map.at(10)->props->opacity, 0.25);
  EXPECT_EQ((*committed->map.at(10)->rawProps)["borderRadius"], 4);
  EXPECT_EQ(committed->map.at(10)->text, "old");
  EXPECT_FLOAT_EQ(next->map.at(10)->props->opacity, 0.75);
  EXPECT_EQ((*next->map.at(10)->rawProps)["borderRadius"], 8);
  EXPECT_EQ(next->map.at(10)->text, "new");
  EXPECT_TRUE(committed->families.contains(node->getFamilyShared()));
  EXPECT_TRUE(committed->families.contains(otherNode->getFamilyShared()));
  EXPECT_EQ(registry.getMap(1), nullptr);
}

TEST_F(
    AnimatedPropsRegistryTest,
    promotionKeepsFamilyIdentityForOutstandingReaders) {
  updateRaw(folly::dynamic::object("opacity", 0.25));
  auto committed = registry.getMap(1);
  auto replacement =
      builder.build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  std::vector<AnimationMutations> batches(1);
  batches[0].batch.push_back(
      {.tag = 10, .family = replacement->getFamilyShared(), .props = {}});
  registry.update(batches);
  auto next = registry.getMap(1);

  EXPECT_TRUE(committed->families.contains(node->getFamilyShared()));
  EXPECT_FALSE(committed->families.contains(replacement->getFamilyShared()));
  EXPECT_TRUE(next->families.contains(node->getFamilyShared()));
  EXPECT_TRUE(next->families.contains(replacement->getFamilyShared()));
}

TEST_F(AnimatedPropsRegistryTest, clearKeepsPendingUpdatesAndOwnedSnapshots) {
  updateRaw(folly::dynamic::object("opacity", 0.25));
  auto committed = registry.getMap(1);
  updateRaw(folly::dynamic::object("borderRadius", 4));
  registry.clear(1);

  folly::dynamic expected = folly::dynamic::object("opacity", 0.25);
  EXPECT_EQ(*committed->map.at(10)->rawProps, expected);
  expectRawProps(folly::dynamic::object("borderRadius", 4));
}

TEST_F(AnimatedPropsRegistryTest, surfaceStopKeepsOwnedSnapshots) {
  updateRaw(folly::dynamic::object("opacity", 0.25));
  auto committed = registry.getMap(1);
  registry.clearOnSurfaceStop(1);

  EXPECT_TRUE(committed->families.contains(node->getFamilyShared()));
  folly::dynamic expected = folly::dynamic::object("opacity", 0.25);
  EXPECT_EQ(*committed->map.at(10)->rawProps, expected);
  EXPECT_TRUE(registry.getMap(1) == nullptr);
}

#ifdef RN_SERIALIZABLE_STATE
class RegistryBinaryFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableBinaryPropsAndroid() override {
    return true;
  }
  bool enablePropsUpdateReconciliationAndroid() override {
    return true;
  }
};

TEST_F(AnimatedPropsRegistryTest, binaryClearReleasesUnneededStorage) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<RegistryBinaryFlags>());
  AnimationFrame frame;
  AnimatedPropsBuilder props;
  props.setOpacity(0.25f);
  auto values = std::exchange(props.records, {});
  for (int tag = 10; tag < 522; ++tag) {
    auto view = tag == 10
        ? node
        : builder.build(Element<ViewShadowNode>().surfaceId(1).tag(tag));
    frame.write(tag, view->getFamilyShared(), values);
  }
  for (int frameNumber = 0; frameNumber < 10; ++frameNumber) {
    registry.update(frame);
    auto snapshot = registry.snapshotForReplay(1);
    ASSERT_NE(snapshot, nullptr);
    EXPECT_GT(snapshot->records.retainedBytes(), 0u);
    std::weak_ptr<const RecordSurfaceSnapshot> reader = snapshot;
    registry.clear(1);
    snapshot.reset();
    EXPECT_TRUE(reader.expired());
  }
  registry.update(frame);
  auto snapshot = registry.snapshotForReplay(1);
  auto bytes = snapshot->records.retainedBytes();
  snapshot.reset();
  frame.reset();
  auto view = builder.build(Element<ViewShadowNode>().surfaceId(1).tag(600));
  std::weak_ptr<const ShadowNodeFamily> obsolete = node->getFamilyShared();
  frame.write(600, view->getFamilyShared(), values);
  frame.records.finishFrame();
  registry.update(frame);
  registry.clear(1);
  auto pending = registry.snapshotForReplay(1);
  ASSERT_NE(pending, nullptr);
  EXPECT_LT(pending->records.retainedBytes(), bytes / 8);
  EXPECT_EQ(pending->records.slots.size(), 1u);
  EXPECT_TRUE(pending->families.contains(view->getFamilyShared()));
  EXPECT_FALSE(pending->families.contains(node->getFamilyShared()));
  std::weak_ptr<const RecordSurfaceSnapshot> reader = pending;
  pending.reset();
  registry.clear(1);
  EXPECT_TRUE(reader.expired());
  node.reset();
  EXPECT_TRUE(obsolete.expired());
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST_F(AnimatedPropsRegistryTest, binarySnapshotsFollowReaderLifetimes) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<RegistryBinaryFlags>());
  AnimationFrame frame;
  AnimatedPropsBuilder props;
  props.setOpacity(0.25f);
  auto values = std::exchange(props.records, {});
  frame.write(10, node->getFamilyShared(), values);
  registry.update(frame);
  auto first = registry.snapshotForReplay(1);
  auto firstBytes = first->records.retainedBytes();
  EXPECT_GT(firstBytes, 0u);
  std::weak_ptr<const RecordSurfaceSnapshot> firstReader = first;
  std::weak_ptr<const ShadowNodeFamily> obsolete = node->getFamilyShared();
  auto replacement =
      builder.build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  frame.reset();
  frame.write(10, replacement->getFamilyShared(), values);
  registry.update(frame);
  auto second = registry.snapshotForReplay(1);
  auto secondBytes = second->records.retainedBytes();
  EXPECT_NE(first, second);
  EXPECT_GT(secondBytes, 0u);
  std::weak_ptr<const RecordSurfaceSnapshot> secondReader = second;
  node.reset();
  registry.clear(1);
  registry.animationsStopped();
  registry.clearOnSurfaceStop(1);
  EXPECT_EQ(first->records.retainedBytes(), firstBytes);
  EXPECT_EQ(second->records.retainedBytes(), secondBytes);
  EXPECT_FALSE(obsolete.expired());
  first.reset();
  EXPECT_TRUE(firstReader.expired());
  EXPECT_TRUE(obsolete.expired());
  second.reset();
  EXPECT_TRUE(secondReader.expired());
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST_F(
    AnimatedPropsRegistryTest,
    binaryPublicationPreservesReadersWhileStorageGrows) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<RegistryBinaryFlags>());
  for (bool holdReader : {false, true}) {
    AnimationFrame frame;
    AnimatedPropsBuilder props;
    props.setOpacity(0.25f);
    auto values = std::exchange(props.records, {});
    frame.write(10, node->getFamilyShared(), values);
    registry.update(frame);
    auto first = registry.snapshotForReplay(1);
    ASSERT_NE(first, nullptr);
    ASSERT_EQ(first->records.records(*first->records.find(10)).size(), 2u);
    auto firstBytes = first->records.retainedBytes();
    std::weak_ptr<const RecordSurfaceSnapshot> firstReader = first;
    if (!holdReader)
      first.reset();
    frame.reset();
    std::vector<int32_t> records(4098, 0);
    records[0] = (123 << 8) | static_cast<int32_t>(BinaryPropTag::String);
    records[1] = 4096;
    frame.write(10, node->getFamilyShared(), records);
    registry.update(frame);
    auto second = registry.snapshotForReplay(1);
    EXPECT_GT(second->records.retainedBytes(), firstBytes);
    EXPECT_EQ(second->records.records(*second->records.find(10)).size(), 4100u);
    if (holdReader) {
      EXPECT_EQ(first->records.retainedBytes(), firstBytes);
      EXPECT_EQ(first->records.records(*first->records.find(10)).size(), 2u);
    }
    std::weak_ptr<const RecordSurfaceSnapshot> secondReader = second;
    registry.clear(1);
    first.reset();
    second.reset();
    EXPECT_TRUE(firstReader.expired());
    EXPECT_TRUE(secondReader.expired());
  }
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST_F(
    AnimatedPropsRegistryTest,
    binaryPublicationReusesUnchangedRecordStorage) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<RegistryBinaryFlags>());
  AnimationFrame frame;
  AnimatedPropsBuilder props;
  props.setOpacity(0.25f);
  auto values = std::exchange(props.records, {});
  frame.write(10, node->getFamilyShared(), values);
  registry.update(frame);
  auto snapshot = registry.snapshotForReplay(1);
  auto bytes = snapshot->records.retainedBytes();
  EXPECT_GT(bytes, 0u);
  auto unchanged = registry.snapshotForReplay(1);
  EXPECT_EQ(snapshot, unchanged);
  EXPECT_EQ(unchanged->records.retainedBytes(), bytes);
  EXPECT_EQ(snapshot->records.ints.data(), unchanged->records.ints.data());
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST_F(AnimatedPropsRegistryTest, binaryBatchReservesOnlyIncomingStorage) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<RegistryBinaryFlags>());
  AnimatedPropsBuilder props;
  props.setOpacity(0.25f);
  auto values = std::exchange(props.records, {});
  std::vector<AnimationMutations> batches(1);
  AnimationFrame frame;
  for (int tag = 10; tag < 522; ++tag) {
    auto view = builder.build(Element<ViewShadowNode>().surfaceId(1).tag(tag));
    batches[0].records.push_back(
        {.tag = tag, .family = view->getFamilyShared(), .records = values});
    frame.write(tag, view->getFamilyShared(), values);
  }
  auto otherSurface =
      builder.build(Element<ViewShadowNode>().surfaceId(2).tag(600));
  batches[0].records.push_back(
      {.tag = 600,
       .family = otherSurface->getFamilyShared(),
       .records = values});
  frame.write(600, otherSurface->getFamilyShared(), values);
  for (bool useFrame : {false, true}) {
    for (int cycle = 0; cycle < 2; ++cycle) {
      if (useFrame)
        registry.update(frame);
      else
        registry.update(batches);
      auto snapshot = registry.snapshotForReplay(1);
      EXPECT_EQ(
          snapshot->records.retainedBytes(),
          512 * (sizeof(AnimatedRecordSlot) + 2 * sizeof(int32_t)) +
              1024 * sizeof(uint32_t));
      ASSERT_EQ(snapshot->records.slots.size(), 512u);
      std::weak_ptr<const RecordSurfaceSnapshot> reader = snapshot;
      registry.clear(1);
      snapshot.reset();
      EXPECT_TRUE(reader.expired());
    }
  }
  ReactNativeFeatureFlags::dangerouslyReset();
}

TEST_F(AnimatedPropsRegistryTest, binaryStopDoesNotCopyReaderHeldSnapshot) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<RegistryBinaryFlags>());
  AnimationFrame frame;
  AnimatedPropsBuilder props;
  props.setOpacity(0.25f);
  auto values = std::exchange(props.records, {});
  frame.write(10, node->getFamilyShared(), values);
  registry.update(frame);
  auto reader = registry.snapshotForReplay(1);
  auto bytes = reader->records.retainedBytes();
  EXPECT_GT(bytes, 0u);
  std::weak_ptr<const RecordSurfaceSnapshot> snapshot = reader;
  registry.animationsStopped();
  auto stopped = registry.snapshotForReplay(1);
  EXPECT_EQ(stopped, reader);
  EXPECT_EQ(stopped->records.retainedBytes(), bytes);
  registry.clear(1);
  EXPECT_EQ(reader->records.retainedBytes(), bytes);
  stopped.reset();
  reader.reset();
  EXPECT_TRUE(snapshot.expired());
  ReactNativeFeatureFlags::dangerouslyReset();
}

#endif

TEST_F(AnimatedPropsRegistryTest, legacyPublicationMatchesSnapshotAllocations) {
  struct ReferenceSnapshot {
    ReplayFamilies families;
    SnapshotMap map;
  };
  std::shared_ptr<const ReferenceSnapshot> reference;
  for (int publication = 0; publication < 3; ++publication) {
    auto pending = std::make_unique<PropsSnapshot>();
    pending->rawProps = std::make_unique<folly::dynamic>(
        folly::dynamic::object("opacity", publication / 4.0));
    updateRaw(*pending->rawProps);

    auto next = reference ? std::make_shared<ReferenceSnapshot>(*reference)
                          : std::make_shared<ReferenceSnapshot>();
    next->families.insert(node->getFamilyShared());
    auto current = next->map.find(10);
    if (current == next->map.end()) {
      next->map.emplace(10, std::move(pending));
    } else {
      auto snapshot = std::make_shared<PropsSnapshot>();
      snapshot->rawProps =
          std::make_unique<folly::dynamic>(*current->second->rawProps);
      (*snapshot->rawProps)["opacity"] = (*pending->rawProps)["opacity"];
      current->second = std::move(snapshot);
    }
    reference = std::move(next);

    auto actual = registry.getMap(1);

    EXPECT_EQ(*actual->map.at(10)->rawProps, *reference->map.at(10)->rawProps);
  }
}

TEST_F(AnimatedPropsRegistryTest, keepsLatestText) {
  update({.props = {}, .rawProps = nullptr, .text = "1"});
  EXPECT_EQ(snapshot().text, "1");

  update({.props = {}, .rawProps = nullptr, .text = "2"});
  EXPECT_EQ(snapshot().text, "2");

  updateRaw(folly::dynamic::object("opacity", 0.25));
  EXPECT_EQ(snapshot().text, "2");
}

TEST_F(AnimatedPropsRegistryTest, builderDoesNotCarryTextToTheNextProps) {
  AnimatedPropsBuilder propsBuilder;
  propsBuilder.setText("1");
  EXPECT_EQ(propsBuilder.get().text, "1");
  EXPECT_FALSE(propsBuilder.get().text.has_value());
}

TEST_F(AnimatedPropsRegistryTest, childrenWithTextWritesFirstRawText) {
  auto rawTextElement = [](Tag tag, std::string text) {
    return Element<RawTextShadowNode>().surfaceId(1).tag(tag).props(
        [text = std::move(text)]() {
          auto props = std::make_shared<RawTextProps>();
          props->text = text;
          return props;
        });
  };
  auto textNode = builder.build(
      Element<TextShadowNode>().surfaceId(1).tag(20).children(
          {Element<TextShadowNode>().surfaceId(1).tag(21),
           rawTextElement(22, "old"),
           rawTextElement(23, "static")}));

  auto children = childrenWithText(*textNode, {}, "new");

  auto textOf = [](const ShadowNode& node) {
    return static_cast<const RawTextProps&>(*node.getProps()).text;
  };
  EXPECT_EQ(children->at(0), textNode->getChildren().at(0));
  EXPECT_EQ(children->at(1)->getTag(), 22);
  EXPECT_EQ(textOf(*children->at(1)), "new");
  EXPECT_EQ(textOf(*textNode->getChildren().at(1)), "old");
  EXPECT_EQ(children->at(2), textNode->getChildren().at(2));
}

TEST_F(AnimatedPropsRegistryTest, childrenWithTextKeepsNodeWithoutRawText) {
  auto textNode = builder.build(Element<TextShadowNode>().surfaceId(1).tag(20));
  EXPECT_EQ(childrenWithText(*textNode, {}, "new"), nullptr);
}

} // namespace facebook::react
