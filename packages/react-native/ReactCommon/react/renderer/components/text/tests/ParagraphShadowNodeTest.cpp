/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include <react/renderer/core/PropsParserContext.h>
#include <react/renderer/element/ComponentBuilder.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <react/renderer/mounting/ShadowTree.h>
#include <react/renderer/mounting/ShadowTreeDelegate.h>

namespace facebook::react {

// Measuring text on Android goes through JNI, and only the other platforms
// keep the size the text was laid out in (`layoutSize`) in `ParagraphState`.
#ifndef ANDROID

namespace {

class StubShadowTreeDelegate : public ShadowTreeDelegate {
 public:
  RootShadowNode::Unshared shadowTreeWillCommit(
      const ShadowTree& /*shadowTree*/,
      const RootShadowNode::Shared& /*oldRootShadowNode*/,
      const RootShadowNode::Unshared& newRootShadowNode,
      const ShadowTree::CommitOptions& /*commitOptions*/) const override {
    return newRootShadowNode;
  }

  void shadowTreeDidFinishTransaction(
      std::shared_ptr<const MountingCoordinator> /*mountingCoordinator*/,
      bool /*mountSynchronously*/) const override {}

  void shadowTreeDidFinishReactCommit(
      const ShadowTree& /*shadowTree*/) const override {}
};

const ShadowNode* findDescendant(
    const ShadowNode& shadowNode,
    const ShadowNodeFamily& family) {
  if (&shadowNode.getFamily() == &family) {
    return &shadowNode;
  }
  for (const auto& child : shadowNode.getChildren()) {
    if (const auto* descendant = findDescendant(*child, family)) {
      return descendant;
    }
  }
  return nullptr;
}

std::shared_ptr<const RawTextProps> rawTextProps(const char* text) {
  auto props = std::make_shared<RawTextProps>();
  props->text = text;
  return props;
}

std::shared_ptr<const ViewProps> viewPropsWithWidth(Float width) {
  auto props = std::make_shared<ViewProps>();
  props->yogaStyle.setDimension(
      yoga::Dimension::Width, yoga::StyleSizeLength::points(width));
  return props;
}

LayoutConstraints layoutConstraintsWithWidth(Float width) {
  return LayoutConstraints{
      .minimumSize = {.width = width, .height = 500},
      .maximumSize = {.width = width, .height = 500}};
}

std::shared_ptr<const RootProps> rootPropsWithWidth(Float width) {
  auto props = std::make_shared<RootProps>();
  props->layoutConstraints = layoutConstraintsWithWidth(width);
  return props;
}

} // namespace

TEST(
    ParagraphShadowNodeTest,
    cloneWithAnotherRevisionsStateDirtiesMeasurement) {
  auto builder = simpleComponentBuilder();
  ContextContainer contextContainer{};
  PropsParserContext parserContext{-1, contextContainer};

  auto rootShadowNode = std::shared_ptr<RootShadowNode>{};
  auto paragraphShadowNode = std::shared_ptr<ParagraphShadowNode>{};

  // clang-format off
  auto element =
      Element<RootShadowNode>()
        .reference(rootShadowNode)
        .tag(1)
        .props(rootPropsWithWidth(100))
        .children({
          Element<ParagraphShadowNode>()
            .reference(paragraphShadowNode)
            .tag(2)
            .children({
              Element<RawTextShadowNode>()
                .tag(3)
                .props(rawTextProps("Hello"))
            })
        });
  // clang-format on

  builder.build(element);
  EXPECT_TRUE(rootShadowNode->layoutIfNeeded());
  ASSERT_TRUE(paragraphShadowNode->getIsLayoutClean());
  EXPECT_EQ(paragraphShadowNode->getStateData().layoutSize.width, 100);

  // Another revision of the paragraph, laid out at another width, gets a state
  // made for that width.
  auto widerRootShadowNode = rootShadowNode->clone(
      parserContext, layoutConstraintsWithWidth(200), LayoutContext{});
  EXPECT_TRUE(widerRootShadowNode->layoutIfNeeded());
  const auto& widerParagraphShadowNode =
      static_cast<const ParagraphShadowNode&>(
          *widerRootShadowNode->getChildren().at(0));
  EXPECT_EQ(widerParagraphShadowNode.getStateData().layoutSize.width, 200);

  // A clone that keeps the state it was laid out with keeps its measurement.
  auto cloneWithOwnState =
      paragraphShadowNode->clone({.state = paragraphShadowNode->getState()});
  EXPECT_TRUE(
      static_cast<const ParagraphShadowNode&>(*cloneWithOwnState)
          .getIsLayoutClean());

  // A clone that takes the state of the wider revision, as state
  // reconciliation does, has to be laid out again to bring the state in step
  // with its frame.
  auto cloneWithWiderState = paragraphShadowNode->clone(
      {.state = widerParagraphShadowNode.getState()});
  EXPECT_FALSE(
      static_cast<const ParagraphShadowNode&>(*cloneWithWiderState)
          .getIsLayoutClean());
}

// A container holds a wrapper, and the wrapper holds a paragraph. React lays
// the container out 100 wide.
//
// Then a commit that does not come from React (from the UI thread, as layout
// constraint changes, state updates and animations of layout props commit)
// makes the container 200 wide. Layout clones the wrapper and the paragraph to
// lay them out at 200, and the paragraph's newest state is made for 200. React
// still holds its own revisions, laid out at 100.
//
// When React commits the container 100 wide again, it carries those revisions.
// State reconciliation gives the paragraph its newest state, made for 200. The
// wrapper still has its layout for 100, so Yoga only lays out the wrapper's
// children if the paragraph is dirty. Otherwise the paragraph keeps a state
// made for 200 in a frame 100 wide.
TEST(
    ParagraphShadowNodeTest,
    stateReconciliationLaysOutParagraphWithStateMadeForAnotherSize) {
  auto builder = simpleComponentBuilder();
  ContextContainer contextContainer{};

  auto containerShadowNode = std::shared_ptr<ViewShadowNode>{};
  auto paragraphShadowNode = std::shared_ptr<ParagraphShadowNode>{};

  // clang-format off
  auto element =
      Element<ViewShadowNode>()
        .reference(containerShadowNode)
        .tag(2)
        .props(viewPropsWithWidth(100))
        .children({
          Element<ViewShadowNode>()
            .tag(3)
            .children({
              Element<ParagraphShadowNode>()
                .reference(paragraphShadowNode)
                .tag(4)
                .children({
                  Element<RawTextShadowNode>()
                    .tag(5)
                    .props(rawTextProps("Hello"))
                })
            })
        });
  // clang-format on

  builder.build(element);

  auto shadowTreeDelegate = StubShadowTreeDelegate{};
  ShadowTree shadowTree{
      SurfaceId{1},
      layoutConstraintsWithWidth(500),
      LayoutContext{},
      shadowTreeDelegate,
      contextContainer};

  // As `UIManager::completeSurface` does.
  auto commitFromReact =
      [&](const std::shared_ptr<const ShadowNode>& reactContainerShadowNode) {
        shadowTree.commit(
            [&](const RootShadowNode& oldRootShadowNode) {
              return std::make_shared<RootShadowNode>(
                  oldRootShadowNode,
                  ShadowNodeFragment{
                      .props = ShadowNodeFragment::propsPlaceholder(),
                      .children = std::make_shared<
                          const std::vector<std::shared_ptr<const ShadowNode>>>(
                          std::vector<std::shared_ptr<const ShadowNode>>{
                              reactContainerShadowNode}),
                  });
            },
            {.enableStateReconciliation = true,
             .mountSynchronously = false,
             .source = ShadowTree::CommitSource::React});
      };

  auto expectParagraphLaidOutAt = [&](const char* commit, Float width) {
    SCOPED_TRACE(commit);
    const auto& paragraph =
        static_cast<const ParagraphShadowNode&>(*findDescendant(
            *shadowTree.getCurrentRevision().rootShadowNode,
            paragraphShadowNode->getFamily()));
    const auto& frameSize = paragraph.getLayoutMetrics().getContentFrame().size;
    const auto& layoutSize = paragraph.getStateData().layoutSize;
    EXPECT_EQ(frameSize.width, width);
    EXPECT_EQ(layoutSize.width, frameSize.width);
    EXPECT_EQ(layoutSize.height, frameSize.height);
  };

  commitFromReact(containerShadowNode);
  expectParagraphLaidOutAt("React commit at 100", 100);

  shadowTree.commit(
      [&](const RootShadowNode& oldRootShadowNode) {
        return std::static_pointer_cast<RootShadowNode>(
            oldRootShadowNode.cloneTree(
                containerShadowNode->getFamily(),
                [&](const ShadowNode& oldShadowNode) {
                  return oldShadowNode.clone(
                      {.props = viewPropsWithWidth(200)});
                }));
      },
      {});
  expectParagraphLaidOutAt("Commit at 200 not from React", 200);

  commitFromReact(
      containerShadowNode->clone({.props = viewPropsWithWidth(100)}));
  expectParagraphLaidOutAt("React commit back at 100", 100);
}

#endif

} // namespace facebook::react
