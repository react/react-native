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
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <react/renderer/mounting/ShadowTree.h>
#include <react/renderer/uimanager/UIManager.h>
#include <react/renderer/uimanager/UIManagerDelegate.h>
#include <react/utils/ContextContainer.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <unordered_set>
#include <vector>

#ifdef __APPLE__
#include <libproc.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#endif

namespace facebook::react {
namespace {

#ifdef __APPLE__
rusage_info_v6 readUsage() {
  rusage_info_v6 usage{};
  if (proc_pid_rusage(
          getpid(), RUSAGE_INFO_V6, reinterpret_cast<rusage_info_t*>(&usage)) !=
      0) {
    std::abort();
  }
  return usage;
}
#endif

class SkipUnchangedYogaChildrenOnCloneFlags final
    : public ReactNativeFeatureFlagsDefaults {
 public:
  explicit SkipUnchangedYogaChildrenOnCloneFlags(bool enabled)
      : enabled_(enabled) {}

  bool skipUnchangedYogaChildrenOnClone() override {
    return enabled_;
  }

 private:
  bool enabled_;
};

class NoopChoreographer final : public AnimationChoreographer {
 public:
  void resume() override {}
  void pause() override {}
};

class NoopUIManagerDelegate final : public UIManagerDelegate {
 public:
  void uiManagerShouldSynchronouslyUpdateViewOnUIThread(
      Tag /*tag*/,
      const folly::dynamic& /*props*/) override {}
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

struct LargeContainerFixture {
  std::shared_ptr<ContextContainer> contextContainer;
  ComponentBuilder builder;
  std::shared_ptr<RootShadowNode> root;
  std::shared_ptr<ViewShadowNode> container;
  std::shared_ptr<ViewShadowNode> target;

  explicit LargeContainerFixture(size_t childCount)
      : contextContainer(std::make_shared<ContextContainer>()),
        builder(simpleComponentBuilder(contextContainer)) {
    auto rootProps = std::make_shared<RootProps>();
    rootProps->layoutConstraints = LayoutConstraints{
        .minimumSize = {.width = 0, .height = 0},
        .maximumSize = {.width = 400, .height = 100000}};

    auto containerProps = std::make_shared<ViewProps>();
    containerProps->yogaStyle.setDimension(
        yoga::Dimension::Width, yoga::StyleSizeLength::points(400));

    auto rowProps = std::make_shared<ViewProps>();
    rowProps->yogaStyle.setDimension(
        yoga::Dimension::Width, yoga::StyleSizeLength::points(400));
    rowProps->yogaStyle.setDimension(
        yoga::Dimension::Height, yoga::StyleSizeLength::points(40));

    std::vector<ElementFragment> rows;
    rows.reserve(childCount);
    for (size_t i = 0; i < childCount; ++i) {
      auto row = Element<ViewShadowNode>()
                     .surfaceId(1)
                     .tag(static_cast<Tag>(100 + i))
                     .props(rowProps);
      if (i + 1 == childCount) {
        row.reference(target);
      }
      rows.push_back(std::move(row));
    }

    builder.build(
        Element<RootShadowNode>()
            .surfaceId(1)
            .tag(1)
            .props(rootProps)
            .reference(root)
            .children({Element<ViewShadowNode>()
                           .surfaceId(1)
                           .tag(2)
                           .props(containerProps)
                           .reference(container)
                           .children(std::move(rows))}));

    root->layoutIfNeeded();
    root->sealRecursive();
  }
};

template <typename Fn>
void measure(const char* label, int warmupIters, int iters, Fn&& fn) {
#ifdef __APPLE__
  ASSERT_EQ(pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0), 0);
#endif
  for (int i = 0; i < warmupIters; ++i) {
    fn(i);
  }
  const auto wallStart = std::chrono::steady_clock::now();
#ifdef __APPLE__
  const auto cpuStart = clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID);
  const auto start = readUsage();
#endif
  uint64_t sink = 0;
  for (int i = 0; i < iters; ++i) {
    sink += fn(i);
  }
#ifdef __APPLE__
  const auto end = readUsage();
  const auto cpuNs = clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID) - cpuStart;
#endif
  const auto wallMs = std::chrono::duration<double, std::milli>(
                          std::chrono::steady_clock::now() - wallStart)
                          .count();
#ifdef __APPLE__
  std::printf(
      "%s %.2f instr/iter %.3f cpu_ms/batch %.3f wall_ms/batch (sink=%llu)\n",
      label,
      (end.ri_instructions - start.ri_instructions) /
          static_cast<double>(iters),
      cpuNs / 1e6,
      wallMs,
      static_cast<unsigned long long>(sink));
#else
  std::printf(
      "%s %.3f wall_ms/batch (sink=%llu)\n",
      label,
      wallMs,
      static_cast<unsigned long long>(sink));
#endif
}

void runNonLayoutClone(
    size_t childCount,
    int warmup,
    int iters,
    const char* name) {
  LargeContainerFixture f(childCount);
  std::unordered_set<std::shared_ptr<const ShadowNodeFamily>> families{
      f.target->getFamilyShared()};

  auto propsA = std::make_shared<ViewProps>(f.target->getConcreteProps());
  propsA->opacity = 0.5f;
  auto propsB = std::make_shared<ViewProps>(f.target->getConcreteProps());
  propsB->opacity = 0.75f;

  measure(name, warmup, iters, [&](int iter) -> uint64_t {
    const auto& nextProps = (iter & 1) ? propsA : propsB;
    auto cloned =
        std::static_pointer_cast<RootShadowNode>(f.root->cloneMultiple(
            families,
            [&](const ShadowNode& node, const ShadowNodeFragment& frag) {
              if (node.getTag() == f.target->getTag()) {
                return node.clone(
                    {.props = nextProps, .children = frag.children});
              }
              return node.clone(
                  {.props = ShadowNodeFragment::propsPlaceholder(),
                   .children = frag.children});
            }));
    if (cloned->layoutIfNeeded()) {
      std::abort();
    }
    return cloned->getChildren()[0]->getChildren().size();
  });
}

void runLayoutCloneAndLayout(
    size_t childCount,
    int warmup,
    int iters,
    const char* name) {
  LargeContainerFixture f(childCount);
  std::unordered_set<std::shared_ptr<const ShadowNodeFamily>> families{
      f.target->getFamilyShared()};

  auto propsA = std::make_shared<ViewProps>(f.target->getConcreteProps());
  propsA->yogaStyle.setDimension(
      yoga::Dimension::Height, yoga::StyleSizeLength::points(48));
  auto propsB = std::make_shared<ViewProps>(f.target->getConcreteProps());
  propsB->yogaStyle.setDimension(
      yoga::Dimension::Height, yoga::StyleSizeLength::points(52));

  measure(name, warmup, iters, [&](int iter) -> uint64_t {
    const auto& nextProps = (iter & 1) ? propsA : propsB;
    auto cloned =
        std::static_pointer_cast<RootShadowNode>(f.root->cloneMultiple(
            families,
            [&](const ShadowNode& node, const ShadowNodeFragment& frag) {
              if (node.getTag() == f.target->getTag()) {
                return node.clone(
                    {.props = nextProps, .children = frag.children});
              }
              return node.clone(
                  {.props = ShadowNodeFragment::propsPlaceholder(),
                   .children = frag.children});
            }));
    if (!cloned->layoutIfNeeded()) {
      std::abort();
    }
    const auto& lastChild = static_cast<const LayoutableShadowNode&>(
        *cloned->getChildren()[0]->getChildren().back());
    return static_cast<uint64_t>(
        lastChild.getLayoutMetrics().frame.size.height);
  });
}

class YogaCloneBenchmark : public ::testing::TestWithParam<bool> {
 protected:
  void SetUp() override {
    ReactNativeFeatureFlags::dangerouslyReset();
    ReactNativeFeatureFlags::override(
        std::make_unique<SkipUnchangedYogaChildrenOnCloneFlags>(GetParam()));
  }

  void TearDown() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }
};

} // namespace

INSTANTIATE_TEST_SUITE_P(
    SkipUnchangedYogaChildrenOnClone,
    YogaCloneBenchmark,
    ::testing::Bool(),
    [](const ::testing::TestParamInfo<bool>& info) {
      return info.param ? "FlagOn" : "FlagOff";
    });

// Run manually in a Release build, with the flag off (FlagOff) or on (FlagOn),
// passing these arguments to `react_renderer_animationbackend_tests`:
//   --gtest_also_run_disabled_tests
//   --gtest_filter='*YogaCloneBenchmark.*/FlagOn'
TEST_P(YogaCloneBenchmark, DISABLED_nonLayoutAndAnimationCommits) {
  runNonLayoutClone(1000, 10, 100, "nonlayout_clone_layout_1000");
  runNonLayoutClone(10000, 2, 20, "nonlayout_clone_layout_10000");
  runLayoutCloneAndLayout(1000, 10, 100, "layout_clone_and_layout_1000");

  // Full AnimationBackend layout commit (alternating height 48 <-> 52 pt on
  // child 999 of 1,000). Includes cloneMultiple, ShadowTree::commit, and
  // layoutTree; excludes MountingCoordinator::pullTransaction (Differentiator).
  {
    LargeContainerFixture f(1000);
    NoopUIManagerDelegate uiDelegate;
    auto uiManager = std::make_shared<UIManager>(
        [](std::function<void(jsi::Runtime&)>&& /*cb*/) {}, f.contextContainer);
    uiManager->setDelegate(&uiDelegate);

    auto shadowTree = std::make_unique<ShadowTree>(
        1,
        LayoutConstraints{
            .minimumSize = {.width = 0, .height = 0},
            .maximumSize = {.width = 400, .height = 100000}},
        LayoutContext{},
        *uiManager,
        *f.contextContainer);

    shadowTree->commit(
        [&](const RootShadowNode& /*oldRoot*/) {
          return std::static_pointer_cast<RootShadowNode>(
              static_cast<const ShadowNode&>(*f.root).clone({}));
        },
        {.enableStateReconciliation = false,
         .mountSynchronously = true,
         .source = ShadowTreeCommitSource::React});

    uiManager->getShadowTreeRegistry().add(std::move(shadowTree));
    auto backend = std::make_shared<AnimationBackend>(
        std::make_shared<NoopChoreographer>(), uiManager);

    const Tag targetTag = f.target->getTag();
    const auto targetFamily = f.target->getFamilyShared();

    measure(
        "anim_backend_layout_commit_1000", 10, 60, [&](int iter) -> uint64_t {
          const float h = (iter & 1) ? 48.0f : 52.0f;
          backend->pushAnimationMutations([&](AnimationTimestamp /*ts*/) {
            AnimatedPropsBuilder pb;
            pb.setHeight(yoga::StyleSizeLength::points(h));
            AnimationMutations mutations;
            mutations.batch.push_back(
                AnimationMutation{
                    .tag = targetTag,
                    .family = targetFamily,
                    .props = pb.get(),
                    .hasLayoutUpdates = true});
            return mutations;
          });
          return static_cast<uint64_t>(h);
        });

    backend.reset();
    uiManager->getShadowTreeRegistry().remove(1);
    uiManager->setDelegate(nullptr);
  }

  // React commit that leaves the container's children unchanged while
  // AnimationBackendCommitHook overlays an active opacity animation via
  // cloneMultiple. Excludes reconciliation, appendChild, and Differentiator.
  {
    LargeContainerFixture f(1000);
    NoopUIManagerDelegate uiDelegate;
    auto uiManager = std::make_shared<UIManager>(
        [](std::function<void(jsi::Runtime&)>&& /*cb*/) {}, f.contextContainer);
    uiManager->setDelegate(&uiDelegate);

    auto shadowTree = std::make_unique<ShadowTree>(
        1,
        LayoutConstraints{
            .minimumSize = {.width = 0, .height = 0},
            .maximumSize = {.width = 400, .height = 100000}},
        LayoutContext{},
        *uiManager,
        *f.contextContainer);

    shadowTree->commit(
        [&](const RootShadowNode& /*oldRoot*/) {
          return std::static_pointer_cast<RootShadowNode>(
              static_cast<const ShadowNode&>(*f.root).clone({}));
        },
        {.enableStateReconciliation = false,
         .mountSynchronously = true,
         .source = ShadowTreeCommitSource::React});

    uiManager->getShadowTreeRegistry().add(std::move(shadowTree));
    auto backend = std::make_shared<AnimationBackend>(
        std::make_shared<NoopChoreographer>(), uiManager);

    const Tag targetTag = f.target->getTag();
    const auto targetFamily = f.target->getFamilyShared();

    backend->pushAnimationMutations([&](AnimationTimestamp /*ts*/) {
      AnimatedPropsBuilder pb;
      pb.setOpacity(0.5f);
      AnimationMutations mutations;
      mutations.batch.push_back(
          AnimationMutation{
              .tag = targetTag,
              .family = targetFamily,
              .props = pb.get(),
              .hasLayoutUpdates = false});
      return mutations;
    });

    measure("anim_backend_commit_hook_1000", 10, 60, [&](int iter) -> uint64_t {
      uint64_t result = 0;
      uiManager->getShadowTreeRegistry().visit(1, [&](const ShadowTree& tree) {
        tree.commit(
            [&](const RootShadowNode& oldRoot) {
              return std::static_pointer_cast<RootShadowNode>(
                  static_cast<const ShadowNode&>(oldRoot).clone({}));
            },
            {.enableStateReconciliation = false,
             .mountSynchronously = true,
             .source = ShadowTreeCommitSource::React});
        result = static_cast<uint64_t>(iter + 1);
      });
      return result;
    });

    backend.reset();
    uiManager->getShadowTreeRegistry().remove(1);
    uiManager->setDelegate(nullptr);
  }
}

} // namespace facebook::react
