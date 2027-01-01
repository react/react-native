/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <benchmark/benchmark.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/components/root/RootShadowNode.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <react/renderer/mounting/Differentiator.h>
#include <algorithm>
#include <memory>
#include <random>
#include <vector>

namespace facebook::react {

namespace {

using ShadowNodeList = std::vector<std::shared_ptr<const ShadowNode>>;

class DifferentiatorFlags final : public ReactNativeFeatureFlagsDefaults {
 public:
  DifferentiatorFlags(bool enableDirectSubtreeMutations, bool enableViewCulling)
      : enableDirectSubtreeMutations_(enableDirectSubtreeMutations),
        enableViewCulling_(enableViewCulling) {}

  bool enableDirectSubtreeMutations() override {
    return enableDirectSubtreeMutations_;
  }

  bool enableViewCulling() override {
    return enableViewCulling_;
  }

 private:
  bool enableDirectSubtreeMutations_;
  bool enableViewCulling_;
};

/*
 * Builds trees of the shape apps render: a list of views inside a container
 * view under the root.
 */
class TreeBuilder {
 public:
  TreeBuilder() : builder_(simpleComponentBuilder()) {
    concreteProps_ = std::make_shared<ViewProps>();
    concreteProps_->nativeId = "concrete";
    flattenedProps_ = std::make_shared<ViewProps>();
    builder_.build(
        Element<RootShadowNode>().surfaceId(1).tag(1).reference(root_).children(
            {Element<ViewShadowNode>()
                 .surfaceId(1)
                 .tag(2)
                 .props(concreteProps_)
                 .reference(container_)}));
  }

  std::shared_ptr<const ShadowNode> view(Tag tag) {
    std::shared_ptr<ViewShadowNode> node;
    builder_.build(
        Element<ViewShadowNode>()
            .surfaceId(1)
            .tag(tag)
            .props(concreteProps_)
            .reference(node));
    return node;
  }

  // A view with `childCount` concrete children, concrete or flattened itself
  std::shared_ptr<ViewShadowNode>
  viewWithChildren(Tag tag, int childCount, bool flattened) {
    std::vector<ElementFragment> children;
    for (int i = 1; i <= childCount; ++i) {
      children.push_back(
          Element<ViewShadowNode>().surfaceId(1).tag(tag + i).props(
              concreteProps_));
    }
    std::shared_ptr<ViewShadowNode> node;
    builder_.build(
        Element<ViewShadowNode>()
            .surfaceId(1)
            .tag(tag)
            .props(flattened ? flattenedProps_ : concreteProps_)
            .reference(node)
            .children(std::move(children)));
    return node;
  }

  // A complete tree of concrete views with `fanOut` children per view
  std::shared_ptr<const ShadowNode> tree(Tag& nextTag, int depth, int fanOut) {
    auto children = std::make_shared<ShadowNodeList>();
    if (depth > 1) {
      for (int i = 0; i < fanOut; ++i) {
        children->push_back(tree(nextTag, depth - 1, fanOut));
      }
    }
    return view(nextTag++)->clone({.children = children});
  }

  std::shared_ptr<const RootShadowNode> root(const ShadowNodeList& items) {
    auto container = container_->clone(
        {.children = std::make_shared<ShadowNodeList>(items)});
    auto root =
        std::static_pointer_cast<RootShadowNode>(root_->ShadowNode::clone(
            {.children = std::make_shared<ShadowNodeList>(
                 ShadowNodeList{std::move(container)})}));
    root->layoutIfNeeded();
    return root;
  }

  std::shared_ptr<const ViewProps> concreteProps() const {
    return concreteProps_;
  }

 private:
  ComponentBuilder builder_;
  std::shared_ptr<ViewProps> concreteProps_;
  std::shared_ptr<ViewProps> flattenedProps_;
  std::shared_ptr<RootShadowNode> root_;
  std::shared_ptr<ViewShadowNode> container_;
};

ShadowNodeList listOfViews(TreeBuilder& builder, int count) {
  ShadowNodeList items;
  items.reserve(count);
  for (int i = 0; i < count; ++i) {
    items.push_back(builder.view(static_cast<Tag>(100 + i)));
  }
  return items;
}

// Calculates the mutations from `before` to `after` with the feature flags
// given by the benchmark's arguments
void diff(
    benchmark::State& state,
    const RootShadowNode& before,
    const RootShadowNode& after) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(
      std::make_unique<DifferentiatorFlags>(
          state.range(0) != 0, state.range(1) != 0));
  for (auto _ : state) {
    auto mutations = calculateShadowViewMutations(before, after);
    benchmark::DoNotOptimize(mutations);
  }
  ReactNativeFeatureFlags::dangerouslyReset();
}

void reverse200(benchmark::State& state) {
  TreeBuilder builder;
  auto items = listOfViews(builder, 200);
  auto before = builder.root(items);
  std::reverse(items.begin(), items.end());
  diff(state, *before, *builder.root(items));
}

void shuffle200(benchmark::State& state) {
  TreeBuilder builder;
  auto items = listOfViews(builder, 200);
  auto before = builder.root(items);
  std::shuffle(items.begin(), items.end(), std::mt19937(42));
  diff(state, *before, *builder.root(items));
}

void moveFiveOf200(benchmark::State& state) {
  TreeBuilder builder;
  auto items = listOfViews(builder, 200);
  auto before = builder.root(items);
  for (auto [from, to] :
       {std::pair{5, 190},
        std::pair{150, 10},
        std::pair{40, 120},
        std::pair{180, 2},
        std::pair{99, 175}}) {
    auto item = items[from];
    items.erase(items.begin() + from);
    items.insert(items.begin() + to, item);
  }
  diff(state, *before, *builder.root(items));
}

// Removes 40 of 200 views, inserts 40 views with two children each, and
// reorders the remaining views
void removeInsertAndReorder200(benchmark::State& state) {
  TreeBuilder builder;
  auto items = listOfViews(builder, 200);
  auto before = builder.root(items);
  ShadowNodeList after;
  for (int i = 0; i < 160; ++i) {
    after.push_back(items[(i * 7) % 160]);
  }
  for (int i = 0; i < 40; ++i) {
    after.insert(
        after.begin() + (i * 5) % after.size(),
        builder.viewWithChildren(static_cast<Tag>(5000 + i * 3), 2, false));
  }
  diff(state, *before, *builder.root(after));
}

// Builds 50 views with three children each, flattened in one tree and
// concrete in the other
std::pair<
    std::shared_ptr<const RootShadowNode>,
    std::shared_ptr<const RootShadowNode>>
flattenedAndUnflattened50(TreeBuilder& builder) {
  ShadowNodeList flattened;
  ShadowNodeList unflattened;
  for (int i = 0; i < 50; ++i) {
    auto node =
        builder.viewWithChildren(static_cast<Tag>(2000 + i * 4), 3, true);
    unflattened.push_back(node->clone({.props = builder.concreteProps()}));
    flattened.push_back(std::move(node));
  }
  return {builder.root(flattened), builder.root(unflattened)};
}

void flatten50(benchmark::State& state) {
  TreeBuilder builder;
  auto [flattened, unflattened] = flattenedAndUnflattened50(builder);
  diff(state, *unflattened, *flattened);
}

void unflatten50(benchmark::State& state) {
  TreeBuilder builder;
  auto [flattened, unflattened] = flattenedAndUnflattened50(builder);
  diff(state, *flattened, *unflattened);
}

// Updates the props of the leaf of a chain of 12 views
void updateLeafAtDepth12(benchmark::State& state) {
  TreeBuilder builder;
  auto updatedProps = std::make_shared<ViewProps>(*builder.concreteProps());
  updatedProps->opacity = 0.5;
  std::shared_ptr<const ShadowNode> before = builder.view(3012);
  std::shared_ptr<const ShadowNode> after =
      before->clone({.props = updatedProps});
  for (Tag tag = 3011; tag >= 3000; --tag) {
    auto parent = builder.view(tag);
    before = parent->clone(
        {.children = std::make_shared<ShadowNodeList>(ShadowNodeList{before})});
    after = parent->clone(
        {.children = std::make_shared<ShadowNodeList>(ShadowNodeList{after})});
  }
  diff(state, *builder.root({before}), *builder.root({after}));
}

// Mounts and unmounts a tree of 341 views, four children per view
void mount341(benchmark::State& state) {
  TreeBuilder builder;
  Tag nextTag = 10000;
  auto tree = builder.tree(nextTag, 5, 4);
  diff(state, *builder.root({}), *builder.root({tree}));
}

void unmount341(benchmark::State& state) {
  TreeBuilder builder;
  Tag nextTag = 10000;
  auto tree = builder.tree(nextTag, 5, 4);
  diff(state, *builder.root({tree}), *builder.root({}));
}

} // namespace

BENCHMARK(reverse200)
    ->ArgNames({"directSubtreeMutations", "viewCulling"})
    ->ArgsProduct({{0, 1}, {0, 1}});
BENCHMARK(shuffle200)
    ->ArgNames({"directSubtreeMutations", "viewCulling"})
    ->ArgsProduct({{0, 1}, {0, 1}});
BENCHMARK(moveFiveOf200)
    ->ArgNames({"directSubtreeMutations", "viewCulling"})
    ->ArgsProduct({{0, 1}, {0, 1}});
BENCHMARK(removeInsertAndReorder200)
    ->ArgNames({"directSubtreeMutations", "viewCulling"})
    ->ArgsProduct({{0, 1}, {0, 1}});
BENCHMARK(flatten50)
    ->ArgNames({"directSubtreeMutations", "viewCulling"})
    ->ArgsProduct({{0, 1}, {0, 1}});
BENCHMARK(unflatten50)
    ->ArgNames({"directSubtreeMutations", "viewCulling"})
    ->ArgsProduct({{0, 1}, {0, 1}});
BENCHMARK(updateLeafAtDepth12)
    ->ArgNames({"directSubtreeMutations", "viewCulling"})
    ->ArgsProduct({{0, 1}, {0, 1}});
BENCHMARK(mount341)
    ->ArgNames({"directSubtreeMutations", "viewCulling"})
    ->ArgsProduct({{0, 1}, {0, 1}});
BENCHMARK(unmount341)
    ->ArgNames({"directSubtreeMutations", "viewCulling"})
    ->ArgsProduct({{0, 1}, {0, 1}});

} // namespace facebook::react

BENCHMARK_MAIN();
