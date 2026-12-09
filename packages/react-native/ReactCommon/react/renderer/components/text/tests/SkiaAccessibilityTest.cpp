/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#if defined(__ANDROID__) || \
    defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
#include <react/renderer/components/scrollview/ScrollViewShadowNode.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include "SkiaSurfaceTest.h"

namespace facebook::react {
namespace {

using SkiaAccessibilityTest = SkiaSurfaceTest;

TEST_F(SkiaAccessibilityTest, scrollResponderPreservesAccessibleChildren) {
  constexpr SurfaceId surface = -3;
  skia::attach(surface, [] {}, {});
  ShadowView scroll;
  scroll.tag = 10;
  scroll.surfaceId = surface;
  scroll.componentHandle = ScrollViewShadowNode::Handle();
  auto scrollProps = std::make_shared<ScrollViewProps>();
  scrollProps->events.bits.set(
      static_cast<size_t>(ViewEvents::Offset::ResponderRelease));
  scroll.props = scrollProps;
  scroll.layoutMetrics.frame.size = {100, 100};
  auto state = std::make_shared<ScrollViewState>();
  state->contentBoundingRect.size = {100, 200};
  scroll.state = std::make_shared<ScrollViewShadowNode::ConcreteState>(
      state, ShadowNodeFamily::Weak{});

  ShadowView child;
  child.surfaceId = surface;
  child.tag = 20;
  child.componentHandle = ViewShadowNode::Handle();
  auto childProps = std::make_shared<ViewProps>();
  childProps->accessible = true;
  childProps->accessibilityLabel = "Show replies";
  child.props = childProps;
  child.layoutMetrics.frame.size = {80, 30};

  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(scroll),
        ShadowViewMutation::CreateMutation(child),
        ShadowViewMutation::InsertMutation(surface, scroll, 0),
        ShadowViewMutation::InsertMutation(scroll.tag, child, 0)},
       {}},
      projected);
  const auto nodes = skia::semantics(surface, surface);
  auto explicitScroll = scroll;
  auto explicitProps = std::make_shared<ScrollViewProps>();
  explicitProps->onAccessibilityTap = true;
  explicitProps->accessibilityLabel = "Scroll to latest";
  explicitScroll.props = explicitProps;
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::UpdateMutation(scroll, explicitScroll, surface)},
       {}},
      projected);
  const auto explicitNodes = skia::semantics(surface, surface);
  skia::detach(surface);
  ASSERT_EQ(nodes.size(), 2);
  EXPECT_EQ(nodes[0].tag, scroll.tag);
  EXPECT_TRUE(nodes[0].flags & skia::ScrollForward);
  EXPECT_FALSE(nodes[0].flags & skia::Clickable);
  EXPECT_TRUE(nodes[0].label.empty());
  EXPECT_EQ(nodes[1].tag, child.tag);
  EXPECT_EQ(nodes[1].label, "Show replies");
  ASSERT_FALSE(explicitNodes.empty());
  EXPECT_EQ(explicitNodes.front().tag, scroll.tag);
  EXPECT_TRUE(explicitNodes.front().flags & skia::Clickable);
  EXPECT_EQ(explicitNodes.front().label, "Scroll to latest");
}

TEST_F(SkiaAccessibilityTest, groupLabelSeparatesChildrenInReadingOrder) {
  constexpr SurfaceId surface = -190;
  skia::attach(surface, [] {}, {});
  ShadowView group;
  group.tag = 10;
  group.surfaceId = surface;
  group.componentHandle = ViewShadowNode::Handle();
  group.layoutMetrics.frame.size = {100, 100};
  auto groupProps = std::make_shared<ViewProps>();
  groupProps->accessible = true;
  group.props = groupProps;
  auto caption = group;
  caption.tag = 20;
  auto captionProps = std::make_shared<ViewProps>();
  captionProps->accessibilityLabel = "Replies";
  caption.props = captionProps;

  auto hidden = caption;
  hidden.tag = 30;
  auto hiddenProps = std::make_shared<ViewProps>();
  hiddenProps->accessibilityLabel = "Hidden";
  hiddenProps->accessibilityElementsHidden = true;
  hidden.props = hiddenProps;
  auto count = caption;
  count.tag = 40;
  auto countProps = std::make_shared<ViewProps>();
  countProps->accessibilityLabel = "Three";
  count.props = countProps;

  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(group),
        ShadowViewMutation::CreateMutation(caption),
        ShadowViewMutation::CreateMutation(hidden),
        ShadowViewMutation::CreateMutation(count),
        ShadowViewMutation::InsertMutation(surface, group, 0),
        ShadowViewMutation::InsertMutation(group.tag, caption, 0),
        ShadowViewMutation::InsertMutation(group.tag, hidden, 1),
        ShadowViewMutation::InsertMutation(group.tag, count, 2)},
       {}},
      projected);
  auto nodes = skia::semantics(surface, surface);
  skia::detach(surface);
  ASSERT_EQ(nodes.size(), 1u);
  EXPECT_EQ(nodes.front().tag, group.tag);
  EXPECT_EQ(nodes.front().label, "Replies, Three");
}

#ifdef __ANDROID__
TEST_F(SkiaAccessibilityTest, retainedGroupOwnsTextOnEitherSideOfNativeControl) {
  constexpr SurfaceId surface = -165;
  skia::attach(surface, [] {}, {});
  ShadowView group;
  group.surfaceId = surface;
  group.tag = 10;
  group.componentHandle = ViewShadowNode::Handle();
  group.layoutMetrics.frame = {{10, 20}, {100, 100}};
  auto groupProps = std::make_shared<ViewProps>();
  groupProps->accessible = true;
  groupProps->accessibilityLabel = "Group";
  group.props = groupProps;
  auto before = group;
  before.tag = 20;
  before.layoutMetrics.frame = {{2, 4}, {30, 10}};
  auto caption = std::make_shared<ViewProps>();
  caption->accessibilityLabel = "Caption";
  before.props = caption;
  auto after = before;
  after.tag = 40;
  auto control = group;
  control.tag = 30;
  control.componentName = "EmbeddedControl";
  control.componentHandle =
      reinterpret_cast<ComponentHandle>(control.componentName);

  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(group),
        ShadowViewMutation::CreateMutation(before),
        ShadowViewMutation::CreateMutation(control),
        ShadowViewMutation::CreateMutation(after),
        ShadowViewMutation::InsertMutation(surface, group, 0),
        ShadowViewMutation::InsertMutation(group.tag, before, 0),
        ShadowViewMutation::InsertMutation(group.tag, control, 1),
        ShadowViewMutation::InsertMutation(group.tag, after, 2)},
       {}},
      projected);
  auto nodes = skia::semantics(surface, surface, true);
  skia::detach(surface);
  ASSERT_EQ(nodes.size(), 4u);
  EXPECT_EQ(nodes[0].tag, group.tag);
  EXPECT_EQ(nodes[0].flags, skia::NativeChild);
  EXPECT_EQ(nodes[1].tag, before.tag);
  EXPECT_EQ(nodes[1].nativeParent, group.tag);
  EXPECT_EQ(nodes[1].bounds.origin, (Point{12, 24}));
  EXPECT_EQ(nodes[1].parentBounds, before.layoutMetrics.frame);
  EXPECT_EQ(nodes[2].tag, control.tag);
  EXPECT_EQ(nodes[2].flags, skia::NativeChild);
  EXPECT_EQ(nodes[3].tag, after.tag);
  EXPECT_EQ(nodes[3].nativeParent, group.tag);
}
#endif

} // namespace
} // namespace facebook::react
#endif
