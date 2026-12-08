/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#if defined(__ANDROID__) || \
    defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
#include <react/renderer/components/scrollview/ScrollContentViewShadowNode.h>
#include <react/renderer/components/scrollview/ScrollViewShadowNode.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include <react/renderer/core/EventListener.h>
#include <react/renderer/runtimescheduler/RuntimeScheduler.h>
#include <bit>
#include <chrono>
#include <future>
#include <thread>
#include "SkiaSurfaceTest.h"

namespace facebook::react {
namespace {

using SkiaHitTest = SkiaSurfaceTest;

#ifdef __ANDROID__
TEST_F(SkiaHitTest, transparentAncestorPreservesPresentedTouchTargets) {
  constexpr SurfaceId surface = -71;
  skia::attach(surface, [] {}, {});
  ShadowView underlay;
  underlay.surfaceId = surface;
  underlay.tag = 10;
  underlay.componentHandle = ViewShadowNode::Handle();
  underlay.props = std::make_shared<ViewProps>();
  underlay.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  underlay.layoutMetrics.frame.size = {40, 40};
  auto overlay = underlay;
  overlay.tag = 20;
  auto transparent = std::make_shared<ViewProps>();
  transparent->opacity = 0;
  overlay.props = transparent;
  auto child = underlay;
  child.tag = 30;
  ShadowViewMutationList native;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(underlay),
        ShadowViewMutation::CreateMutation(overlay),
        ShadowViewMutation::CreateMutation(child),
        ShadowViewMutation::InsertMutation(surface, underlay, 0),
        ShadowViewMutation::InsertMutation(surface, overlay, 1),
        ShadowViewMutation::InsertMutation(overlay.tag, child, 0)},
       {}},
      native);
  auto record = [&] {
    skia::HitFrameHandle frame;
    std::vector<int32_t> geometry;
    skia::frame(surface, surface, 1, geometry, frame);
    return frame;
  };
  auto target = [&](const skia::HitFrameHandle& frame) {
    return skia::resolveTouchTarget(surface, surface, {12, 12}, frame).tag;
  };
  auto first = record();
  EXPECT_EQ(target(first), child.tag);
  auto disabled = overlay;
  auto props = std::make_shared<ViewProps>();
  props->opacity = 0;
  props->pointerEvents = PointerEventsMode::None;
  disabled.props = props;
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::UpdateMutation(overlay, disabled, surface)},
       {}},
      native);
  auto second = record();
  EXPECT_EQ(target(first), child.tag);
  EXPECT_EQ(target(second), underlay.tag);
  skia::detach(surface);
}
#endif

TEST_F(SkiaHitTest, removingAPressedTargetOrSurfaceCancelsTheResponderOnce) {
  RuntimeScheduler scheduler([](std::function<void(jsi::Runtime&)>&&) {});
  auto dispatcher = std::make_shared<EventDispatcher>(
      EventQueueProcessor({}, {}, {}, {}),
      std::make_unique<EventBeat>(
          std::make_shared<EventBeat::OwnerBox>(), scheduler),
      [](const StateUpdate&) {},
      std::weak_ptr<EventLogger>{});
  std::vector<std::string> events;
  auto listener = std::make_shared<EventListener>([&](const RawEvent& event) {
    events.push_back(event.type);
    return true;
  });
  dispatcher->addListener(listener);
  constexpr SurfaceId surface = -70;
  skia::attach(surface, [] {}, {});
  ShadowView button;
  button.surfaceId = surface;
  button.tag = 20;
  button.componentHandle = ViewShadowNode::Handle();
  button.props = std::make_shared<ViewProps>();
  button.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, dispatcher);
  button.layoutMetrics.frame = {{0, 0}, {32, 32}};
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(button),
        ShadowViewMutation::InsertMutation(surface, button, 0)},
       {}},
      projected);
  skia::touch(surface, surface, skia::TouchPhase::Start, {8, 8}, {8, 8}, 1);
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::RemoveMutation(surface, button, 0),
        ShadowViewMutation::DeleteMutation(button)},
       {}},
      projected);
  skia::mount(
      {surface,
       3,
       {ShadowViewMutation::CreateMutation(button),
        ShadowViewMutation::InsertMutation(surface, button, 0)},
       {}},
      projected);
  skia::touch(surface, surface, skia::TouchPhase::End, {8, 8}, {8, 8}, 2);
  skia::touch(surface, surface, skia::TouchPhase::Start, {8, 8}, {8, 8}, 3);
  // Replacing the registration also retires the active responder.
  skia::attach(surface, [] {}, {});
  skia::touch(surface, surface, skia::TouchPhase::End, {8, 8}, {8, 8}, 4);
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(button),
        ShadowViewMutation::InsertMutation(surface, button, 0)},
       {}},
      projected);
  skia::touch(surface, surface, skia::TouchPhase::Start, {8, 8}, {8, 8}, 5);
  skia::detach(surface);
  skia::touch(surface, surface, skia::TouchPhase::End, {8, 8}, {8, 8}, 6);
  EXPECT_EQ(
      events,
      (std::vector<std::string>{
          "topTouchStart",
          "topTouchCancel",
          "topTouchStart",
          "topTouchCancel",
          "topTouchStart",
          "topTouchCancel"}));
}

TEST_F(SkiaHitTest, onlyTheHostThatBeganAGestureCanContinueIt) {
  constexpr SurfaceId surface = -84;
  skia::attach(surface, [] {}, {});
  ShadowView outer;
  outer.surfaceId = surface;
  outer.tag = 10;
  outer.componentHandle = ViewShadowNode::Handle();
  outer.props = std::make_shared<ViewProps>();
  outer.eventEmitter = std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  outer.layoutMetrics.frame.size = {32, 32};
  auto host = outer;
  host.tag = 20;
  host.componentName = "EmbeddedHost";
  host.componentHandle = reinterpret_cast<ComponentHandle>(host.componentName);
  host.layoutMetrics.frame.origin.x = 40;
  auto inner = outer;
  inner.tag = 30;
  ShadowViewMutationList projected;
  skia::mount(
      {surface, 1, {ShadowViewMutation::CreateMutation(outer),
                    ShadowViewMutation::CreateMutation(host),
                    ShadowViewMutation::CreateMutation(inner),
                    ShadowViewMutation::InsertMutation(surface, outer, 0),
                    ShadowViewMutation::InsertMutation(surface, host, 1),
                    ShadowViewMutation::InsertMutation(host.tag, inner, 0)}, {}},
      projected);
  using Phase = skia::TouchPhase;
  using Result = skia::TouchResult;
  auto send = [&](Tag target, Phase phase, Point point = {8, 8}) {
    return skia::touch(surface, target, phase, point, point, 1);
  };
  EXPECT_EQ(send(surface, Phase::Start, {200, 200}), Result::Ignored);
  EXPECT_EQ(send(host.tag, Phase::Start), Result::Handled);
  EXPECT_EQ(send(surface, Phase::Start), Result::Ignored);
  EXPECT_EQ(send(surface, Phase::Move), Result::Ignored);
  EXPECT_EQ(send(surface, Phase::Cancel), Result::Ignored);
  EXPECT_EQ(send(host.tag, Phase::End), Result::Handled);
  EXPECT_EQ(send(surface, Phase::Start), Result::Handled);
  EXPECT_EQ(send(host.tag, Phase::End), Result::Ignored);
  EXPECT_EQ(send(surface, Phase::Cancel), Result::Handled);
  skia::detach(surface);
}

TEST_F(SkiaHitTest, touchFollowsRecordedFrameAcrossMounts) {
  constexpr SurfaceId surface = -14;
  skia::attach(surface, [] {}, {});
  ShadowView first;
  first.surfaceId = surface;
  first.tag = 20;
  first.componentHandle = ViewShadowNode::Handle();
  first.props = std::make_shared<ViewProps>();
  first.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  first.layoutMetrics.frame = {{0, 0}, {32, 32}};
  auto second = first;
  second.tag = 30;
  second.layoutMetrics.frame.origin.x = 40;
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(first),
        ShadowViewMutation::CreateMutation(second),
        ShadowViewMutation::InsertMutation(surface, first, 0),
        ShadowViewMutation::InsertMutation(surface, second, 1)},
       {}},
      projected);
  auto target = [&](const skia::HitFrameHandle& frame = {}) {
    auto path = skia::gesturePath(surface, surface, {12, 12}, 1, frame);
    return path.empty() ? 0 : path.front();
  };
  std::vector<int32_t> geometry;
  skia::HitFrameHandle firstFrame, secondFrame;
  skia::frame(surface, surface, 1, geometry, firstFrame);
  EXPECT_EQ(target(), first.tag);
  auto movedFirst = first, movedSecond = second;
  std::swap(
      movedFirst.layoutMetrics.frame.origin,
      movedSecond.layoutMetrics.frame.origin);
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::UpdateMutation(first, movedFirst, surface),
        ShadowViewMutation::UpdateMutation(second, movedSecond, surface)},
       {}},
      projected);
  EXPECT_FALSE(skia::accessibilityFrame(surface, surface).empty());
  EXPECT_EQ(target(), first.tag);
  skia::frame(surface, surface, 1, geometry, secondFrame);
  EXPECT_EQ(target(), second.tag);
  EXPECT_EQ(target(firstFrame), first.tag);
  EXPECT_FALSE(
      skia::sameTouchTarget(
          surface, surface, {12, 12}, 1, firstFrame, secondFrame));
  skia::mount(
      {surface,
       3,
       {ShadowViewMutation::RemoveMutation(surface, movedSecond, 1),
        ShadowViewMutation::DeleteMutation(movedSecond),
        ShadowViewMutation::CreateMutation(movedSecond),
        ShadowViewMutation::InsertMutation(surface, movedSecond, 1)},
       {}},
      projected);
  EXPECT_EQ(target(), 0);
  EXPECT_EQ(
      skia::touch(
          surface, surface, skia::TouchPhase::Start, {12, 12}, {12, 12}, 1),
      skia::TouchResult::Handled);
  skia::HitFrameHandle replacement;
  skia::frame(surface, surface, 1, geometry, replacement);
  // A hit on a recycled instance consumes the touch while its frame is still
  // visible.
  EXPECT_TRUE(
      skia::sameTouchTarget(
          surface, surface, {12, 12}, 1, secondFrame, secondFrame));
  EXPECT_FALSE(
      skia::sameTouchTarget(
          surface, surface, {12, 12}, 1, secondFrame, replacement));
  EXPECT_EQ(target(), second.tag);
  EXPECT_EQ(target(secondFrame), 0);
  EXPECT_EQ(
      skia::resolveTouchTarget(surface, surface, {12, 12}, secondFrame).kind,
      skia::TouchTargetKind::Retired);
  EXPECT_EQ(target(firstFrame), first.tag);
  skia::detach(surface);
  skia::attach(surface, [] {}, {});
  EXPECT_EQ(target(firstFrame), 0);
  skia::detach(surface);
}

TEST_F(SkiaHitTest, retainedFramesKeepScrollCoordinatesAcrossStateUpdates) {
  constexpr SurfaceId surface = -15;
  skia::attach(surface, [] {}, {});
  ShadowView scroll;
  scroll.tag = 10;
  scroll.surfaceId = surface;
  scroll.componentHandle = ScrollViewShadowNode::Handle();
  scroll.props = std::make_shared<ScrollViewProps>();
  scroll.layoutMetrics.frame.size = {40, 32};
  scroll.eventEmitter = std::make_shared<ScrollViewEventEmitter>(
      nullptr, EventDispatcher::Weak{});
  auto state = std::make_shared<ScrollViewState>();
  state->contentBoundingRect.size = {40, 64};
  scroll.state = std::make_shared<ScrollViewShadowNode::ConcreteState>(
      state, ShadowNodeFamily::Weak{});

  ShadowView row;
  row.tag = 20;
  row.surfaceId = surface;
  row.componentHandle = ViewShadowNode::Handle();
  row.props = std::make_shared<ViewProps>();
  row.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  row.layoutMetrics.frame.size = {40, 32};
  auto lower = row;
  lower.tag = 30;
  lower.layoutMetrics.frame.origin.y = 32;
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(scroll),
        ShadowViewMutation::CreateMutation(row),
        ShadowViewMutation::CreateMutation(lower),
        ShadowViewMutation::InsertMutation(surface, scroll, 0),
        ShadowViewMutation::InsertMutation(scroll.tag, row, 0),
        ShadowViewMutation::InsertMutation(scroll.tag, lower, 1)},
       {}},
      projected);
  std::vector<int32_t> geometry;
  skia::HitFrameHandle top, bottom, unchanged;
  const auto original = skia::frame(surface, surface, 1, geometry, top);
  ASSERT_TRUE(skia::scrollTo(surface, scroll.tag, {0, 32}, false, false));
  skia::frame(surface, surface, 1, geometry, bottom);
  auto updated = scroll;
  updated.state = std::make_shared<ScrollViewShadowNode::ConcreteState>(
      state, ShadowNodeFamily::Weak{});
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::UpdateMutation(scroll, updated, surface)},
       {}},
      projected);
  skia::frame(surface, surface, 1, geometry, unchanged);
  EXPECT_EQ(unchanged, bottom);
  auto topPath = skia::gesturePath(surface, surface, {4, 4}, 1, top);
  auto bottomPath = skia::gesturePath(surface, surface, {4, 4}, 1, bottom);
  ASSERT_FALSE(topPath.empty());
  ASSERT_FALSE(bottomPath.empty());
  EXPECT_EQ(topPath.front(), row.tag);
  EXPECT_EQ(bottomPath.front(), lower.tag);
  EXPECT_TRUE(
      skia::sameTouchTarget(surface, surface, {4, 4}, 1, bottom, unchanged));
  EXPECT_FALSE(skia::sameTouchTarget(surface, surface, {4, 4}, 1, top, bottom));

  // Shrinking the content clamps the live offset while the displayed frame
  // can still receive an input event at the old offset.
  auto shorter = std::make_shared<ScrollViewState>(*state);
  shorter->contentBoundingRect.size = {40, 32};
  auto clamped = updated;
  clamped.state = std::make_shared<ScrollViewShadowNode::ConcreteState>(
      shorter, ShadowNodeFamily::Weak{});
  skia::mount(
      {surface,
       3,
       {ShadowViewMutation::UpdateMutation(updated, clamped, surface)},
       {}},
      projected);
  skia::HitFrameHandle current;
  const auto entries = skia::frame(surface, surface, 1, geometry, current);
  EXPECT_EQ(entries.at(4), original.at(4));
  EXPECT_FLOAT_EQ(std::bit_cast<float>(entries.at(10)), 0);
  EXPECT_EQ(
      skia::resolveTouchTarget(surface, surface, {4, 4}, current).tag, row.tag);
  EXPECT_EQ(
      skia::resolveTouchTarget(surface, surface, {4, 4}, bottom).tag,
      lower.tag);
  skia::detach(surface);
}

TEST_F(
    SkiaHitTest,
    percentageTranslationTracksLayoutAcrossFrameHitAndSemantics) {
  constexpr SurfaceId surface = -13;
  skia::attach(surface, [] {}, {});
  ShadowView button;
  button.surfaceId = surface;
  button.tag = 20;
  button.componentHandle = ViewShadowNode::Handle();
  auto props = std::make_shared<ViewProps>();
  props->accessible = true;
  props->accessibilityLabel = "Show replies";
  props->transform.operations.push_back(
      {TransformOperationType::Translate, {50, UnitType::Percent}, {}, {}});
  button.props = props;
  button.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  button.layoutMetrics.frame = {{10, 0}, {40, 20}};
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(button),
        ShadowViewMutation::InsertMutation(surface, button, 0)},
       {}},
      projected);
  auto check = [&](float left, float width) {
    const auto frame = skia::frame(surface, surface);
    ASSERT_GT(frame.size(), 17u);
    EXPECT_EQ(std::bit_cast<float>(frame[17]), left);
    const auto nodes = skia::semantics(surface, surface);
    ASSERT_EQ(nodes.size(), 1u);
    EXPECT_EQ(nodes.front().bounds.origin.x, left);
    EXPECT_EQ(nodes.front().bounds.size.width, width);
    EXPECT_FALSE(skia::hasVirtualTouchTarget(surface, surface, {left - 1, 10}));
    EXPECT_TRUE(
        skia::hasVirtualTouchTarget(surface, surface, {left + width - 1, 10}));
  };
  check(30, 40);
  auto resized = button;
  resized.layoutMetrics.frame.size.width = 80;
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::UpdateMutation(button, resized, surface)},
       {}},
      projected);
  check(50, 80);
  skia::detach(surface);
}

TEST_F(SkiaHitTest, hitSlopUsesLocalCoordinatesAndRespectsParentAndPaintOrder) {
  constexpr SurfaceId surface = -12;
  skia::attach(surface, [] {}, {});
  ShadowView parent;
  parent.surfaceId = surface;
  parent.tag = 10;
  parent.componentHandle = ViewShadowNode::Handle();
  parent.props = std::make_shared<ViewProps>();
  parent.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  parent.layoutMetrics.frame = {{30, 40}, {32, 24}};
  auto button = parent;
  button.tag = 20;
  button.layoutMetrics.frame = {{2, 4}, {12, 12}};
  auto props = std::make_shared<ViewProps>();
  props->hitSlop.left = 8;
  props->hitSlop.right = 8;
  props->hitSlop.top = -2;
  props->yogaStyle.setOverflow(yoga::Overflow::Hidden);
  button.props = props;
  auto sibling = parent;
  sibling.tag = 30;
  sibling.layoutMetrics.frame = {{18, 4}, {10, 12}};
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(parent),
        ShadowViewMutation::CreateMutation(button),
        ShadowViewMutation::CreateMutation(sibling),
        ShadowViewMutation::InsertMutation(surface, parent, 0),
        ShadowViewMutation::InsertMutation(parent.tag, button, 0),
        ShadowViewMutation::InsertMutation(parent.tag, sibling, 1)},
       {}},
      projected);
  auto target = [&](Point point) {
    auto path = skia::gesturePath(surface, surface, point, 1);
    return path.empty() ? 0 : path.front();
  };
  EXPECT_EQ(target({31, 50}), button.tag);
  EXPECT_EQ(target({46, 50}), button.tag);
  EXPECT_EQ(target({49, 50}), sibling.tag);
  EXPECT_EQ(target({35, 45}), parent.tag);
  EXPECT_EQ(target({29, 50}), 0);
  skia::detach(surface);
}

TEST_F(SkiaHitTest, roundedAncestorClipsEmbeddedChildDuringHitTesting) {
  constexpr SurfaceId surface = -2;
  skia::attach(surface, [] {}, {});
  ShadowView background;
  background.tag = 10;
  background.surfaceId = surface;
  background.componentHandle = ViewShadowNode::Handle();
  background.props = std::make_shared<ViewProps>();
  background.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  background.layoutMetrics.frame.size = {100, 100};

  auto overlay = background;
  overlay.tag = 20;
  overlay.layoutMetrics.frame = {{20, 10}, {80, 80}};
  auto props = std::make_shared<ViewProps>();
  props->yogaStyle.setOverflow(yoga::Overflow::Hidden);
  props->borderRadii.topLeft = ValueUnit(32, UnitType::Point);
  props->pointerEvents = PointerEventsMode::BoxNone;
  overlay.props = props;

  auto control = background;
  control.tag = 30;
  control.componentName = "EmbeddedControl";
  control.componentHandle =
      reinterpret_cast<ComponentHandle>(control.componentName);
  control.layoutMetrics.frame.size = {80, 80};
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(background),
        ShadowViewMutation::CreateMutation(overlay),
        ShadowViewMutation::CreateMutation(control),
        ShadowViewMutation::InsertMutation(surface, background, 0),
        ShadowViewMutation::InsertMutation(surface, overlay, 1),
        ShadowViewMutation::InsertMutation(overlay.tag, control, 0)},
       {}},
      projected);
  auto corner = skia::gesturePath(surface, surface, {21, 11}, 1);
  auto center = skia::gesturePath(surface, surface, {60, 50}, 1);
  auto squareCorner = skia::gesturePath(surface, surface, {98, 11}, 1);
  skia::detach(surface);
  ASSERT_FALSE(corner.empty());
  EXPECT_EQ(corner.front(), background.tag);
  // A native hit leaves handling to the platform without a virtual responder.
  EXPECT_TRUE(center.empty());
  EXPECT_TRUE(squareCorner.empty());
}

TEST_F(SkiaHitTest, overlappingNativeAndVirtualSiblingsFollowPaintOrder) {
  constexpr SurfaceId surface = -5;
  skia::attach(surface, [] {}, {});
  ShadowView editor;
  editor.surfaceId = surface;
  editor.tag = 10;
  editor.componentName = "EmbeddedControl";
  editor.componentHandle =
      reinterpret_cast<ComponentHandle>(editor.componentName);
  editor.layoutMetrics.frame = {{5, 3}, {120, 40}};
  editor.props = std::make_shared<ViewProps>();

  auto overlay = editor;
  overlay.tag = 20;
  overlay.componentHandle = ViewShadowNode::Handle();
  overlay.componentName = ViewShadowNode::Name();
  overlay.layoutMetrics.frame = {{80, 5}, {35, 30}};
  overlay.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(editor),
        ShadowViewMutation::CreateMutation(overlay),
        ShadowViewMutation::InsertMutation(surface, editor, 0),
        ShadowViewMutation::InsertMutation(surface, overlay, 1)},
       {}},
      projected);
  std::vector<int32_t> geometry;
  skia::HitFrameHandle original, reordered;
  skia::frame(surface, surface, 2, geometry, original);
  EXPECT_TRUE(
      skia::embeddedTouchTarget(surface, surface, {100, 20}, 2, original)
          .empty());
  const auto native =
      skia::embeddedTouchTarget(surface, surface, {45, 20}, 2, original);
  const auto nativeHit =
      skia::resolveTouchTarget(surface, surface, {45, 20}, original);
  ASSERT_EQ(nativeHit.kind, skia::TouchTargetKind::Embedded);
  EXPECT_EQ(nativeHit.tag, editor.tag);
  EXPECT_EQ(nativeHit.localPoint, (Point{40, 17}));
  EXPECT_EQ(nativeHit.size, editor.layoutMetrics.frame.size);
  EXPECT_EQ(
      skia::resolveTouchTarget(surface, surface, {100, 20}, original).kind,
      skia::TouchTargetKind::Virtual);
  ASSERT_EQ(native.size(), 12);
  EXPECT_EQ(native[0], editor.tag);
  EXPECT_EQ(native[1], 240);
  EXPECT_EQ(native[2], 80);
  const auto covered = skia::gesturePath(surface, surface, {100, 20}, 1);
  EXPECT_TRUE(skia::hasVirtualTouchTarget(surface, surface, {100, 20}));
  EXPECT_FALSE(skia::hasVirtualTouchTarget(surface, surface, {45, 20}));
  const auto exposed = skia::gesturePath(surface, surface, {45, 20}, 1);
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::RemoveMutation(surface, editor, 0),
        ShadowViewMutation::InsertMutation(surface, editor, 1)},
       {}},
      projected);
  skia::frame(surface, surface, reordered);
  EXPECT_TRUE(
      skia::hasVirtualTouchTarget(surface, surface, {100, 20}, original));
  EXPECT_FALSE(
      skia::hasVirtualTouchTarget(surface, surface, {100, 20}, reordered));
  EXPECT_TRUE(
      skia::sameTouchTarget(
          surface, surface, {45, 20}, 2, original, reordered));
  EXPECT_FALSE(
      skia::sameTouchTarget(
          surface, surface, {100, 20}, 2, original, reordered));
  EXPECT_FALSE(skia::hasVirtualTouchTarget(surface, surface, {100, 20}));
  const auto afterReorder = skia::gesturePath(surface, surface, {100, 20}, 1);
  skia::detach(surface);
  ASSERT_FALSE(covered.empty());
  EXPECT_EQ(covered.front(), overlay.tag);
  EXPECT_TRUE(exposed.empty());
  EXPECT_TRUE(afterReorder.empty());
}

TEST_F(
    SkiaHitTest,
    embeddedTargetCoordinatesUseTheRecordedPerspectiveTransform) {
  constexpr SurfaceId surface = -21;
  skia::attach(surface, [] {}, {});
  ShadowView control;
  control.tag = 12;
  control.surfaceId = surface;
  control.componentName = "EmbeddedControl";
  control.componentHandle =
      reinterpret_cast<ComponentHandle>(control.componentName);
  control.layoutMetrics.frame.size = {80, 60};
  auto props = std::make_shared<ViewProps>();
  props->transform.operations.push_back(
      Transform::DefaultTransformOperation(TransformOperationType::Arbitrary));
  props->transform.matrix[3] = 0.01;
  control.props = props;
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(control),
        ShadowViewMutation::InsertMutation(surface, control, 0)},
       {}},
      projected);
  skia::HitFrameHandle frame;
  skia::frame(surface, surface, frame);
  // The local point is 20 points to the right of the center of projection.
  const auto target = skia::resolveTouchTarget(
      surface, surface, {40 + 20.0f / 1.2f, 30}, frame);
  skia::detach(surface);
  ASSERT_EQ(target.kind, skia::TouchTargetKind::Embedded);
  EXPECT_EQ(target.tag, control.tag);
  EXPECT_NEAR(target.localPoint.x, 60, 0.001);
  EXPECT_NEAR(target.localPoint.y, 30, 0.001);
  EXPECT_NE(target.pageToLocal[6], 0);
}

ShadowView makeScrollView(SurfaceId surface, Tag tag, Float extent) {
  ShadowView view;
  view.surfaceId = surface;
  view.tag = tag;
  view.componentHandle = ScrollViewShadowNode::Handle();
  view.props = std::make_shared<ScrollViewProps>();
  view.eventEmitter = std::make_shared<ScrollViewEventEmitter>(
      nullptr, EventDispatcher::Weak{});
  view.layoutMetrics.frame.size = {100, 100};
  auto state = std::make_shared<ScrollViewState>();
  state->contentBoundingRect.size = {100, extent};
  view.state = std::make_shared<ScrollViewShadowNode::ConcreteState>(
      state, ShadowNodeFamily::Weak{});
  return view;
}

TEST_F(SkiaHitTest, scrollListenersCanReadTheCommittedScene) {
  constexpr SurfaceId surface = -85;
  RuntimeScheduler scheduler([](std::function<void(jsi::Runtime&)>&&) {});
  auto dispatcher = std::make_shared<EventDispatcher>(
      EventQueueProcessor({}, {}, {}, {}),
      std::make_unique<EventBeat>(
          std::make_shared<EventBeat::OwnerBox>(), scheduler),
      [](const StateUpdate&) {}, std::weak_ptr<EventLogger>{});
  std::vector<std::future<float>> reads;
  std::vector<Float> offsets;
  std::vector<std::string> events;
  auto listener = std::make_shared<EventListener>([&](const RawEvent& event) {
    events.push_back(event.type);
    if (event.type == "topScroll") {
      offsets.push_back(static_cast<const ScrollEvent&>(*event.eventPayload).contentOffset.y);
      // Bound the wait so a regression fails instead of deadlocking the suite.
      reads.push_back(std::async(std::launch::async, [] {
        return std::bit_cast<float>(skia::accessibilityFrame(surface, surface).at(10));
      }));
      EXPECT_EQ(reads.back().wait_for(std::chrono::seconds(1)), std::future_status::ready);
    }
    return true;
  });
  dispatcher->addListener(listener);
  skia::attach(surface, [] {}, {});
  auto scroll = makeScrollView(surface, 10, 300);
  scroll.eventEmitter = std::make_shared<ScrollViewEventEmitter>(nullptr, dispatcher);
  ShadowViewMutationList projected;
  skia::mount(
      {surface, 1, {ShadowViewMutation::CreateMutation(scroll),
                    ShadowViewMutation::InsertMutation(surface, scroll, 0)}, {}},
      projected);
  EXPECT_TRUE(skia::scrollTo(surface, scroll.tag, {0, 40}, false, false));
  ASSERT_EQ(reads.size(), 1u);
  EXPECT_FLOAT_EQ(reads.front().get(), 40);
  EXPECT_TRUE(skia::scrollTo(surface, scroll.tag, {0, 80}, false, true));
  const auto frame = skia::frame(surface, surface);
  ASSERT_EQ(reads.size(), 2u);
  EXPECT_FLOAT_EQ(reads.back().get(), std::bit_cast<float>(frame.at(10)));
  EXPECT_FLOAT_EQ(offsets.at(0), 40);
  EXPECT_FLOAT_EQ(offsets.at(1), std::bit_cast<float>(frame.at(10)));
  // A command interrupting a fling must end momentum before publishing its own offset.
  skia::touch(surface, surface, skia::TouchPhase::Start, {50, 80}, {50, 80}, 0);
  skia::touch(surface, surface, skia::TouchPhase::Move, {50, 45}, {50, 45}, 8);
  skia::touch(surface, surface, skia::TouchPhase::End, {50, 45}, {50, 45}, 9);
  ASSERT_EQ(events.back(), "topMomentumScrollBegin");
  events.clear();
  EXPECT_TRUE(skia::scrollTo(surface, scroll.tag, {0, 20}, false, false));
  EXPECT_EQ(events, (std::vector<std::string>{"topMomentumScrollEnd", "topScroll"}));
  EXPECT_FLOAT_EQ(reads.back().get(), 20);
  skia::detach(surface);
}

TEST_F(SkiaHitTest, recreatedScrollViewDoesNotInheritAnAnimatedScroll) {
  constexpr SurfaceId surface = -83;
  skia::attach(surface, [] {}, {});
  const auto scroll = makeScrollView(surface, 10, 300);
  ShadowViewMutationList projected;
  skia::mount(
      {surface, 1, {ShadowViewMutation::CreateMutation(scroll),
                    ShadowViewMutation::InsertMutation(surface, scroll, 0)}, {}},
      projected);
  ASSERT_TRUE(skia::scrollTo(surface, scroll.tag, {0, 80}, false, true));
  skia::mount(
      {surface, 2, {ShadowViewMutation::RemoveMutation(surface, scroll, 0),
                    ShadowViewMutation::DeleteMutation(scroll),
                    ShadowViewMutation::CreateMutation(scroll),
                    ShadowViewMutation::InsertMutation(surface, scroll, 0)}, {}},
      projected);
  const auto frame = skia::frame(surface, surface);
  skia::detach(surface);
  ASSERT_EQ(frame.at(2), scroll.tag);
  EXPECT_FLOAT_EQ(std::bit_cast<float>(frame.at(10)), 0);
}

TEST_F(SkiaHitTest, nestedDragPassesOnlyUnconsumedDistanceToParent) {
  constexpr SurfaceId surface = -81;
  skia::attach(surface, [] {}, {});
  auto outer = makeScrollView(surface, 10, 200);
  auto inner = makeScrollView(surface, 20, 110);
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(outer),
        ShadowViewMutation::CreateMutation(inner),
        ShadowViewMutation::InsertMutation(surface, outer, 0),
        ShadowViewMutation::InsertMutation(outer.tag, inner, 0)},
       {}},
      projected);
  auto send = [&](skia::TouchPhase phase, Float y, double time) {
    return skia::touch(surface, surface, phase, {50, y}, {50, y}, time);
  };
  auto checkOffsets = [&](float innerY, float outerY) {
    auto frame = skia::frame(surface, surface);
    const auto innerEntry = 1 + skia::frameEntryWords(frame.at(3));
    ASSERT_EQ(frame.at(2), outer.tag);
    ASSERT_EQ(frame.at(innerEntry + 1), inner.tag);
    EXPECT_FLOAT_EQ(std::bit_cast<float>(frame.at(10)), outerY);
    EXPECT_FLOAT_EQ(std::bit_cast<float>(frame.at(innerEntry + 9)), innerY);
  };
  send(skia::TouchPhase::Start, 80, 0);
  send(skia::TouchPhase::Move, 76, 8);
  checkOffsets(0, 0);
  send(skia::TouchPhase::Move, 50, 16);
  checkOffsets(10, 20);
  send(skia::TouchPhase::Move, 40, 32);
  checkOffsets(10, 30);
  send(skia::TouchPhase::Move, 55, 48);
  checkOffsets(0, 25);
  send(skia::TouchPhase::Cancel, 55, 64);
  checkOffsets(0, 25);
  auto horizontal = inner;
  auto rowProps = std::make_shared<ScrollViewProps>();
  rowProps->yogaStyle.setFlexDirection(yoga::FlexDirection::Row);
  horizontal.props = rowProps;
  auto wide = std::make_shared<ScrollViewState>();
  wide->contentBoundingRect.size = {180, 100};
  horizontal.state = std::make_shared<ScrollViewShadowNode::ConcreteState>(
      wide, ShadowNodeFamily::Weak{});
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::UpdateMutation(inner, horizontal, outer.tag)},
       {}},
      projected);
  checkOffsets(0, 25);
  send(skia::TouchPhase::Start, 60, 80);
  send(skia::TouchPhase::Move, 45, 96);
  checkOffsets(0, 40);
  send(skia::TouchPhase::Cancel, 45, 112);
  send(skia::TouchPhase::Start, 45, 128);
  skia::touch(
      surface, surface, skia::TouchPhase::Move, {30, 44}, {30, 44}, 144);
  auto frame = skia::frame(surface, surface);
  const auto innerEntry = 1 + skia::frameEntryWords(frame.at(3));
  EXPECT_FLOAT_EQ(std::bit_cast<float>(frame.at(innerEntry + 8)), 20);
  checkOffsets(0, 40);
  skia::touch(
      surface, surface, skia::TouchPhase::Cancel, {30, 44}, {30, 44}, 160);
  skia::detach(surface);
}

TEST_F(SkiaHitTest, momentumCrossesNestedEdgeDuringFrameAndAtRelease) {
  constexpr SurfaceId surface = -82;
  for (Float drag : {8.f, 10.f}) {
    skia::attach(surface, [] {}, {});
    auto outer = makeScrollView(surface, 10, 500);
    auto inner = makeScrollView(surface, 20, 110);
    ShadowViewMutationList projected;
    skia::mount(
        {surface,
         1,
         {ShadowViewMutation::CreateMutation(outer),
          ShadowViewMutation::CreateMutation(inner),
          ShadowViewMutation::InsertMutation(surface, outer, 0),
          ShadowViewMutation::InsertMutation(outer.tag, inner, 0)},
         {}},
        projected);
    auto send = [&](skia::TouchPhase phase, Float y, double time) {
      return skia::touch(surface, surface, phase, {50, y}, {50, y}, time);
    };
    send(skia::TouchPhase::Start, 80, 0);
    send(skia::TouchPhase::Move, 80 - drag, 8);
    auto before = skia::frame(surface, surface);
    const auto innerEntry = 1 + skia::frameEntryWords(before.at(3));
    EXPECT_FLOAT_EQ(std::bit_cast<float>(before.at(10)), 0);
    EXPECT_FLOAT_EQ(std::bit_cast<float>(before.at(innerEntry + 9)), drag);
    send(skia::TouchPhase::End, 80 - drag, 9);
    std::this_thread::sleep_for(std::chrono::milliseconds(24));
    auto after = skia::frame(surface, surface);
    EXPECT_FLOAT_EQ(std::bit_cast<float>(after.at(innerEntry + 9)), 10);
    EXPECT_GT(std::bit_cast<float>(after.at(10)), 0);
    skia::detach(surface);
  }
}

TEST_F(SkiaHitTest, embeddedChildLetsItsScrollAncestorTakeOverADrag) {
  constexpr SurfaceId surface = -4;
  skia::attach(surface, [] {}, {});
  ShadowView scroll;
  scroll.tag = 10;
  scroll.surfaceId = surface;
  scroll.componentHandle = ScrollViewShadowNode::Handle();
  scroll.props = std::make_shared<ScrollViewProps>();
  scroll.layoutMetrics.frame.size = {100, 100};
  auto state = std::make_shared<ScrollViewState>();
  state->contentBoundingRect.size = {100, 250};
  scroll.state = std::make_shared<ScrollViewShadowNode::ConcreteState>(
      state, ShadowNodeFamily::Weak{});

  ShadowView content;
  content.tag = 15;
  content.surfaceId = surface;
  content.componentHandle = ScrollContentViewShadowNode::Handle();
  content.props = std::make_shared<ScrollContentViewProps>();
  content.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  content.layoutMetrics.frame.size = {100, 250};

  ShadowView control;
  control.tag = 20;
  control.surfaceId = surface;
  control.componentName = "EmbeddedControl";
  control.componentHandle =
      reinterpret_cast<ComponentHandle>(control.componentName);
  control.props = std::make_shared<ViewProps>();
  control.layoutMetrics.frame.size = {80, 75};
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(scroll),
        ShadowViewMutation::CreateMutation(content),
        ShadowViewMutation::CreateMutation(control),
        ShadowViewMutation::InsertMutation(surface, scroll, 0),
        ShadowViewMutation::InsertMutation(scroll.tag, content, 0),
        ShadowViewMutation::InsertMutation(content.tag, control, 0)},
       {}},
      projected);

  using Phase = skia::TouchPhase;
  using Result = skia::TouchResult;
  auto send = [&](Phase phase, Point point, double time, bool observe = true) {
    return skia::touch(surface, surface, phase, point, point, time, observe);
  };
  // The scroll content container itself must remain a virtual hit. Only the
  // embedded control delegates its down event to the host platform.
  auto path = skia::gesturePath(surface, surface, {90, 90}, 1);
  ASSERT_FALSE(path.empty());
  EXPECT_EQ(path.front(), content.tag);
  skia::HitFrameHandle presented;
  skia::frame(surface, surface, presented);
  auto canPan = [&](Point point, Point translation) {
    return skia::canPanFromEmbeddedView(
        surface, surface, point, translation, presented);
  };
  EXPECT_TRUE(canPan({30, 60}, {0, -20}));
  EXPECT_FALSE(canPan({30, 60}, {0, 20}));
  EXPECT_FALSE(canPan({30, 60}, {20, -4}));
  EXPECT_FALSE(canPan({90, 90}, {0, -20}));
  EXPECT_EQ(send(Phase::Start, {30, 60}, 0, false), Result::Ignored);
  EXPECT_EQ(send(Phase::Move, {30, 30}, 16, false), Result::Ignored);
  send(Phase::End, {30, 30}, 32, false);
  EXPECT_EQ(send(Phase::Start, {30, 60}, 48), Result::EmbeddedScrollCandidate);
  EXPECT_EQ(send(Phase::Move, {31, 59}, 64), Result::Ignored);
  EXPECT_EQ(send(Phase::End, {31, 59}, 80), Result::Ignored);
  EXPECT_EQ(send(Phase::Start, {30, 60}, 96), Result::EmbeddedScrollCandidate);
  EXPECT_EQ(send(Phase::Move, {55, 58}, 112), Result::Ignored);
  send(Phase::Cancel, {55, 58}, 128);
  EXPECT_EQ(send(Phase::Start, {30, 60}, 144), Result::EmbeddedScrollCandidate);
  EXPECT_EQ(send(Phase::Move, {30, 30}, 160), Result::Scrolled);
  send(Phase::Cancel, {30, 30}, 176);

  projected.clear();
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::RemoveMutation(content.tag, control, 0),
        ShadowViewMutation::DeleteMutation(control),
        ShadowViewMutation::CreateMutation(control),
        ShadowViewMutation::InsertMutation(content.tag, control, 0)},
       {}},
      projected);
  EXPECT_FALSE(canPan({30, 60}, {0, -20}));
  skia::detach(surface);
}

} // namespace
} // namespace facebook::react
#endif
