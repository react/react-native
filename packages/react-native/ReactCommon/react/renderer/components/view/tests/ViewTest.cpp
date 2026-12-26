/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <algorithm>
#include <functional>
#include <memory>

#include <gtest/gtest.h>

#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>

#include <react/renderer/componentregistry/ComponentDescriptorProviderRegistry.h>
#include <react/renderer/components/modal/ModalHostViewComponentDescriptor.h>
#include <react/renderer/components/root/RootComponentDescriptor.h>
#include <react/renderer/components/scrollview/ScrollViewComponentDescriptor.h>
#include <react/renderer/components/view/ConcreteViewShadowNode.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/core/PropsParserContext.h>
#include <react/renderer/element/ComponentBuilder.h>

#include <react/renderer/components/view/YogaLayoutableShadowNode.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <react/renderer/graphics/Filter.h>
#include <yoga/node/Node.h>
#include <yoga/numeric/FloatOptional.h>

namespace facebook::react {

TEST(ViewTest, constexprBaseTraits) {
  constexpr auto viewTraits = ViewShadowNode::BaseTraits();
  constexpr auto rootTraits = RootShadowNode::BaseTraits();
  constexpr auto modalTraits = ModalHostViewShadowNode::BaseTraits();

  static_assert(viewTraits.check(ShadowNodeTraits::Trait::ViewKind));
  static_assert(rootTraits.check(ShadowNodeTraits::Trait::RootNodeKind));
  static_assert(modalTraits.check(ShadowNodeTraits::Trait::RootNodeKind));
  static_assert(
      modalTraits.check(ShadowNodeTraits::Trait::Unstable_uncullableView));

  EXPECT_EQ(
      rootTraits.get(),
      ShadowNodeTraits::Trait(
          viewTraits.get() | ShadowNodeTraits::Trait::RootNodeKind));
  EXPECT_EQ(
      modalTraits.get(),
      ShadowNodeTraits::Trait(
          rootTraits.get() | ShadowNodeTraits::Trait::Unstable_uncullableView));
}

TEST(ViewTest, cloningPreservesOrRecomputesTraits) {
  auto builder = simpleComponentBuilder();

  // clang-format off
  auto element =
      Element<ViewShadowNode>()
        .tag(1)
        .props([] {
          auto viewProps = std::make_shared<ViewProps>();
          viewProps->opacity = 0.5;
          viewProps->collapsableChildren = false;
          return viewProps;
        })
        .children({
          Element<ViewShadowNode>().tag(2)
        });
  // clang-format on

  auto viewShadowNode = builder.build(element);

  auto expectTraits = [](const ShadowNode& node,
                         bool formsView,
                         bool formsStackingContext,
                         bool childrenFormStackingContext) {
    auto traits = node.getTraits();
    EXPECT_EQ(traits.check(ShadowNodeTraits::Trait::FormsView), formsView);
    EXPECT_EQ(
        traits.check(ShadowNodeTraits::Trait::FormsStackingContext),
        formsStackingContext);
    EXPECT_EQ(
        traits.check(ShadowNodeTraits::Trait::ChildrenFormStackingContext),
        childrenFormStackingContext);
  };

  expectTraits(*viewShadowNode, true, true, true);

  // Children-only clone (`fragment.props == nullptr`) preserves traits.
  auto childrenOnlyClone = viewShadowNode->clone(
      {.props = ShadowNodeFragment::propsPlaceholder(),
       .children = ShadowNode::emptySharedShadowNodeSharedList()});
  expectTraits(*childrenOnlyClone, true, true, true);

  // Cloning with new props recomputes traits accurately.
  auto backgroundProps = std::make_shared<ViewProps>();
  backgroundProps->backgroundColor = blackColor();
  auto backgroundClone = childrenOnlyClone->clone({.props = backgroundProps});
  expectTraits(*backgroundClone, true, false, false);

  // Children-only clone preserves the mixed traits.
  auto backgroundChildrenClone = backgroundClone->clone(
      {.props = ShadowNodeFragment::propsPlaceholder(),
       .children = std::make_shared<
           const std::vector<std::shared_ptr<const ShadowNode>>>(
           viewShadowNode->getChildren())});
  expectTraits(*backgroundChildrenClone, true, false, false);

  // Cloning with default props unsets all three traits.
  auto defaultClone =
      backgroundChildrenClone->clone({.props = std::make_shared<ViewProps>()});
  expectTraits(*defaultClone, false, false, false);

  // Empty-fragment clone (`fragment.props == nullptr`) preserves unset traits.
  auto emptyClone = defaultClone->clone({});
  expectTraits(*emptyClone, false, false, false);

  // Cloning with stacking-context and non-collapsable-children props sets them
  // again.
  auto stackingProps = std::make_shared<ViewProps>();
  stackingProps->opacity = 0.5;
  stackingProps->collapsableChildren = false;
  auto stackingClone = emptyClone->clone({.props = stackingProps});
  expectTraits(*stackingClone, true, true, true);
}

class YogaDirtyFlagTest : public ::testing::Test {
 protected:
  ComponentBuilder builder_;
  std::shared_ptr<RootShadowNode> rootShadowNode_;
  std::shared_ptr<ViewShadowNode> innerShadowNode_;
  std::shared_ptr<ScrollViewShadowNode> scrollViewShadowNode_;

  YogaDirtyFlagTest() : builder_(simpleComponentBuilder()) {
    // clang-format off
    auto element =
        Element<RootShadowNode>()
          .reference(rootShadowNode_)
          .tag(1)
          .children({
            Element<ViewShadowNode>()
              .tag(2),
            Element<ViewShadowNode>()
              .tag(3)
              .reference(innerShadowNode_)
              .children({
                Element<ViewShadowNode>()
                  .tag(4)
                  .props([] {
                    /*
                     * Some non-default props.
                     */
                    auto mutableViewProps = std::make_shared<ViewProps>();
                    auto &props = *mutableViewProps;
                    props.nativeId = "native Id";
                    props.opacity = 0.5;
                    props.yogaStyle.setAlignContent(yoga::Align::Baseline);
                    props.yogaStyle.setFlexDirection(yoga::FlexDirection::RowReverse);
                    return mutableViewProps;
                  }),
                Element<ViewShadowNode>()
                  .tag(5),
                Element<ViewShadowNode>()
                  .tag(6),
                Element<ScrollViewShadowNode>()
                  .reference(scrollViewShadowNode_)
                  .tag(7)
                  .children({
                    Element<ViewShadowNode>()
                      .tag(8)
                  })
              })
          });
    // clang-format on

    builder_.build(element);

    /*
     * Yoga nodes are dirty right after creation.
     */
    EXPECT_TRUE(rootShadowNode_->layoutIfNeeded());

    /*
     * Yoga nodes are clean (not dirty) right after layout pass.
     */
    EXPECT_FALSE(rootShadowNode_->layoutIfNeeded());
  }
};

TEST_F(YogaDirtyFlagTest, cloningPropsWithoutChangingThem) {
  ContextContainer contextContainer{};
  PropsParserContext parserContext{-1, contextContainer};

  /*
   * Cloning props without changing them must *not* dirty a Yoga node.
   */
  auto newRootShadowNode = rootShadowNode_->cloneTree(
      innerShadowNode_->getFamily(), [&](const ShadowNode& oldShadowNode) {
        auto& componentDescriptor = oldShadowNode.getComponentDescriptor();
        auto props = componentDescriptor.cloneProps(
            parserContext, oldShadowNode.getProps(), RawProps());
        return oldShadowNode.clone(ShadowNodeFragment{.props = props});
      });

  EXPECT_FALSE(
      static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded());
}

TEST_F(YogaDirtyFlagTest, changingNonLayoutSubPropsMustNotDirtyYogaNode) {
  /*
   * Changing *non-layout* sub-props must *not* dirty a Yoga node.
   */
  auto newRootShadowNode = rootShadowNode_->cloneTree(
      innerShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
        auto viewProps = std::make_shared<ViewProps>();
        auto& props = *viewProps;

        props.nativeId = "some new native Id";
        props.backgroundColor = blackColor();
        props.opacity = props.opacity + 0.042;
        props.zIndex = props.zIndex.value_or(0) + 42;
        props.shouldRasterize = !props.shouldRasterize;
        props.collapsable = !props.collapsable;

        return oldShadowNode.clone(ShadowNodeFragment{.props = viewProps});
      });

  EXPECT_FALSE(
      static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded());
}

TEST_F(YogaDirtyFlagTest, changingLayoutSubPropsMustDirtyYogaNode) {
  /*
   * Changing *layout* sub-props *must* dirty a Yoga node.
   */
  auto newRootShadowNode = rootShadowNode_->cloneTree(
      innerShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
        auto viewProps = std::make_shared<ViewProps>();
        auto& props = *viewProps;

        props.yogaStyle.setAlignContent(yoga::Align::Baseline);
        props.yogaStyle.setDisplay(yoga::Display::None);

        return oldShadowNode.clone(ShadowNodeFragment{.props = viewProps});
      });

  EXPECT_TRUE(
      static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded());
}

TEST_F(YogaDirtyFlagTest, removingAllChildrenMustDirtyYogaNode) {
  /*
   * Removing all children *must* dirty a Yoga node.
   */
  auto newRootShadowNode = rootShadowNode_->cloneTree(
      innerShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
        return oldShadowNode.clone(
            {.props = ShadowNodeFragment::propsPlaceholder(),
             .children = ShadowNode::emptySharedShadowNodeSharedList()});
      });

  EXPECT_TRUE(
      static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded());
}

TEST_F(YogaDirtyFlagTest, removingLastChildMustDirtyYogaNode) {
  /*
   * Removing the last child *must* dirty the Yoga node.
   */
  auto newRootShadowNode = rootShadowNode_->cloneTree(
      innerShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
        auto children = oldShadowNode.getChildren();
        children.pop_back();

        std::reverse(children.begin(), children.end());

        return oldShadowNode.clone(
            {.props = ShadowNodeFragment::propsPlaceholder(),
             .children = std::make_shared<
                 const std::vector<std::shared_ptr<const ShadowNode>>>(
                 children)});
      });

  EXPECT_TRUE(
      static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded());
}

TEST_F(YogaDirtyFlagTest, reversingListOfChildrenMustDirtyYogaNode) {
  /*
   * Reversing a list of children *must* dirty a Yoga node.
   */
  auto newRootShadowNode = rootShadowNode_->cloneTree(
      innerShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
        auto children = oldShadowNode.getChildren();

        std::reverse(children.begin(), children.end());

        return oldShadowNode.clone(
            {.props = ShadowNodeFragment::propsPlaceholder(),
             .children = std::make_shared<
                 const std::vector<std::shared_ptr<const ShadowNode>>>(
                 children)});
      });

  EXPECT_TRUE(
      static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded());
}

class KeepLayoutWhenAppendingFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  explicit KeepLayoutWhenAppendingFlags(bool enabled) : enabled_(enabled) {}

  bool keepLayoutWhenAppendingUnchangedChildren() override {
    return enabled_;
  }

 private:
  bool enabled_;
};

/*
 * React rebuilds the children of a node by cloning it without children and
 * appending the new children one by one.
 */
class YogaAppendChildrenTest : public YogaDirtyFlagTest {
 protected:
  ~YogaAppendChildrenTest() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }

  void setKeepLayoutWhenAppending(bool enabled) {
    ReactNativeFeatureFlags::dangerouslyReset();
    ReactNativeFeatureFlags::override(
        std::make_unique<KeepLayoutWhenAppendingFlags>(enabled));
  }

  /*
   * Rebuilds the children of the inner node the way React does, appending
   * what `makeChildren` returns for its current children, and returns whether
   * the new tree needs a layout pass.
   */
  bool appendChildrenAndLayOut(
      const std::function<std::vector<std::shared_ptr<const ShadowNode>>(
          const std::vector<std::shared_ptr<const ShadowNode>>&)>&
          makeChildren) {
    auto newRootShadowNode = rootShadowNode_->cloneTree(
        innerShadowNode_->getFamily(), [&](const ShadowNode& oldShadowNode) {
          return rebuildWithChildren(
              oldShadowNode, makeChildren(oldShadowNode.getChildren()));
        });
    return static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded();
  }

  /*
   * Clones `shadowNode` without children and appends `children`, as React
   * does. The clone is not appended anywhere yet.
   */
  static std::shared_ptr<ShadowNode> rebuildWithChildren(
      const ShadowNode& shadowNode,
      const std::vector<std::shared_ptr<const ShadowNode>>& children) {
    auto clone = shadowNode.clone(
        {.props = ShadowNodeFragment::propsPlaceholder(),
         .children = ShadowNode::emptySharedShadowNodeSharedList()});
    for (const auto& child : children) {
      clone->appendChild(child);
    }
    return clone;
  }

  static std::shared_ptr<ShadowNode> cloneWithProps(
      const ShadowNode& shadowNode,
      const std::function<void(ViewProps&)>& update) {
    auto props = std::make_shared<ViewProps>(
        static_cast<const ViewProps&>(*shadowNode.getProps()));
    update(*props);
    return shadowNode.clone({.props = props});
  }
};

TEST_F(YogaAppendChildrenTest, appendingTheSameChildrenDirtiesWithFlagOff) {
  setKeepLayoutWhenAppending(false);
  EXPECT_TRUE(
      appendChildrenAndLayOut([](const auto& children) { return children; }));
}

TEST_F(YogaAppendChildrenTest, appendingTheSameChildrenMustNotDirtyYogaNode) {
  setKeepLayoutWhenAppending(true);
  EXPECT_FALSE(
      appendChildrenAndLayOut([](const auto& children) { return children; }));
}

TEST_F(
    YogaAppendChildrenTest,
    appendingChildWithNewNonLayoutPropsMustNotDirtyYogaNode) {
  setKeepLayoutWhenAppending(true);
  EXPECT_FALSE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    newChildren[1] = cloneWithProps(*children[1], [](ViewProps& props) {
      props.opacity = 0.25;
      props.backgroundColor = blackColor();
    });
    return newChildren;
  }));
}

TEST_F(
    YogaAppendChildrenTest,
    appendingChildWithNewLayoutPropsMustDirtyYogaNode) {
  setKeepLayoutWhenAppending(true);
  EXPECT_TRUE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    newChildren[1] = cloneWithProps(*children[1], [](ViewProps& props) {
      props.yogaStyle.setDimension(
          yoga::Dimension::Width, yoga::StyleSizeLength::points(42));
    });
    return newChildren;
  }));
}

/*
 * The layout pass also reads props outside the Yoga style: a child's
 * transform, transform origin and hit slop give the parent's overflow inset,
 * a filter or transform makes the node a containing block for absolute
 * children, and `onLayout` is only sent for nodes that the pass visits. A
 * change to any of them must lay out again.
 */
TEST_F(YogaAppendChildrenTest, appendingChildWithNewTransformMustLayOut) {
  setKeepLayoutWhenAppending(true);
  EXPECT_TRUE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    newChildren[1] = cloneWithProps(*children[1], [](ViewProps& props) {
      props.transform = Transform::Translate(0, 100, 0);
    });
    return newChildren;
  }));
}

TEST_F(YogaAppendChildrenTest, appendingChildWithNewTransformOriginMustLayOut) {
  setKeepLayoutWhenAppending(true);
  EXPECT_TRUE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    newChildren[1] = cloneWithProps(
        *children[1], [](ViewProps& props) { props.transformOrigin.z = 10; });
    return newChildren;
  }));
}

TEST_F(YogaAppendChildrenTest, appendingChildWithNewHitSlopMustLayOut) {
  setKeepLayoutWhenAppending(true);
  EXPECT_TRUE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    newChildren[1] = cloneWithProps(*children[1], [](ViewProps& props) {
      props.hitSlop = EdgeInsets{20, 20, 20, 20};
    });
    return newChildren;
  }));
}

TEST_F(YogaAppendChildrenTest, appendingChildWithNewFilterMustLayOut) {
  setKeepLayoutWhenAppending(true);
  EXPECT_TRUE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    newChildren[1] = cloneWithProps(*children[1], [](ViewProps& props) {
      props.filter = {
          FilterFunction{.type = FilterType::Blur, .parameters = 2.0f}};
    });
    return newChildren;
  }));
}

TEST_F(YogaAppendChildrenTest, appendingChildWithAddedOnLayoutMustLayOut) {
  setKeepLayoutWhenAppending(true);
  EXPECT_TRUE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    newChildren[1] = cloneWithProps(
        *children[1], [](ViewProps& props) { props.onLayout = true; });
    return newChildren;
  }));
}

TEST_F(
    YogaAppendChildrenTest,
    appendingChildWithNewBorderColorInSwappedRtlTreeMustLayOut) {
  setKeepLayoutWhenAppending(true);
  // In RTL with left and right swapped, the layout pass swaps the left and
  // right props of every node it visits, so a skipped pass leaves new border
  // colors on the wrong side.
  ContextContainer contextContainer{};
  PropsParserContext parserContext{-1, contextContainer};
  auto layoutConstraints =
      rootShadowNode_->getConcreteProps().layoutConstraints;
  layoutConstraints.layoutDirection = LayoutDirection::RightToLeft;
  auto layoutContext = rootShadowNode_->getConcreteProps().layoutContext;
  layoutContext.swapLeftAndRightInRTL = true;
  rootShadowNode_ =
      rootShadowNode_->clone(parserContext, layoutConstraints, layoutContext);
  EXPECT_TRUE(rootShadowNode_->layoutIfNeeded());
  EXPECT_FALSE(rootShadowNode_->layoutIfNeeded());

  EXPECT_TRUE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    newChildren[1] = cloneWithProps(*children[1], [](ViewProps& props) {
      props.borderColors.left = blackColor();
    });
    return newChildren;
  }));
}

TEST_F(
    YogaAppendChildrenTest,
    passingChildrenWithNewTransformIntoCloneMustLayOut) {
  setKeepLayoutWhenAppending(true);
  auto newRootShadowNode = rootShadowNode_->cloneTree(
      innerShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
        auto newChildren = oldShadowNode.getChildren();
        newChildren[1] = cloneWithProps(*newChildren[1], [](ViewProps& props) {
          props.transform = Transform::Translate(0, 100, 0);
        });
        return oldShadowNode.clone(
            {.props = ShadowNodeFragment::propsPlaceholder(),
             .children = std::make_shared<
                 const std::vector<std::shared_ptr<const ShadowNode>>>(
                 newChildren)});
      });
  EXPECT_TRUE(
      static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded());
}

TEST_F(YogaAppendChildrenTest, appendingFewerChildrenMustDirtyYogaNode) {
  setKeepLayoutWhenAppending(true);
  EXPECT_TRUE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    newChildren.pop_back();
    return newChildren;
  }));
}

TEST_F(YogaAppendChildrenTest, appendingNoChildrenMustDirtyYogaNode) {
  setKeepLayoutWhenAppending(true);
  EXPECT_TRUE(appendChildrenAndLayOut([](const auto& /*children*/) {
    return std::vector<std::shared_ptr<const ShadowNode>>{};
  }));
}

TEST_F(YogaAppendChildrenTest, appendingMoreChildrenMustDirtyYogaNode) {
  setKeepLayoutWhenAppending(true);
  EXPECT_TRUE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    newChildren.push_back(children[1]->clone({}));
    return newChildren;
  }));
}

TEST_F(
    YogaAppendChildrenTest,
    appendingChildrenInAnotherOrderMustDirtyYogaNode) {
  setKeepLayoutWhenAppending(true);
  EXPECT_TRUE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    std::reverse(newChildren.begin(), newChildren.end());
    return newChildren;
  }));
}

TEST_F(
    YogaAppendChildrenTest,
    swappingChildrenWithTheSameLayoutMustNotDirtyYogaNode) {
  setKeepLayoutWhenAppending(true);
  // Both are empty, default-styled views at the same position, so swapping
  // them leaves every layout as it was, as when the children are passed into
  // the clone.
  EXPECT_FALSE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    std::swap(newChildren[1], newChildren[2]);
    return newChildren;
  }));
}

TEST_F(YogaAppendChildrenTest, rebuildingNestedNodesKeepsLayout) {
  setKeepLayoutWhenAppending(true);
  EXPECT_FALSE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    newChildren[3] =
        rebuildWithChildren(*children[3], children[3]->getChildren());
    return newChildren;
  }));
}

TEST_F(YogaAppendChildrenTest, nestedNodeWithFewerChildrenMustDirtyYogaNode) {
  setKeepLayoutWhenAppending(true);
  EXPECT_TRUE(appendChildrenAndLayOut([](const auto& children) {
    auto newChildren = children;
    newChildren[3] = rebuildWithChildren(*children[3], {});
    return newChildren;
  }));
}

TEST_F(YogaAppendChildrenTest, cloningNodeWithFewerAppendedChildrenDirtiesIt) {
  setKeepLayoutWhenAppending(true);
  // A node can be cloned before it is appended to a parent, e.g. an inline
  // view that its paragraph lays out.
  auto rebuilt = rebuildWithChildren(*scrollViewShadowNode_, {});
  auto clone = rebuilt->clone({});
  EXPECT_FALSE(
      static_cast<const YogaLayoutableShadowNode&>(*clone).getIsLayoutClean());
}

TEST_F(YogaAppendChildrenTest, rootWithoutChildrenMustDirtyYogaNode) {
  setKeepLayoutWhenAppending(true);
  // What `UIManager::completeSurface` commits when React renders `null`.
  auto newRootShadowNode =
      static_cast<const ShadowNode&>(*rootShadowNode_)
          .clone(
              {.props = ShadowNodeFragment::propsPlaceholder(),
               .children = ShadowNode::emptySharedShadowNodeSharedList()});
  EXPECT_TRUE(
      static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded());
}

TEST_F(YogaAppendChildrenTest, hiddenNodeWithFewerChildrenMustDirtyYogaNode) {
  setKeepLayoutWhenAppending(true);
  auto hiddenRootShadowNode =
      std::static_pointer_cast<RootShadowNode>(rootShadowNode_->cloneTree(
          innerShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
            return cloneWithProps(oldShadowNode, [](ViewProps& props) {
              props.yogaStyle.setDisplay(yoga::Display::None);
            });
          }));
  EXPECT_TRUE(hiddenRootShadowNode->layoutIfNeeded());

  auto newRootShadowNode = hiddenRootShadowNode->cloneTree(
      innerShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
        auto children = oldShadowNode.getChildren();
        children.pop_back();
        return rebuildWithChildren(oldShadowNode, children);
      });
  EXPECT_TRUE(
      static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded());
}

TEST_F(YogaDirtyFlagTest, updatingStateForScrollViewMistNotDirtyYogaNode) {
  /*
   * Updating a state for *some* (not all!) components must *not* dirty Yoga
   * nodes.
   */
  auto newRootShadowNode = rootShadowNode_->cloneTree(
      scrollViewShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
        auto state = ScrollViewState{};
        state.contentOffset = Point{.x = 42, .y = 9000};

        auto& componentDescriptor = oldShadowNode.getComponentDescriptor();
        auto newState = componentDescriptor.createState(
            oldShadowNode.getFamily(),
            std::make_shared<ScrollViewState>(state));

        return oldShadowNode.clone(
            {.props = ShadowNodeFragment::propsPlaceholder(),
             .children = ShadowNodeFragment::childrenPlaceholder(),
             .state = newState});
      });

  EXPECT_FALSE(
      static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded());
}

TEST_F(YogaDirtyFlagTest, dirtyChildOfHiddenNodeMustNotDirtyIt) {
  /*
   * A `display: none` node is laid out with zero size whatever its children
   * are, and Yoga never cleans the descendants of a hidden node. A child that
   * changed while its parent was hidden must *not* dirty the parent, otherwise
   * every commit that clones the parent re-runs layout from the root.
   */
  auto& childFamily = innerShadowNode_->getChildren().at(0)->getFamily();

  auto hiddenRootShadowNode = rootShadowNode_->cloneTree(
      innerShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
        auto viewProps = std::make_shared<ViewProps>();
        viewProps->yogaStyle.setDisplay(yoga::Display::None);
        return oldShadowNode.clone(ShadowNodeFragment{.props = viewProps});
      });

  /*
   * Hiding the node *must* dirty it.
   */
  EXPECT_TRUE(
      static_cast<RootShadowNode&>(*hiddenRootShadowNode).layoutIfNeeded());

  /*
   * Changing the layout of a child of the hidden node dirties the child, but
   * not the hidden node.
   */
  auto changedRootShadowNode = hiddenRootShadowNode->cloneTree(
      childFamily, [](const ShadowNode& oldShadowNode) {
        auto viewProps = std::make_shared<ViewProps>();
        viewProps->yogaStyle.setDimension(
            yoga::Dimension::Width, yoga::StyleSizeLength::points(42));
        return oldShadowNode.clone(ShadowNodeFragment{.props = viewProps});
      });

  EXPECT_FALSE(
      static_cast<RootShadowNode&>(*changedRootShadowNode).layoutIfNeeded());

  /*
   * The child is still dirty, because the layout pass didn't visit it. A
   * later change to its non-layout props must not dirty the hidden node
   * either.
   */
  auto newRootShadowNode = changedRootShadowNode->cloneTree(
      childFamily, [](const ShadowNode& oldShadowNode) {
        auto viewProps = std::make_shared<ViewProps>();
        viewProps->yogaStyle.setDimension(
            yoga::Dimension::Width, yoga::StyleSizeLength::points(42));
        viewProps->opacity = 0.5;
        return oldShadowNode.clone(ShadowNodeFragment{.props = viewProps});
      });

  EXPECT_FALSE(
      static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded());
}

TEST_F(YogaDirtyFlagTest, showingHiddenNodeMustDirtyItAndLayOutItsChildren) {
  /*
   * Showing a hidden node again *must* dirty it, and the children that
   * changed while it was hidden must be laid out.
   */
  auto& childFamily = innerShadowNode_->getChildren().at(0)->getFamily();

  auto hiddenRootShadowNode = rootShadowNode_->cloneTree(
      innerShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
        auto viewProps = std::make_shared<ViewProps>();
        viewProps->yogaStyle.setDisplay(yoga::Display::None);
        return oldShadowNode.clone(ShadowNodeFragment{.props = viewProps});
      });
  static_cast<RootShadowNode&>(*hiddenRootShadowNode).layoutIfNeeded();

  auto changedRootShadowNode = hiddenRootShadowNode->cloneTree(
      childFamily, [](const ShadowNode& oldShadowNode) {
        auto viewProps = std::make_shared<ViewProps>();
        viewProps->yogaStyle.setDimension(
            yoga::Dimension::Width, yoga::StyleSizeLength::points(42));
        return oldShadowNode.clone(ShadowNodeFragment{.props = viewProps});
      });
  static_cast<RootShadowNode&>(*changedRootShadowNode).layoutIfNeeded();

  auto shownRootShadowNode = changedRootShadowNode->cloneTree(
      innerShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
        return oldShadowNode.clone(
            ShadowNodeFragment{.props = std::make_shared<ViewProps>()});
      });

  EXPECT_TRUE(
      static_cast<RootShadowNode&>(*shownRootShadowNode).layoutIfNeeded());

  auto child = std::static_pointer_cast<const ViewShadowNode>(
      shownRootShadowNode->getChildren().at(1)->getChildren().at(0));
  EXPECT_EQ(child->getLayoutMetrics().displayType, DisplayType::Flex);
  EXPECT_EQ(child->getLayoutMetrics().frame.size.width, 42);
}

TEST_F(YogaDirtyFlagTest, settingUnchangedSizeMustNotDirtyYogaNode) {
  /*
   * Component descriptors call `setSize` from `adopt`, which runs on every
   * clone. Setting the size a node already has must *not* dirty its Yoga node,
   * otherwise every commit that clones it re-runs layout.
   */
  auto setSize = [](const ShadowNode& oldShadowNode) {
    auto newShadowNode = oldShadowNode.clone({});
    static_cast<YogaLayoutableShadowNode&>(*newShadowNode)
        .setSize({.width = 100, .height = 200});
    return newShadowNode;
  };

  auto sizedRootShadowNode =
      rootShadowNode_->cloneTree(innerShadowNode_->getFamily(), setSize);

  /*
   * Changing the size *must* dirty the Yoga node.
   */
  EXPECT_TRUE(
      static_cast<RootShadowNode&>(*sizedRootShadowNode).layoutIfNeeded());

  auto newRootShadowNode =
      sizedRootShadowNode->cloneTree(innerShadowNode_->getFamily(), setSize);

  EXPECT_FALSE(
      static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded());

  /*
   * Changing only one dimension *must* dirty the Yoga node too.
   */
  auto setHeightOnly = [](const ShadowNode& oldShadowNode) {
    auto newShadowNode = oldShadowNode.clone({});
    static_cast<YogaLayoutableShadowNode&>(*newShadowNode)
        .setSize({.width = 100, .height = 250});
    return newShadowNode;
  };

  auto resizedRootShadowNode = newRootShadowNode->cloneTree(
      innerShadowNode_->getFamily(), setHeightOnly);

  EXPECT_TRUE(
      static_cast<RootShadowNode&>(*resizedRootShadowNode).layoutIfNeeded());
}

TEST_F(YogaDirtyFlagTest, settingUnchangedPositionTypeMustNotDirtyYogaNode) {
  /*
   * Setting the position type a node already has must *not* dirty its Yoga
   * node.
   */
  auto setPositionType = [](const ShadowNode& oldShadowNode) {
    auto newShadowNode = oldShadowNode.clone({});
    static_cast<YogaLayoutableShadowNode&>(*newShadowNode)
        .setPositionType(YGPositionTypeAbsolute);
    return newShadowNode;
  };

  auto absoluteRootShadowNode = rootShadowNode_->cloneTree(
      innerShadowNode_->getFamily(), setPositionType);

  /*
   * Changing the position type *must* dirty the Yoga node.
   */
  EXPECT_TRUE(
      static_cast<RootShadowNode&>(*absoluteRootShadowNode).layoutIfNeeded());

  auto newRootShadowNode = absoluteRootShadowNode->cloneTree(
      innerShadowNode_->getFamily(), setPositionType);

  EXPECT_FALSE(
      static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded());
}

TEST_F(YogaDirtyFlagTest, clonedPropsPreserveAspectRatio) {
  ContextContainer contextContainer{};
  PropsParserContext parserContext{-1, contextContainer};

  /*
   * Cloning props with empty RawProps must preserve aspectRatio set on the
   * source props.
   */
  auto newRootShadowNode = rootShadowNode_->cloneTree(
      innerShadowNode_->getFamily(), [&](const ShadowNode& oldShadowNode) {
        // First clone: set aspectRatio to 1.5
        auto viewProps = std::make_shared<ViewProps>();
        viewProps->yogaStyle.setAspectRatio(yoga::FloatOptional(1.5f));
        auto nodeWithAspectRatio =
            oldShadowNode.clone(ShadowNodeFragment{.props = viewProps});

        // Second clone: clone props with empty RawProps (simulating a prop
        // update that does not touch aspectRatio)
        auto& componentDescriptor =
            nodeWithAspectRatio->getComponentDescriptor();
        auto clonedProps = componentDescriptor.cloneProps(
            parserContext, nodeWithAspectRatio->getProps(), RawProps());

        auto& clonedViewProps = static_cast<const ViewProps&>(*clonedProps);
        EXPECT_TRUE(clonedViewProps.yogaStyle.aspectRatio().isDefined());
        EXPECT_EQ(clonedViewProps.yogaStyle.aspectRatio().unwrap(), 1.5f);

        return nodeWithAspectRatio->clone(
            ShadowNodeFragment{.props = clonedProps});
      });
}

// Exercises the two branches of YogaLayoutableShadowNode's clone constructor:
// `!fragment.children` (children inherited from source) and
// `fragment.children` set (children list replaced). The cloned subtree must
// lay out identically to a freshly built equivalent tree.
class YogaCloneTest : public ::testing::Test {
 protected:
  ComponentBuilder builder_;
  std::shared_ptr<RootShadowNode> rootShadowNode_;
  std::shared_ptr<ViewShadowNode> parentShadowNode_;
  std::shared_ptr<ViewShadowNode> childAShadowNode_;
  std::shared_ptr<ViewShadowNode> childBShadowNode_;
  std::shared_ptr<ViewShadowNode> childCShadowNode_;

  YogaCloneTest() : builder_(simpleComponentBuilder()) {
    // clang-format off
    auto element =
        Element<RootShadowNode>()
          .reference(rootShadowNode_)
          .tag(1)
          .props([] {
            auto sharedProps = std::make_shared<RootProps>();
            auto &props = *sharedProps;
            props.layoutConstraints = LayoutConstraints{
                .minimumSize = {.width = 0, .height = 0},
                .maximumSize = {.width = 300, .height = 300}};
            auto &yogaStyle = props.yogaStyle;
            yogaStyle.setDimension(
                yoga::Dimension::Width, yoga::StyleSizeLength::points(300));
            yogaStyle.setDimension(
                yoga::Dimension::Height, yoga::StyleSizeLength::points(300));
            yogaStyle.setFlexDirection(yoga::FlexDirection::Row);
            return sharedProps;
          })
          .children({
            Element<ViewShadowNode>()
              .reference(parentShadowNode_)
              .tag(2)
              .props([] {
                auto sharedProps = std::make_shared<ViewProps>();
                auto &props = *sharedProps;
                auto &yogaStyle = props.yogaStyle;
                yogaStyle.setFlexDirection(yoga::FlexDirection::Row);
                yogaStyle.setDimension(
                    yoga::Dimension::Width,
                    yoga::StyleSizeLength::points(300));
                yogaStyle.setDimension(
                    yoga::Dimension::Height,
                    yoga::StyleSizeLength::points(100));
                return sharedProps;
              })
              .children({
                Element<ViewShadowNode>()
                  .reference(childAShadowNode_)
                  .tag(3)
                  .props([] {
                    auto sharedProps = std::make_shared<ViewProps>();
                    sharedProps->yogaStyle.setDimension(
                        yoga::Dimension::Width,
                        yoga::StyleSizeLength::points(100));
                    sharedProps->yogaStyle.setDimension(
                        yoga::Dimension::Height,
                        yoga::StyleSizeLength::points(100));
                    return sharedProps;
                  }),
                Element<ViewShadowNode>()
                  .reference(childBShadowNode_)
                  .tag(4)
                  .props([] {
                    auto sharedProps = std::make_shared<ViewProps>();
                    sharedProps->yogaStyle.setDimension(
                        yoga::Dimension::Width,
                        yoga::StyleSizeLength::points(100));
                    sharedProps->yogaStyle.setDimension(
                        yoga::Dimension::Height,
                        yoga::StyleSizeLength::points(100));
                    return sharedProps;
                  }),
                Element<ViewShadowNode>()
                  .reference(childCShadowNode_)
                  .tag(5)
                  .props([] {
                    auto sharedProps = std::make_shared<ViewProps>();
                    sharedProps->yogaStyle.setDimension(
                        yoga::Dimension::Width,
                        yoga::StyleSizeLength::points(100));
                    sharedProps->yogaStyle.setDimension(
                        yoga::Dimension::Height,
                        yoga::StyleSizeLength::points(100));
                    return sharedProps;
                  })
              })
          });
    // clang-format on

    builder_.build(element);
    rootShadowNode_->layoutIfNeeded();
  }

  // Bridges friend access to `YogaLayoutableShadowNode::yogaNode_` for the
  // `TEST_F`-generated subclasses (which inherit from this fixture and would
  // otherwise have to be friended individually).
  static yoga::Node& yogaNodeOf(const ShadowNode& shadowNode) {
    return static_cast<const YogaLayoutableShadowNode&>(shadowNode).yogaNode_;
  }
};

// Cloning a non-leaf node WITHOUT touching the children list must produce a
// subtree whose layout is byte-identical to the original (covers the
// `!fragment.children` fast path that copies `yogaLayoutableChildren_` from
// the source via `static_cast`).
TEST_F(YogaCloneTest, unchangedChildrenClonePreservesLayout) {
  auto newRootShadowNode = rootShadowNode_->cloneTree(
      parentShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
        // Empty fragment — neither props nor children set — exercises the
        // `!fragment.children` fast path on the parent's clone.
        return oldShadowNode.clone(ShadowNodeFragment{});
      });

  static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded();

  // The cloned parent must still have three layoutable children at the
  // expected positions — proving the copied `yogaLayoutableChildren_` is
  // consistent with the source.
  auto clonedParent = newRootShadowNode->getChildren()[0]->getChildren();
  ASSERT_EQ(clonedParent.size(), 3u);
  EXPECT_EQ(
      std::static_pointer_cast<const ViewShadowNode>(clonedParent[0])
          ->getLayoutMetrics()
          .frame.origin.x,
      0);
  EXPECT_EQ(
      std::static_pointer_cast<const ViewShadowNode>(clonedParent[1])
          ->getLayoutMetrics()
          .frame.origin.x,
      100);
  EXPECT_EQ(
      std::static_pointer_cast<const ViewShadowNode>(clonedParent[2])
          ->getLayoutMetrics()
          .frame.origin.x,
      200);
}

// Cloning a non-leaf node WITH a new children list must produce a subtree
// whose layout reflects the new list (covers the `fragment.children` branch
// where `updateYogaChildren()` rebuilds `yogaLayoutableChildren_`).
TEST_F(YogaCloneTest, newChildrenCloneReflectsNewList) {
  // Drop the middle child.
  auto newChildren =
      std::make_shared<const std::vector<std::shared_ptr<const ShadowNode>>>(
          std::vector<std::shared_ptr<const ShadowNode>>{
              parentShadowNode_->getChildren()[0],
              parentShadowNode_->getChildren()[2]});

  auto newRootShadowNode = rootShadowNode_->cloneTree(
      parentShadowNode_->getFamily(), [&](const ShadowNode& oldShadowNode) {
        return oldShadowNode.clone(
            {.props = ShadowNodeFragment::propsPlaceholder(),
             .children = newChildren});
      });

  static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded();

  auto clonedParent = newRootShadowNode->getChildren()[0]->getChildren();
  ASSERT_EQ(clonedParent.size(), 2u);
  // After removing the middle child, the third original child should now sit
  // where the second used to be.
  EXPECT_EQ(
      std::static_pointer_cast<const ViewShadowNode>(clonedParent[0])
          ->getLayoutMetrics()
          .frame.origin.x,
      0);
  EXPECT_EQ(
      std::static_pointer_cast<const ViewShadowNode>(clonedParent[1])
          ->getLayoutMetrics()
          .frame.origin.x,
      100);
}

// A clone that is handed its children must not keep its layout when a child,
// although clean and styled the same, carries a different computed layout.
// That is the case for a child revision zeroed out under a `display: none`
// clone of the parent, which React can hold through runtime shadow node
// reference updates while it keeps cloning from the visible parent.
TEST_F(YogaCloneTest, newChildrenWithDifferentLayoutDirtyTheClone) {
  auto hiddenRoot = rootShadowNode_->cloneTree(
      parentShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
        auto hiddenProps = std::make_shared<ViewProps>();
        auto& yogaStyle = hiddenProps->yogaStyle;
        yogaStyle.setFlexDirection(yoga::FlexDirection::Row);
        yogaStyle.setDimension(
            yoga::Dimension::Width, yoga::StyleSizeLength::points(300));
        yogaStyle.setDimension(
            yoga::Dimension::Height, yoga::StyleSizeLength::points(100));
        yogaStyle.setDisplay(yoga::Display::None);
        return oldShadowNode.clone({.props = hiddenProps});
      });
  static_cast<RootShadowNode&>(*hiddenRoot).layoutIfNeeded();

  auto zeroedChildA = hiddenRoot->getChildren()[0]->getChildren()[0];
  ASSERT_EQ(
      yogaNodeOf(*zeroedChildA).getLayout().dimension(yoga::Dimension::Width),
      0);
  ASSERT_FALSE(yogaNodeOf(*zeroedChildA).isDirty());

  auto newChildren =
      std::make_shared<const std::vector<std::shared_ptr<const ShadowNode>>>(
          std::vector<std::shared_ptr<const ShadowNode>>{
              zeroedChildA->clone({}),
              parentShadowNode_->getChildren()[1],
              parentShadowNode_->getChildren()[2]});

  auto clonedParent = parentShadowNode_->clone(
      {.props = ShadowNodeFragment::propsPlaceholder(),
       .children = newChildren});

  EXPECT_FALSE(
      static_cast<const YogaLayoutableShadowNode&>(*clonedParent)
          .getIsLayoutClean());

  auto newRootShadowNode = rootShadowNode_->cloneTree(
      parentShadowNode_->getFamily(),
      [&](const ShadowNode& /*oldShadowNode*/) { return clonedParent; });
  static_cast<RootShadowNode&>(*newRootShadowNode).layoutIfNeeded();

  const auto& laidOutChildA =
      yogaNodeOf(*newRootShadowNode->getChildren()[0]->getChildren()[0])
          .getLayout();
  EXPECT_EQ(laidOutChildA.dimension(yoga::Dimension::Width), 100);
  EXPECT_EQ(laidOutChildA.dimension(yoga::Dimension::Height), 100);
}

// Successive prop-only clones (the animation commit pattern) must each
// produce a self-consistent layout. Validates that the fast path's vector
// copy yields a vector the next clone can again copy from.
TEST_F(YogaCloneTest, repeatedUnchangedChildrenClonesYieldStableLayout) {
  std::shared_ptr<const RootShadowNode> current = rootShadowNode_;
  for (int i = 0; i < 5; i++) {
    auto next = current->cloneTree(
        parentShadowNode_->getFamily(), [](const ShadowNode& oldShadowNode) {
          return oldShadowNode.clone(ShadowNodeFragment{});
        });
    auto& mutableNext = static_cast<RootShadowNode&>(*next);
    mutableNext.layoutIfNeeded();
    current = std::static_pointer_cast<const RootShadowNode>(next);

    auto parentChildren = current->getChildren()[0]->getChildren();
    ASSERT_EQ(parentChildren.size(), 3u);
    EXPECT_EQ(
        std::static_pointer_cast<const ViewShadowNode>(parentChildren[2])
            ->getLayoutMetrics()
            .frame.origin.x,
        200);
  }
}

// The fast path copies the source's `yogaLayoutableChildren_` vector; that
// copy must be independent — mutating the clone via `appendChild` must not
// disturb the source's vector. Indirect signal: source still lays out with
// three children, clone with four.
TEST_F(YogaCloneTest, appendChildOnCloneDoesNotAffectSource) {
  auto clonedParent = std::static_pointer_cast<ViewShadowNode>(
      parentShadowNode_->clone(ShadowNodeFragment{}));

  auto extraChild = std::static_pointer_cast<ViewShadowNode>(
      childCShadowNode_->clone(ShadowNodeFragment{}));
  clonedParent->appendChild(extraChild);

  EXPECT_EQ(parentShadowNode_->getChildren().size(), 3u);
  EXPECT_EQ(clonedParent->getChildren().size(), 4u);

  // Source's layout (already computed in the fixture) is still valid because
  // its yoga subtree was untouched.
  EXPECT_EQ(childCShadowNode_->getLayoutMetrics().frame.origin.x, 200);
}

// After cloning a non-leaf node with `!fragment.children`, the cloned
// parent's `yogaNode_` is copy-constructed from the source's and therefore
// shares the same child yoga-node pointers (no synchronous re-parenting,
// no yoga-side reallocation). Yoga's clone callback handles ownership
// transfer lazily on the cloned subtree's first layout, so the source must
// remain undisturbed — both its child count AND its ownership of each
// child yoga node are preserved.
TEST_F(YogaCloneTest, cloneInheritsSourceYogaChildrenWithoutDisturbance) {
  const size_t sourceChildCount =
      yogaNodeOf(*parentShadowNode_).getChildCount();
  // Snapshot each child's owner before the clone.
  std::vector<yoga::Node*> ownersBefore;
  for (const auto& child : parentShadowNode_->getChildren()) {
    ownersBefore.push_back(yogaNodeOf(*child).getOwner());
    EXPECT_EQ(ownersBefore.back(), &yogaNodeOf(*parentShadowNode_))
        << "Sanity: source owns its children before clone";
  }

  auto clonedParent = std::static_pointer_cast<ViewShadowNode>(
      parentShadowNode_->clone(ShadowNodeFragment{}));

  // Cloned parent inherits source's child yoga-node references — same count,
  // same pointers — without running `updateYogaChildren()`.
  ASSERT_EQ(yogaNodeOf(*clonedParent).getChildCount(), sourceChildCount);
  for (size_t i = 0; i < sourceChildCount; i++) {
    EXPECT_EQ(
        yogaNodeOf(*clonedParent).getChild(i),
        yogaNodeOf(*parentShadowNode_).getChild(i))
        << "Cloned parent's yoga child at index " << i
        << " must alias the source's";
  }

  // Source's ownership of every child yoga node is unchanged by the clone.
  for (size_t i = 0; i < parentShadowNode_->getChildren().size(); i++) {
    const auto& child = *parentShadowNode_->getChildren()[i];
    EXPECT_EQ(yogaNodeOf(child).getOwner(), ownersBefore[i])
        << "Source's yoga ownership must be preserved across clone";
  }
}

// `cloneTree` clones every node on the path from root to the target, AND
// every sibling on that path — because Fabric forces ownership transfer via
// `adoptYogaChild`, which clones any child whose yoga node is still owned by
// the previous parent. Grandchildren below an unchanged sibling are NOT
// touched (structural sharing kicks in there).
//
// This is the actual "number of clones" invariant for Fabric's cloneTree.
TEST_F(YogaCloneTest, cloneTreeClonesPathPlusSiblings) {
  // Build a four-level tree so we have a grandchild we can pointer-compare
  // against under an unchanged sibling.
  std::shared_ptr<ViewShadowNode> grandchildOfA;
  std::shared_ptr<RootShadowNode> deepRoot;
  std::shared_ptr<ViewShadowNode> deepParent;
  std::shared_ptr<ViewShadowNode> deepChildA;
  std::shared_ptr<ViewShadowNode> deepChildB;
  // clang-format off
  auto element =
      Element<RootShadowNode>()
        .reference(deepRoot)
        .tag(101)
        .props([] {
          auto sharedProps = std::make_shared<RootProps>();
          sharedProps->layoutConstraints = LayoutConstraints{
              .minimumSize = {.width = 0, .height = 0},
              .maximumSize = {.width = 300, .height = 300}};
          return sharedProps;
        })
        .children({
          Element<ViewShadowNode>()
            .reference(deepParent)
            .tag(102)
            .children({
              Element<ViewShadowNode>()
                .reference(deepChildA)
                .tag(103)
                .children({
                  Element<ViewShadowNode>()
                    .reference(grandchildOfA)
                    .tag(104)
                }),
              Element<ViewShadowNode>()
                .reference(deepChildB)
                .tag(105)
            })
        });
  // clang-format on
  builder_.build(element);
  deepRoot->layoutIfNeeded();

  const ShadowNode* origRoot = deepRoot.get();
  const ShadowNode* origParent = deepParent.get();
  const ShadowNode* origChildA = deepChildA.get();
  const ShadowNode* origChildB = deepChildB.get();
  const ShadowNode* origGrandchildA = grandchildOfA.get();

  // Target childB. Path: root → parent → childB.
  auto newRoot = deepRoot->cloneTree(
      deepChildB->getFamily(), [](const ShadowNode& oldShadowNode) {
        return oldShadowNode.clone(ShadowNodeFragment{});
      });

  const ShadowNode* newRootPtr = newRoot.get();
  const ShadowNode* newParent = newRoot->getChildren()[0].get();
  const ShadowNode* newChildA = newParent->getChildren()[0].get();
  const ShadowNode* newChildB = newParent->getChildren()[1].get();
  const ShadowNode* newGrandchildA = newChildA->getChildren()[0].get();

  // Path from root to target: every node is a fresh allocation.
  EXPECT_NE(newRootPtr, origRoot) << "Root cloned (on path)";
  EXPECT_NE(newParent, origParent) << "Parent cloned (on path)";
  EXPECT_NE(newChildB, origChildB) << "Target cloned";

  // Siblings of the target ARE cloned in Fabric, because parent's
  // updateYogaChildren() → adoptYogaChild() clones any child whose yoga
  // node is still owned by the previous parent.
  EXPECT_NE(newChildA, origChildA)
      << "Sibling cloned to take new yoga ownership";

  // But the sibling's children are NOT cloned — structural sharing kicks in
  // one level below the disturbance.
  EXPECT_EQ(newGrandchildA, origGrandchildA)
      << "Grandchild under unchanged sibling must be shared";
}

// NOLINTNEXTLINE(modernize-avoid-c-arrays)
static const char FontScaledTextComponentName[] = "FontScaledText";
// NOLINTNEXTLINE(modernize-avoid-c-arrays)
static const char FontScaledInputComponentName[] = "FontScaledInput";

/*
 * A measurable leaf whose height follows the font scale. With
 * `keepsMeasurementOnClone` it keeps its measurement when cloned without new
 * props, like `ParagraphShadowNode`; without it, every clone dirties it, like
 * a text input.
 */
template <const char* ComponentName, bool keepsMeasurementOnClone>
class FontScaledShadowNode final
    : public ConcreteViewShadowNode<ComponentName> {
 public:
  using Base = ConcreteViewShadowNode<ComponentName>;
  using Base::Base;

  static ShadowNodeTraits BaseTraits() {
    auto traits = Base::BaseTraits();
    traits.set(ShadowNodeTraits::Trait::LeafYogaNode);
    traits.set(ShadowNodeTraits::Trait::MeasurableYogaNode);
    return traits;
  }

  Size measureContent(
      const LayoutContext& layoutContext,
      const LayoutConstraints& /*layoutConstraints*/) const override {
    return {
        .width = 10 * layoutContext.fontSizeMultiplier,
        .height = 10 * layoutContext.fontSizeMultiplier};
  }

 protected:
  bool shouldNewRevisionDirtyMeasurement(
      const ShadowNode& sourceShadowNode,
      const ShadowNodeFragment& fragment) const override {
    return keepsMeasurementOnClone
        ? fragment.props != nullptr
        : Base::shouldNewRevisionDirtyMeasurement(sourceShadowNode, fragment);
  }
};

using FontScaledTextShadowNode =
    FontScaledShadowNode<FontScaledTextComponentName, true>;
using FontScaledInputShadowNode =
    FontScaledShadowNode<FontScaledInputComponentName, false>;

// `ModalHostViewShadowNode` needs JNI to create its initial state on Android.
#ifndef ANDROID
class FontScaleLayoutTest : public ::testing::Test {
 protected:
  ComponentDescriptorProviderRegistry providerRegistry_{};
  ComponentDescriptorRegistry::Shared registry_;
  ComponentBuilder builder_;
  ContextContainer contextContainer_{};
  PropsParserContext parserContext_{-1, contextContainer_};

  FontScaleLayoutTest()
      : registry_(providerRegistry_.createComponentDescriptorRegistry(
            ComponentDescriptorParameters{
                .eventDispatcher = EventDispatcher::Shared{},
                .contextContainer = nullptr,
                .flavor = nullptr})),
        builder_(registry_) {
    providerRegistry_.add(
        concreteComponentDescriptorProvider<RootComponentDescriptor>());
    providerRegistry_.add(
        concreteComponentDescriptorProvider<ViewComponentDescriptor>());
    providerRegistry_.add(
        concreteComponentDescriptorProvider<
            ModalHostViewComponentDescriptor>());
    providerRegistry_.add(
        concreteComponentDescriptorProvider<
            ConcreteComponentDescriptor<FontScaledTextShadowNode>>());
    providerRegistry_.add(
        concreteComponentDescriptorProvider<
            ConcreteComponentDescriptor<FontScaledInputShadowNode>>());
  }

  // Clones the root with a new font scale, as
  // `SurfaceHandler::constraintLayout` does, and lays it out.
  RootShadowNode::Unshared layOutWithFontScale(
      const RootShadowNode& root,
      Float fontSizeMultiplier,
      std::vector<const LayoutableShadowNode*>* affectedNodes = nullptr) {
    auto layoutContext = root.getConcreteProps().layoutContext;
    layoutContext.fontSizeMultiplier = fontSizeMultiplier;
    auto newRoot = root.clone(
        parserContext_,
        root.getConcreteProps().layoutConstraints,
        layoutContext);
    EXPECT_TRUE(newRoot->layoutIfNeeded(affectedNodes));
    return newRoot;
  }
};

TEST_F(FontScaleLayoutTest, fontScaleChangeLaysOutMeasurableNodesInsideModal) {
  auto rootShadowNode = std::shared_ptr<RootShadowNode>{};

  // clang-format off
  auto element =
      Element<RootShadowNode>()
        .reference(rootShadowNode)
        .tag(1)
        .children({
          Element<ViewShadowNode>()
            .tag(2)
            .children({
              Element<ModalHostViewShadowNode>()
                .tag(3)
                .children({
                  Element<ViewShadowNode>()
                    .tag(4)
                    .children({Element<FontScaledTextShadowNode>().tag(5)}),
                  Element<ViewShadowNode>()
                    .tag(6)
                    .children({Element<FontScaledInputShadowNode>().tag(7)})
                })
            })
        });
  // clang-format on

  builder_.build(element);
  EXPECT_TRUE(rootShadowNode->layoutIfNeeded());

  auto expectLaidOutWithFontScale = [](const RootShadowNode& root,
                                       Float fontSizeMultiplier) {
    const auto& modal = root.getChildren().at(0)->getChildren().at(0);
    for (const auto& container : modal->getChildren()) {
      const auto& leaf = static_cast<const LayoutableShadowNode&>(
          *container->getChildren().at(0));
      SCOPED_TRACE(leaf.getComponentName());
      EXPECT_EQ(leaf.getLayoutMetrics().fontSizeMultiplier, fontSizeMultiplier);
      EXPECT_EQ(
          leaf.getLayoutMetrics().frame.size.height, 10 * fontSizeMultiplier);
    }
  };

  expectLaidOutWithFontScale(*rootShadowNode, 1);

  auto largerRootShadowNode = layOutWithFontScale(*rootShadowNode, 1.5);
  expectLaidOutWithFontScale(*largerRootShadowNode, 1.5);

  auto smallerRootShadowNode = layOutWithFontScale(*largerRootShadowNode, 1);
  expectLaidOutWithFontScale(*smallerRootShadowNode, 1);
}

// `completeClone()` dirties an in-place clone of this leaf without its owner,
// as it does for a text input, so it needs no modal to go stale.
TEST_F(FontScaleLayoutTest, fontScaleChangeLaysOutInputLikeNodeWithoutModal) {
  auto rootShadowNode = std::shared_ptr<RootShadowNode>{};

  // clang-format off
  auto element =
      Element<RootShadowNode>()
        .reference(rootShadowNode)
        .tag(1)
        .children({
          Element<ViewShadowNode>()
            .tag(2)
            .children({
              Element<ViewShadowNode>()
                .tag(3)
                .children({Element<FontScaledInputShadowNode>().tag(4)})
            })
        });
  // clang-format on

  builder_.build(element);
  EXPECT_TRUE(rootShadowNode->layoutIfNeeded());

  auto expectLaidOutWithFontScale = [](const RootShadowNode& root,
                                       Float fontSizeMultiplier) {
    const auto& leaf = static_cast<const LayoutableShadowNode&>(
        *root.getChildren().at(0)->getChildren().at(0)->getChildren().at(0));
    EXPECT_EQ(leaf.getLayoutMetrics().fontSizeMultiplier, fontSizeMultiplier);
    EXPECT_EQ(
        leaf.getLayoutMetrics().frame.size.height, 10 * fontSizeMultiplier);
  };

  auto largerRootShadowNode = layOutWithFontScale(*rootShadowNode, 1.5);
  expectLaidOutWithFontScale(*largerRootShadowNode, 1.5);

  auto smallerRootShadowNode = layOutWithFontScale(*largerRootShadowNode, 1);
  expectLaidOutWithFontScale(*smallerRootShadowNode, 1);
}

TEST_F(FontScaleLayoutTest, fontScaleChangeSkipsHiddenSubtreeUntilShown) {
  auto rootShadowNode = std::shared_ptr<RootShadowNode>{};
  auto hiddenShadowNode = std::shared_ptr<ViewShadowNode>{};

  // clang-format off
  auto element =
      Element<RootShadowNode>()
        .reference(rootShadowNode)
        .tag(1)
        .children({
          Element<ViewShadowNode>()
            .tag(2)
            .children({
              Element<ViewShadowNode>()
                .tag(3)
                .reference(hiddenShadowNode)
                .props([] {
                  auto sharedProps = std::make_shared<ViewProps>();
                  sharedProps->yogaStyle.setDisplay(yoga::Display::None);
                  return sharedProps;
                })
                .children({Element<FontScaledInputShadowNode>().tag(4)})
            })
        });
  // clang-format on

  builder_.build(element);
  EXPECT_TRUE(rootShadowNode->layoutIfNeeded());

  // A hidden node lays out no children, so a dirty clone below it must not
  // make Yoga lay the hidden node out again.
  auto affectedNodes = std::vector<const LayoutableShadowNode*>{};
  auto largerRootShadowNode =
      layOutWithFontScale(*rootShadowNode, 1.5, &affectedNodes);
  for (const auto* node : affectedNodes) {
    EXPECT_NE(node->getTag(), hiddenShadowNode->getTag());
  }

  auto shownRootShadowNode =
      std::static_pointer_cast<RootShadowNode>(largerRootShadowNode->cloneTree(
          hiddenShadowNode->getFamily(), [](const ShadowNode& oldShadowNode) {
            auto viewProps = std::make_shared<ViewProps>();
            viewProps->yogaStyle.setDisplay(yoga::Display::Flex);
            return oldShadowNode.clone(ShadowNodeFragment{.props = viewProps});
          }));
  EXPECT_TRUE(shownRootShadowNode->layoutIfNeeded());

  const auto& leaf = static_cast<const LayoutableShadowNode&>(
      *shownRootShadowNode->getChildren()
           .at(0)
           ->getChildren()
           .at(0)
           ->getChildren()
           .at(0));
  EXPECT_EQ(leaf.getLayoutMetrics().fontSizeMultiplier, 1.5);
  EXPECT_EQ(leaf.getLayoutMetrics().frame.size.height, 15);
}

// A `direction: ltr` subtree under an RTL root that swaps left and right must
// be configured again only when the swap passed down changes. Configuring it
// again clones the input-like leaf in place, which dirties it, so Yoga would
// lay it out again on every commit.
TEST_F(
    FontScaleLayoutTest,
    rtlDirectionOverrideIsConfiguredOnlyWhenTheSwapChanges) {
  auto rootShadowNode = std::shared_ptr<RootShadowNode>{};
  auto siblingShadowNode = std::shared_ptr<ViewShadowNode>{};

  // clang-format off
  auto element =
      Element<RootShadowNode>()
        .reference(rootShadowNode)
        .tag(1)
        .children({
          Element<ViewShadowNode>()
            .tag(2)
            .children({
              Element<ViewShadowNode>()
                .tag(3)
                .reference(siblingShadowNode)
                .props([] {
                  auto sharedProps = std::make_shared<ViewProps>();
                  sharedProps->yogaStyle.setDimension(
                      yoga::Dimension::Width, yoga::StyleSizeLength::points(10));
                  sharedProps->yogaStyle.setDimension(
                      yoga::Dimension::Height, yoga::StyleSizeLength::points(10));
                  return sharedProps;
                }),
              Element<ViewShadowNode>()
                .tag(4)
                .props([] {
                  auto sharedProps = std::make_shared<ViewProps>();
                  sharedProps->yogaStyle.setDirection(yoga::Direction::LTR);
                  return sharedProps;
                })
                .children({Element<FontScaledInputShadowNode>().tag(5)})
            })
        });
  // clang-format on

  builder_.build(element);

  auto layOutWithDirection =
      [this](
          const RootShadowNode& root,
          LayoutDirection layoutDirection,
          std::vector<const LayoutableShadowNode*>* affectedNodes) {
        auto layoutConstraints = root.getConcreteProps().layoutConstraints;
        layoutConstraints.layoutDirection = layoutDirection;
        layoutConstraints.minimumSize = {.width = 100, .height = 100};
        layoutConstraints.maximumSize = {.width = 100, .height = 100};
        auto layoutContext = root.getConcreteProps().layoutContext;
        layoutContext.swapLeftAndRightInRTL = true;
        auto newRoot =
            root.clone(parserContext_, layoutConstraints, layoutContext);
        EXPECT_TRUE(newRoot->layoutIfNeeded(affectedNodes));
        return newRoot;
      };
  auto tagsOf = [](const std::vector<const LayoutableShadowNode*>& nodes) {
    auto tags = std::vector<Tag>{};
    for (const auto* node : nodes) {
      tags.push_back(node->getTag());
    }
    return tags;
  };
  auto leafOf = [](const RootShadowNode& root) {
    return root.getChildren().at(0)->getChildren().at(1)->getChildren().at(0);
  };
  auto overrideSubtreeFrames = [&](const RootShadowNode& root) {
    const auto& overrideNode = root.getChildren().at(0)->getChildren().at(1);
    return std::pair{
        static_cast<const LayoutableShadowNode&>(*overrideNode)
            .getLayoutMetrics()
            .frame,
        static_cast<const LayoutableShadowNode&>(*leafOf(root))
            .getLayoutMetrics()
            .frame};
  };

  auto ltrRootShadowNode = layOutWithDirection(
      *rootShadowNode, LayoutDirection::LeftToRight, nullptr);

  // Turning the root RTL changes the swap passed down, so the subtree is
  // configured again and the leaf is laid out again.
  auto affectedNodes = std::vector<const LayoutableShadowNode*>{};
  auto rtlRootShadowNode = layOutWithDirection(
      *ltrRootShadowNode, LayoutDirection::RightToLeft, &affectedNodes);
  EXPECT_EQ(tagsOf(affectedNodes), (std::vector<Tag>{2, 3, 4, 5}));
  auto framesBeforeCommit = overrideSubtreeFrames(*rtlRootShadowNode);

  auto committedRootShadowNode =
      std::static_pointer_cast<RootShadowNode>(rtlRootShadowNode->cloneTree(
          siblingShadowNode->getFamily(), [](const ShadowNode& oldShadowNode) {
            auto viewProps = std::make_shared<ViewProps>();
            viewProps->yogaStyle.setDimension(
                yoga::Dimension::Width, yoga::StyleSizeLength::points(20));
            viewProps->yogaStyle.setDimension(
                yoga::Dimension::Height, yoga::StyleSizeLength::points(10));
            return oldShadowNode.clone(ShadowNodeFragment{.props = viewProps});
          }));
  affectedNodes.clear();
  EXPECT_TRUE(committedRootShadowNode->layoutIfNeeded(&affectedNodes));

  EXPECT_EQ(
      overrideSubtreeFrames(*committedRootShadowNode), framesBeforeCommit);
  EXPECT_EQ(tagsOf(affectedNodes), (std::vector<Tag>{2, 3, 4}));
  EXPECT_EQ(leafOf(*committedRootShadowNode), leafOf(*rtlRootShadowNode));
}
#endif

} // namespace facebook::react
