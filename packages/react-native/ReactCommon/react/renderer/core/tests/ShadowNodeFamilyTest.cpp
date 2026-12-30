/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <atomic>
#include <chrono>
#include <exception>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <react/renderer/componentregistry/ComponentDescriptorProviderRegistry.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/core/ConcreteState.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>

using namespace facebook::react;

TEST(ShadowNodeFamilyTest, sealObjectCorrectly) {
  /*
   * The structure:
   * <A>
   *  <AA>
   *    <AAA/>
   *  </AA>
   * </A>
   */
  ComponentDescriptorProviderRegistry componentDescriptorProviderRegistry{};
  auto eventDispatcher = EventDispatcher::Shared{};
  auto componentDescriptorRegistry =
      componentDescriptorProviderRegistry.createComponentDescriptorRegistry(
          ComponentDescriptorParameters{
              .eventDispatcher = eventDispatcher,
              .contextContainer = nullptr,
              .flavor = nullptr});

  componentDescriptorProviderRegistry.add(
      concreteComponentDescriptorProvider<ViewComponentDescriptor>());

  auto builder = ComponentBuilder{componentDescriptorRegistry};

  auto shadowNodeAAA = std::shared_ptr<ViewShadowNode>{};
  auto shadowNodeAA = std::shared_ptr<ViewShadowNode>{};

  // clang-format off
  auto elementA =
      Element<ViewShadowNode>()
        .tag(1)
        .finalize([](ViewShadowNode &shadowNode){
          shadowNode.sealRecursive();
        })
        .children({
          Element<ViewShadowNode>()
            .tag(2)
            .reference(shadowNodeAA)
            .children({
              Element<ViewShadowNode>()
                .reference(shadowNodeAAA)
                .tag(3)
            })
        });
  auto elementB =
    Element<ViewShadowNode>()
      .tag(1)
      .finalize([](ViewShadowNode &shadowNode){
        shadowNode.sealRecursive();
      });
  // clang-format on

  auto shadowNodeA = builder.build(elementA);
  auto shadowNodeB = builder.build(elementB);

  // Negative case:
  auto ancestors1 = shadowNodeB->getFamily().getAncestors(*shadowNodeA);
  EXPECT_EQ(ancestors1.size(), 0);

  // Positive case:
  auto ancestors2 = shadowNodeAAA->getFamily().getAncestors(*shadowNodeA);
  EXPECT_EQ(ancestors2.size(), 2);
  EXPECT_EQ(&ancestors2[0].first.get(), shadowNodeA.get());
  EXPECT_EQ(&ancestors2[1].first.get(), shadowNodeAA.get());
}

TEST(ShadowNodeFamilyTest, findsAncestorsAfterSiblingsMove) {
  ComponentDescriptorProviderRegistry componentDescriptorProviderRegistry{};
  auto componentDescriptorRegistry =
      componentDescriptorProviderRegistry.createComponentDescriptorRegistry(
          ComponentDescriptorParameters{
              .eventDispatcher = EventDispatcher::Shared{},
              .contextContainer = nullptr,
              .flavor = nullptr});
  componentDescriptorProviderRegistry.add(
      concreteComponentDescriptorProvider<ViewComponentDescriptor>());
  auto builder = ComponentBuilder{componentDescriptorRegistry};

  auto parent = builder.build(
      Element<ViewShadowNode>().tag(1).children(
          {Element<ViewShadowNode>().tag(2),
           Element<ViewShadowNode>().tag(3),
           Element<ViewShadowNode>().tag(4),
           Element<ViewShadowNode>().tag(5)}));
  auto children = parent->getChildren();

  auto cloneWithChildren =
      [&](std::vector<std::shared_ptr<const ShadowNode>> newChildren) {
        return parent->clone(
            {.children = std::make_shared<
                 const std::vector<std::shared_ptr<const ShadowNode>>>(
                 std::move(newChildren))});
      };
  auto reordered =
      cloneWithChildren({children[3], children[2], children[1], children[0]});
  auto withoutFirst =
      cloneWithChildren({children[1], children[2], children[3]});

  auto indexIn = [](const ShadowNode& child, const ShadowNode& ancestor) {
    auto ancestors = child.getFamily().getAncestors(ancestor);
    return ancestors.empty() ? -1 : ancestors[0].second;
  };

  // Each lookup starts from the index that the previous one found in another
  // revision of the parent.
  for (int i = 0; i < 4; i++) {
    EXPECT_EQ(indexIn(*children[i], *parent), i);
    EXPECT_EQ(indexIn(*children[i], *reordered), 3 - i);
    EXPECT_EQ(indexIn(*children[i], *withoutFirst), i - 1);
    EXPECT_EQ(indexIn(*children[i], *parent), i);
  }
}

TEST(ShadowNodeFamilyTest, callsDestroyedCallbackWhetherOrNotMounted) {
  ComponentDescriptorProviderRegistry componentDescriptorProviderRegistry{};
  auto componentDescriptorRegistry =
      componentDescriptorProviderRegistry.createComponentDescriptorRegistry(
          ComponentDescriptorParameters{
              .eventDispatcher = EventDispatcher::Shared{},
              .contextContainer = nullptr,
              .flavor = nullptr});
  componentDescriptorProviderRegistry.add(
      concreteComponentDescriptorProvider<ViewComponentDescriptor>());
  auto builder = ComponentBuilder{componentDescriptorRegistry};

  auto mountedShadowNode = builder.build(Element<ViewShadowNode>().tag(1));
  auto unmountedShadowNode = builder.build(Element<ViewShadowNode>().tag(2));
  auto destroyedFamilies = std::vector<std::pair<Tag, bool>>{};
  for (const auto& shadowNode : {mountedShadowNode, unmountedShadowNode}) {
    shadowNode->getFamilyShared()->onFamilyDestroyed(
        [&](const ShadowNodeFamily& family) {
          destroyedFamilies.emplace_back(
              family.getTag(), family.hasBeenMounted());
        });
  }
  mountedShadowNode->setMounted(true);

  mountedShadowNode.reset();
  unmountedShadowNode.reset();

  EXPECT_EQ(
      destroyedFamilies,
      (std::vector<std::pair<Tag, bool>>{{1, true}, {2, false}}));
}

TEST(ShadowNodeFamilyTest, deprecatedUnmountedCallbackSkipsMountedFamilies) {
  ComponentDescriptorProviderRegistry componentDescriptorProviderRegistry{};
  auto componentDescriptorRegistry =
      componentDescriptorProviderRegistry.createComponentDescriptorRegistry(
          ComponentDescriptorParameters{
              .eventDispatcher = EventDispatcher::Shared{},
              .contextContainer = nullptr,
              .flavor = nullptr});
  componentDescriptorProviderRegistry.add(
      concreteComponentDescriptorProvider<ViewComponentDescriptor>());
  auto builder = ComponentBuilder{componentDescriptorRegistry};

  auto mountedShadowNode = builder.build(Element<ViewShadowNode>().tag(1));
  auto unmountedShadowNode = builder.build(Element<ViewShadowNode>().tag(2));
  auto destroyedTags = std::vector<Tag>{};
  for (const auto& shadowNode : {mountedShadowNode, unmountedShadowNode}) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    // NOLINTNEXTLINE(facebook-hte-Deprecated)
    shadowNode->getFamilyShared()->onUnmountedFamilyDestroyed(
        [&](const ShadowNodeFamily& family) {
          destroyedTags.push_back(family.getTag());
        });
#pragma clang diagnostic pop
  }
  mountedShadowNode->setMounted(true);

  mountedShadowNode.reset();
  unmountedShadowNode.reset();

  EXPECT_EQ(destroyedTags, std::vector<Tag>{2});
}

namespace {

struct CounterStateData {
  int value{0};

#ifdef RN_SERIALIZABLE_STATE
  explicit CounterStateData(int value) : value(value) {}

  CounterStateData(
      const CounterStateData& /*previousState*/,
      const folly::dynamic& data)
      : value(static_cast<int>(data.getInt())) {}

  folly::dynamic getDynamic() const {
    return value;
  }
#endif
};

using CounterState = ConcreteState<CounterStateData>;

static_assert(std::is_copy_constructible_v<CounterState>);
static_assert(std::is_copy_assignable_v<CounterState>);

} // namespace

TEST(ShadowNodeFamilyTest, copiesConcreteState) {
  ComponentDescriptorProviderRegistry registry{};
  auto componentDescriptorRegistry = registry.createComponentDescriptorRegistry(
      ComponentDescriptorParameters{
          .eventDispatcher = EventDispatcher::Shared{},
          .contextContainer = nullptr,
          .flavor = nullptr});
  registry.add(concreteComponentDescriptorProvider<ViewComponentDescriptor>());
  const auto& descriptor = componentDescriptorRegistry->at("View");

  auto family = descriptor.createFamily(
      {.tag = 1, .surfaceId = 1, .instanceHandle = nullptr});

  auto s1 = std::make_shared<const CounterState>(
      std::make_shared<const CounterStateData>(CounterStateData{1}), family);
  auto s2 = std::make_shared<const CounterState>(
      std::make_shared<const CounterStateData>(CounterStateData{2}), *s1);
  family->setMostRecentState(s1);
  family->setMostRecentState(s2);

  auto copy = *s1;
  EXPECT_EQ(copy.getData().value, 1);
  EXPECT_EQ(copy.getRevision(), s1->getRevision());
  EXPECT_EQ(copy.getMostRecentStateIfObsolete(), s2);

  copy = *s2;
  EXPECT_EQ(copy.getData().value, 2);
  EXPECT_EQ(copy.getRevision(), s2->getRevision());
  EXPECT_EQ(copy.getMostRecentStateIfObsolete(), nullptr);
}

TEST(ShadowNodeFamilyTest, stateObsoleteProgressionAndLockFreeRead) {
  ComponentDescriptorProviderRegistry registry{};
  auto componentDescriptorRegistry = registry.createComponentDescriptorRegistry(
      ComponentDescriptorParameters{
          .eventDispatcher = EventDispatcher::Shared{},
          .contextContainer = nullptr,
          .flavor = nullptr});
  registry.add(concreteComponentDescriptorProvider<ViewComponentDescriptor>());
  const auto& descriptor = componentDescriptorRegistry->at("View");

  auto family = descriptor.createFamily(
      {.tag = 1, .surfaceId = 1, .instanceHandle = nullptr});

  auto s1 = std::make_shared<const CounterState>(
      std::make_shared<const CounterStateData>(CounterStateData{1}), family);
  family->setMostRecentState(s1);
  EXPECT_EQ(s1->getMostRecentStateIfObsolete(), nullptr);

  auto s2 = std::make_shared<const CounterState>(
      std::make_shared<const CounterStateData>(CounterStateData{2}), *s1);
  family->setMostRecentState(s2);
  EXPECT_EQ(s1->getMostRecentStateIfObsolete(), s2);
  EXPECT_EQ(s2->getMostRecentStateIfObsolete(), nullptr);

  // Re-committing an obsolete state must not regress mostRecentState_.
  family->setMostRecentState(s1);
  EXPECT_EQ(family->getMostRecentState(), s2);
  EXPECT_EQ(s2->getMostRecentStateIfObsolete(), nullptr);

  auto s3 = std::make_shared<const CounterState>(
      std::make_shared<const CounterStateData>(CounterStateData{3}), *s2);
  family->setMostRecentState(s3);
  EXPECT_EQ(s1->getMostRecentStateIfObsolete(), s3);
  EXPECT_EQ(s2->getMostRecentStateIfObsolete(), s3);
  EXPECT_EQ(s3->getMostRecentStateIfObsolete(), nullptr);

  // Destroying the family returns null even for an obsolete state.
  family.reset();
  EXPECT_EQ(s1->getMostRecentStateIfObsolete(), nullptr);
}

TEST(ShadowNodeFamilyTest, concurrentStatePublishObservesPublishedState) {
  ComponentDescriptorProviderRegistry registry{};
  auto componentDescriptorRegistry = registry.createComponentDescriptorRegistry(
      ComponentDescriptorParameters{
          .eventDispatcher = EventDispatcher::Shared{},
          .contextContainer = nullptr,
          .flavor = nullptr});
  registry.add(concreteComponentDescriptorProvider<ViewComponentDescriptor>());
  const auto& descriptor = componentDescriptorRegistry->at("View");

  auto family = descriptor.createFamily(
      {.tag = 1, .surfaceId = 1, .instanceHandle = nullptr});

  constexpr int kRevisions = 500;
  std::vector<std::shared_ptr<const CounterState>> states;
  states.reserve(kRevisions);
  states.push_back(
      std::make_shared<const CounterState>(
          std::make_shared<const CounterStateData>(CounterStateData{0}),
          family));
  for (int i = 1; i < kRevisions; ++i) {
    states.push_back(
        std::make_shared<const CounterState>(
            std::make_shared<const CounterStateData>(CounterStateData{i}),
            *states[i - 1]));
  }

  family->setMostRecentState(states[0]);

  // Ping-pong each revision between writer and reader so the reader actively
  // races the false -> true transition of isObsolete_ on every step.
  std::atomic<int> readerReadyFor{0};
  std::atomic<bool> stopWriter{false};
  std::thread writer([&] {
    for (int i = 1; i < kRevisions; ++i) {
      while (readerReadyFor.load(std::memory_order_acquire) < i) {
        if (stopWriter.load()) {
          return;
        }
        std::this_thread::yield();
      }
      family->setMostRecentState(states[i]);
    }
  });

  int neverObsolete = -1;
  for (int i = 1; i < kRevisions; ++i) {
    EXPECT_EQ(states[i - 1]->getMostRecentStateIfObsolete(), nullptr);
    readerReadyFor.store(i, std::memory_order_release);

    State::Shared observed;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (observed == nullptr && std::chrono::steady_clock::now() < deadline) {
      observed = states[i - 1]->getMostRecentStateIfObsolete();
    }
    if (observed == nullptr) {
      neverObsolete = i - 1;
      break;
    }
    EXPECT_EQ(observed, states[i]);
  }

  // Join the writer before failing on a timeout, because destroying a joinable
  // thread calls std::terminate
  stopWriter.store(true);
  writer.join();
  ASSERT_EQ(neverObsolete, -1)
      << "State " << neverObsolete << " never became obsolete";
  EXPECT_EQ(states.back()->getMostRecentStateIfObsolete(), nullptr);
  EXPECT_EQ(family->getMostRecentState(), states.back());
}

TEST(ShadowNodeFamilyTest, statelessShadowNodeKeepsNullMostRecentState) {
  ComponentDescriptorProviderRegistry registry{};
  auto componentDescriptorRegistry = registry.createComponentDescriptorRegistry(
      ComponentDescriptorParameters{
          .eventDispatcher = EventDispatcher::Shared{},
          .contextContainer = nullptr,
          .flavor = nullptr});
  registry.add(concreteComponentDescriptorProvider<ViewComponentDescriptor>());
  auto builder = ComponentBuilder{componentDescriptorRegistry};

  auto node = builder.build(Element<ViewShadowNode>().surfaceId(1).tag(1));
  EXPECT_EQ(node->getState(), nullptr);
  EXPECT_EQ(node->getFamily().getMostRecentState(), nullptr);

  node->setMounted(true);
  EXPECT_EQ(node->getFamily().getMostRecentState(), nullptr);
}
