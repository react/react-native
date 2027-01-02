/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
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
#include <atomic>
#include <thread>

namespace facebook::react {

class AnimatedPropsRegistryTest : public ::testing::Test {
 protected:
  ComponentBuilder builder =
      simpleComponentBuilder(std::make_shared<ContextContainer>());
  std::shared_ptr<ViewShadowNode> node =
      builder.build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  AnimatedPropsRegistry registry;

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

  std::shared_ptr<const PropsSnapshot> lastSnapshot;

  const PropsSnapshot& snapshot() {
    auto map = registry.getMap(1).second;
    EXPECT_NE(map, nullptr);
    lastSnapshot = map->at(10);
    return *lastSnapshot;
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

TEST_F(
    AnimatedPropsRegistryTest,
    transformOverrideIsEmptyWithoutAnimatedTransform) {
  EXPECT_EQ(registry.getTransformOverride(*node), std::nullopt);
  updateRaw(folly::dynamic::object("opacity", 0.5));
  EXPECT_EQ(registry.getTransformOverride(*node), std::nullopt);
}

TEST_F(AnimatedPropsRegistryTest, transformOverridePrefersPendingUpdates) {
  AnimatedPropsBuilder builder;
  builder.setTransform(Transform::Translate(10, 0, 0));
  update(builder.get());
  snapshot();
  updateRaw(
      folly::dynamic::object(
          "transform",
          folly::dynamic::array(folly::dynamic::object("translateX", 20))));

  // The typed value is applied over the raw one on commit, whichever is newer.
  auto transform = registry.getTransformOverride(*node);
  ASSERT_TRUE(transform.has_value());
  EXPECT_FLOAT_EQ(transform->matrix[12], 10);

  builder.setTransform(Transform::Translate(30, 0, 0));
  update(builder.get());
  transform = registry.getTransformOverride(*node);
  ASSERT_TRUE(transform.has_value());
  EXPECT_FLOAT_EQ(transform->matrix[12], 30);

  // The lookup leaves the pending update for the commit hook.
  EXPECT_TRUE(snapshot().props->transform == Transform::Translate(30, 0, 0));
}

TEST_F(AnimatedPropsRegistryTest, transformOverrideParsesRawProps) {
  updateRaw(
      folly::dynamic::object(
          "transform",
          folly::dynamic::array(folly::dynamic::object("translateY", 40))));
  auto transform = registry.getTransformOverride(*node);
  ASSERT_TRUE(transform.has_value());
  EXPECT_FLOAT_EQ(transform->matrix[13], 40);

  // A null value resets the transform, like on commit.
  updateRaw(folly::dynamic::object("transform", nullptr));
  transform = registry.getTransformOverride(*node);
  ASSERT_TRUE(transform.has_value());
  EXPECT_EQ(transform->matrix, Transform::Identity().matrix);
}

TEST_F(
    AnimatedPropsRegistryTest,
    transformOverrideWithoutContextContainerIgnoresRawProps) {
  auto builderWithoutContextContainer = simpleComponentBuilder();
  auto nodeWithoutContextContainer = builderWithoutContextContainer.build(
      Element<ViewShadowNode>().surfaceId(1).tag(10));

  // Raw values cannot be parsed, so the committed transform is used.
  updateRaw(
      folly::dynamic::object(
          "transform",
          folly::dynamic::array(folly::dynamic::object("translateX", 20))));
  EXPECT_EQ(
      registry.getTransformOverride(*nodeWithoutContextContainer),
      std::nullopt);

  // Typed values need no parsing.
  AnimatedPropsBuilder builder;
  builder.setTransform(Transform::Translate(30, 0, 0));
  update(builder.get());
  auto transform = registry.getTransformOverride(*nodeWithoutContextContainer);
  ASSERT_TRUE(transform.has_value());
  EXPECT_FLOAT_EQ(transform->matrix[12], 30);
}

TEST_F(AnimatedPropsRegistryTest, stoppedSurfacesIgnoreUpdates) {
  registry.clearOnSurfaceStop(1);
  updateRaw(folly::dynamic::object("opacity", 0.5));
  registry.initializeSurface(1);
  auto map = registry.getMap(1).second;
  EXPECT_TRUE(!map || map->empty());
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

TEST_F(AnimatedPropsRegistryTest, concurrentGetMapClearAndSurfaceStop) {
  constexpr int kNumViews = 16;
  constexpr int kIterations = 200;

  std::vector<std::shared_ptr<ViewShadowNode>> views;
  views.reserve(kNumViews);
  for (int i = 0; i < kNumViews; ++i) {
    views.push_back(
        builder.build(Element<ViewShadowNode>().surfaceId(1).tag(100 + i)));
  }

  std::atomic<bool> start{false};
  std::atomic<bool> done{false};

  std::thread writer([&]() {
    while (!start.load(std::memory_order_acquire)) {
    }
    for (int iter = 0; iter < kIterations; ++iter) {
      std::vector<AnimationMutations> batches(1);
      for (int i = 0; i < kNumViews; ++i) {
        AnimatedPropsBuilder propsBuilder;
        propsBuilder.setOpacity(static_cast<Float>((iter + i) % 100) / 100.0f);
        propsBuilder.setText(std::to_string(iter + i));
        folly::dynamic raw = folly::dynamic::object("zIndex", iter + i);
        propsBuilder.storeDynamic(raw);
        batches[0].batch.push_back(
            AnimationMutation{
                .tag = views[i]->getTag(),
                .family = views[i]->getFamilyShared(),
                .props = propsBuilder.get()});
      }
      registry.update(batches);
    }
    done.store(true, std::memory_order_release);
  });

  std::thread reader([&]() {
    while (!start.load(std::memory_order_acquire)) {
    }
    while (!done.load(std::memory_order_acquire)) {
      const auto [families, map] = registry.getMap(1);
      if (!families || !map) {
        continue;
      }
      for (const auto& family : *families) {
        if (auto it = map->find(family->getTag()); it != map->end()) {
          const auto& snapshot = it->second;
          BaseViewProps viewProps;
          for (const auto& propName : snapshot->propNames) {
            updateProp(propName, viewProps, *snapshot);
          }
          if (snapshot->rawProps) {
            EXPECT_TRUE(snapshot->rawProps->isObject());
          }
          if (snapshot->text) {
            EXPECT_FALSE(snapshot->text->empty());
          }
        }
      }
    }
  });

  std::thread clearer([&]() {
    while (!start.load(std::memory_order_acquire)) {
    }
    int iter = 0;
    while (!done.load(std::memory_order_acquire)) {
      if (iter % 10 == 0) {
        registry.clearOnSurfaceStop(1);
        registry.initializeSurface(1);
      } else {
        registry.clear(1);
      }
      ++iter;
    }
  });

  start.store(true, std::memory_order_release);
  writer.join();
  reader.join();
  clearer.join();
}

std::vector<AnimationMutations> rawMutations(
    const std::shared_ptr<const ShadowNodeFamily>& family,
    const folly::dynamic& props) {
  std::vector<AnimationMutations> batches(1);
  batches[0].batch.push_back(
      AnimationMutation{
          .tag = 10,
          .family = family,
          .props = AnimatedProps{
              .props = {}, .rawProps = std::make_unique<RawProps>(props)}});
  return batches;
}

TEST_F(AnimatedPropsRegistryTest, releasedPropsReplacePendingAnimatedValues) {
  updateRaw(folly::dynamic::object("opacity", 0.2)("borderRadius", 4));
  registry.releaseProps(
      node->getFamilyShared(), folly::dynamic::object("opacity", 0.6));
  expectRawProps(folly::dynamic::object("opacity", 0.6)("borderRadius", 4));
}

TEST_F(AnimatedPropsRegistryTest, releasedPropsReplaceCommittedAnimatedValues) {
  updateRaw(folly::dynamic::object("opacity", 0.2)("borderRadius", 4));
  snapshot();
  registry.releaseProps(
      node->getFamilyShared(), folly::dynamic::object("opacity", nullptr));
  expectRawProps(folly::dynamic::object("opacity", nullptr)("borderRadius", 4));
}

TEST_F(AnimatedPropsRegistryTest, releaseWithoutAnimatedValuesStillCommits) {
  registry.releaseProps(
      node->getFamilyShared(), folly::dynamic::object("opacity", 1));
  auto [families, map] = registry.getMap(1);
  ASSERT_NE(families, nullptr);
  EXPECT_TRUE(families->contains(node->getFamilyShared()));
  expectRawProps(folly::dynamic::object("opacity", 1));
}

TEST_F(AnimatedPropsRegistryTest, laterUpdatesDropReleasedProps) {
  updateRaw(folly::dynamic::object("opacity", 0.2));
  registry.releaseProps(
      node->getFamilyShared(), folly::dynamic::object("opacity", 0.6));

  // A frame computed before the release reaches the registry after it.
  auto batches = rawMutations(
      node->getFamilyShared(),
      folly::dynamic::object("opacity", 0.2)("borderRadius", 4));
  registry.dropReleasedProps(batches);
  ASSERT_EQ(batches[0].batch.size(), 1);
  EXPECT_EQ(
      batches[0].batch[0].props.rawProps->toDynamic(),
      folly::dynamic(folly::dynamic::object("borderRadius", 4)));
  registry.update(batches);

  expectRawProps(folly::dynamic::object("opacity", 0.6)("borderRadius", 4));
}

TEST_F(AnimatedPropsRegistryTest, updatesWithOnlyReleasedPropsAreRemoved) {
  registry.releaseProps(
      node->getFamilyShared(), folly::dynamic::object("opacity", 0.6));
  auto batches = rawMutations(
      node->getFamilyShared(), folly::dynamic::object("opacity", 0.2));
  registry.dropReleasedProps(batches);
  EXPECT_TRUE(batches[0].batch.empty());
}

TEST_F(AnimatedPropsRegistryTest, releasedPropsCanBeAnimatedAfterDisconnect) {
  registry.releaseProps(
      node->getFamilyShared(), folly::dynamic::object("opacity", 0.6));
  registry.onAnimatedNodeDisconnected(node->getFamilyShared());

  auto batches = rawMutations(
      node->getFamilyShared(), folly::dynamic::object("opacity", 0.3));
  registry.dropReleasedProps(batches);
  ASSERT_EQ(batches[0].batch.size(), 1);
  registry.update(batches);
  expectRawProps(folly::dynamic::object("opacity", 0.3));
}

} // namespace facebook::react
