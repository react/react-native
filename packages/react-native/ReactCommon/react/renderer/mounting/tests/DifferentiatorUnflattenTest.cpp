/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <memory>

#include <gtest/gtest.h>

#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/components/root/RootComponentDescriptor.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <react/renderer/mounting/Differentiator.h>
#include <react/renderer/mounting/stubs/stubs.h>

namespace facebook::react {
// Exercises the unflatten-unflatten branch in
// calculateShadowViewMutationsFlattener (Differentiator.cpp), where multiple
// levels of nested views simultaneously transition from flattened to concrete.
//
// The bug requires 3+ levels of nesting to manifest: at the second recursive
// unflatten-unflatten call, parentTag (set to the intermediate node's tag) and
// parentTagForUpdate (which should remain the original parent's tag) diverge.
//
// Tree:
//   Root (tag 1)
//     A (tag 2) -- transitions from flattened to concrete
//       B (tag 3) -- transitions from flattened to concrete
//         C (tag 4) -- transitions from flattened to concrete
//           D (tag 5) -- always concrete (leaf)
class DifferentiatorUnflattenTest : public ::testing::Test {
 protected:
  std::unique_ptr<ComponentBuilder> builder_;
  std::shared_ptr<RootShadowNode> rootShadowNode_;
  std::shared_ptr<ViewShadowNode> nodeA_;
  std::shared_ptr<ViewShadowNode> nodeB_;
  std::shared_ptr<ViewShadowNode> nodeC_;
  std::shared_ptr<ViewShadowNode> nodeD_;

  std::shared_ptr<RootShadowNode> currentRootShadowNode_;
  StubViewTree currentStubViewTree_;

  void SetUp() override {
    // clang-format off
    auto element =
        Element<RootShadowNode>()
          .reference(rootShadowNode_)
          .tag(1)
          .children({
            Element<ViewShadowNode>()
              .tag(2)
              .reference(nodeA_)
              .children({
                Element<ViewShadowNode>()
                  .tag(3)
                  .reference(nodeB_)
                  .children({
                    Element<ViewShadowNode>()
                      .tag(4)
                      .reference(nodeC_)
                      .children({
                        Element<ViewShadowNode>()
                          .tag(5)
                          .reference(nodeD_)
                      })
                  })
              })
          });
    // clang-format on

    builder_ = std::make_unique<ComponentBuilder>(simpleComponentBuilder());
    builder_->build(element);

    currentRootShadowNode_ = rootShadowNode_;
    currentRootShadowNode_->layoutIfNeeded();
    currentStubViewTree_ =
        buildStubViewTreeWithoutUsingDifferentiator(*currentRootShadowNode_);
  }

  void mutateViewShadowNodeProps_(
      const std::shared_ptr<ViewShadowNode>& node,
      std::function<void(ViewProps& props)> callback) {
    rootShadowNode_ =
        std::static_pointer_cast<RootShadowNode>(rootShadowNode_->cloneTree(
            node->getFamily(), [&](const ShadowNode& oldShadowNode) {
              auto viewProps = std::make_shared<ViewProps>();
              callback(*viewProps);
              return oldShadowNode.clone(
                  ShadowNodeFragment{.props = viewProps});
            }));
  }

  void testViewTree_(
      const std::function<void(const StubViewTree& viewTree)>& callback) {
    rootShadowNode_->layoutIfNeeded();

    callback(buildStubViewTreeUsingDifferentiator(*rootShadowNode_));
    callback(buildStubViewTreeWithoutUsingDifferentiator(*rootShadowNode_));

    auto mutations =
        calculateShadowViewMutations(*currentRootShadowNode_, *rootShadowNode_);
    currentRootShadowNode_ = rootShadowNode_;
    currentStubViewTree_.mutate(mutations);
    callback(currentStubViewTree_);
  }

  void applyUnflattenSetup_() {
    mutateViewShadowNodeProps_(
        nodeD_, [](ViewProps& props) { props.backgroundColor = blackColor(); });

    testViewTree_([](const StubViewTree& viewTree) {
      EXPECT_EQ(viewTree.size(), 2);
      EXPECT_EQ(viewTree.getRootStubView().children.size(), 1);
      EXPECT_EQ(viewTree.getRootStubView().children.at(0)->tag, 5);
    });

    mutateViewShadowNodeProps_(
        nodeA_, [](ViewProps& props) { props.nativeId = "a"; });
    mutateViewShadowNodeProps_(
        nodeB_, [](ViewProps& props) { props.nativeId = "b"; });
    mutateViewShadowNodeProps_(
        nodeC_, [](ViewProps& props) { props.nativeId = "c"; });
    mutateViewShadowNodeProps_(
        nodeD_, [](ViewProps& props) { props.backgroundColor = whiteColor(); });
  }
};

// The UPDATE mutation for D correctly references Root's tag (1) as parentTag,
// and StubViewTree::mutate() succeeds without assertion failure.
TEST_F(DifferentiatorUnflattenTest, updateMutationHasCorrectParentTag) {
  applyUnflattenSetup_();

  testViewTree_([](const StubViewTree& viewTree) {
    EXPECT_EQ(viewTree.size(), 5);
    EXPECT_EQ(viewTree.getRootStubView().children.size(), 1);
    EXPECT_EQ(viewTree.getRootStubView().children.at(0)->tag, 2);

    auto& viewA = *viewTree.getRootStubView().children.at(0);
    EXPECT_EQ(viewA.children.size(), 1);
    EXPECT_EQ(viewA.children.at(0)->tag, 3);

    auto& viewB = *viewA.children.at(0);
    EXPECT_EQ(viewB.children.size(), 1);
    EXPECT_EQ(viewB.children.at(0)->tag, 4);

    auto& viewC = *viewB.children.at(0);
    EXPECT_EQ(viewC.children.size(), 1);
    EXPECT_EQ(viewC.children.at(0)->tag, 5);
  });
}

namespace {

class DirectSubtreeMutationFlags final
    : public ReactNativeFeatureFlagsDefaults {
 public:
  explicit DirectSubtreeMutationFlags(bool enabled) : enabled_(enabled) {}

  bool enableDirectSubtreeMutations() override {
    return enabled_;
  }

 private:
  bool enabled_;
};

class DifferentiatorMutationTest : public ::testing::TestWithParam<bool> {
 protected:
  void SetUp() override {
    ReactNativeFeatureFlags::dangerouslyReset();
    ReactNativeFeatureFlags::override(
        std::make_unique<DirectSubtreeMutationFlags>(GetParam()));
  }

  void TearDown() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }
};

} // namespace

// Tag 2 forms a view and a stacking context. Tag 3 forms no view, and tag 7
// forms a view but no stacking context, so the children of both are mounted
// in tag 2.
TEST_P(DifferentiatorMutationTest, mountsAndUnmountsMixedSubtree) {
  auto concrete = std::make_shared<ViewProps>();
  concrete->nativeId = "concrete";
  auto viewWithFlattenedChildren = std::make_shared<ViewProps>();
  viewWithFlattenedChildren->backgroundColor = blackColor();
  std::shared_ptr<RootShadowNode> root;
  auto builder = simpleComponentBuilder();
  builder.build(
      Element<RootShadowNode>().tag(1).reference(root).children({
          Element<ViewShadowNode>().tag(2).props(concrete).children({
              Element<ViewShadowNode>().tag(3).children({
                  Element<ViewShadowNode>().tag(4).props(concrete),
                  Element<ViewShadowNode>().tag(5).props(concrete),
              }),
              Element<ViewShadowNode>()
                  .tag(7)
                  .props(viewWithFlattenedChildren)
                  .children({
                      Element<ViewShadowNode>().tag(8).props(concrete),
                      Element<ViewShadowNode>().tag(9).props(concrete),
                  }),
          }),
          Element<ViewShadowNode>().tag(6).props(concrete),
      }));
  root->layoutIfNeeded();
  auto emptyChildren =
      std::make_shared<const std::vector<std::shared_ptr<const ShadowNode>>>();
  auto empty = static_cast<const ShadowNode&>(*root).clone(
      ShadowNodeFragment{.children = emptyChildren});

  auto mountingTree = buildStubViewTreeWithoutUsingDifferentiator(*empty);
  mountingTree.mutate(calculateShadowViewMutations(*empty, *root));
  EXPECT_EQ(mountingTree, buildStubViewTreeWithoutUsingDifferentiator(*root));
  mountingTree.mutate(calculateShadowViewMutations(*root, *empty));
  EXPECT_EQ(mountingTree, buildStubViewTreeWithoutUsingDifferentiator(*empty));
}

INSTANTIATE_TEST_SUITE_P(
    DirectSubtreeMutations,
    DifferentiatorMutationTest,
    ::testing::Bool(),
    [](const ::testing::TestParamInfo<bool>& info) {
      return info.param ? "Enabled" : "Disabled";
    });

} // namespace facebook::react
