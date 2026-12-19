/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <benchmark/benchmark.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/utils/ContextContainer.h>
#include <memory>
#include <vector>

namespace facebook::react {

namespace {

using ShadowNodeList = std::vector<std::shared_ptr<const ShadowNode>>;

class ViewCullingFlags final : public ReactNativeFeatureFlagsDefaults {
 public:
  explicit ViewCullingFlags(bool enableViewCulling)
      : enableViewCulling_(enableViewCulling) {}

  bool enableViewCulling() override {
    return enableViewCulling_;
  }

 private:
  bool enableViewCulling_;
};

class Views {
 public:
  Views()
      : descriptor_(
            ComponentDescriptorParameters{
                .eventDispatcher = EventDispatcher::Weak{},
                .contextContainer =
                    std::make_shared<const ContextContainer>()}) {}

  std::shared_ptr<ShadowNode> create(Tag tag) {
    auto family = descriptor_.createFamily(
        {.tag = tag, .surfaceId = 1, .instanceHandle = nullptr});
    return descriptor_.createShadowNode(
        ShadowNodeFragment{.props = ViewShadowNode::defaultSharedProps()},
        family);
  }

  std::shared_ptr<const ShadowNodeList> createList(int count) {
    auto list = std::make_shared<ShadowNodeList>();
    list->reserve(count);
    for (int i = 0; i < count; ++i) {
      list->push_back(create(static_cast<Tag>(100 + i)));
    }
    return list;
  }

 private:
  ViewComponentDescriptor descriptor_;
};

void overrideViewCulling(const benchmark::State& state) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(
      std::make_unique<ViewCullingFlags>(state.range(1) != 0));
}

// Appends children one by one, as a parent is built during a React commit
void appendChildren(benchmark::State& state) {
  Views views;
  auto parent = views.create(1);
  auto children = views.createList(static_cast<int>(state.range(0)));
  overrideViewCulling(state);
  for (auto _ : state) {
    auto clone = parent->clone({});
    for (const auto& child : *children) {
      clone->appendChild(child);
    }
    benchmark::DoNotOptimize(clone);
  }
  ReactNativeFeatureFlags::dangerouslyReset();
}

// Clones a parent with all of its children at once
void cloneWithChildren(benchmark::State& state) {
  Views views;
  auto parent = views.create(1);
  auto children = views.createList(static_cast<int>(state.range(0)));
  overrideViewCulling(state);
  for (auto _ : state) {
    auto clone = parent->clone({.children = children});
    benchmark::DoNotOptimize(clone);
  }
  ReactNativeFeatureFlags::dangerouslyReset();
}

} // namespace

BENCHMARK(appendChildren)
    ->ArgNames({"children", "viewCulling"})
    ->ArgsProduct({{100, 500}, {0, 1}});
BENCHMARK(cloneWithChildren)
    ->ArgNames({"children", "viewCulling"})
    ->ArgsProduct({{100, 500}, {0, 1}});

} // namespace facebook::react

BENCHMARK_MAIN();
