/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "AnimationTestsBase.h"

#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/animated/drivers/AnimationDriverUtils.h>
#include <react/renderer/core/ReactRootViewTagGenerator.h>
#include <react/renderer/graphics/Color.h>

namespace facebook::react {

namespace {
class CommitOnlyAnimatedPropsEnabled : public ReactNativeFeatureFlagsDefaults {
 public:
  bool fabricCommitOnlyAnimatedProps() override {
    return true;
  }
};
} // namespace

/**
 * `color` is the one animatable prop a mounted view cannot apply on its own:
 * both platforms paint text from the attributed string its shadow node
 * publishes as component state, so a direct-manipulation write of `color` is
 * dropped. These tests pin the routing that follows from that - `color`
 * batches reach the Fabric commit callback and nothing else - at the layer
 * where the choice is made.
 */
class AnimatedCommitOnlyPropsTests : public AnimationTestsBase {
 protected:
  void TearDown() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }

  void enableCommitOnlyProps() {
    ReactNativeFeatureFlags::dangerouslyReset();
    ReactNativeFeatureFlags::override(
        std::make_unique<CommitOnlyAnimatedPropsEnabled>());
  }

  struct ColorGraph {
    Tag valueTag;
    Tag propsTag;
    Tag viewTag;
  };

  // value -> interpolation(outputType: color) -> style{<styleProp>} -> props
  // -> view, the graph JS builds for
  // `Animated.timing(v).interpolate({outputRange: [colorA, colorB]})`.
  ColorGraph
  buildColorGraph(const char* styleProp, int32_t fromColor, int32_t toColor) {
    const auto valueTag = ++rootTag_;
    nodesManager_->createAnimatedNode(
        valueTag,
        folly::dynamic::object("type", "value")("value", 0)("offset", 0));

    const auto interpolationTag = ++rootTag_;
    nodesManager_->createAnimatedNode(
        interpolationTag,
        folly::dynamic::object("type", "interpolation")("input", valueTag)(
            "inputRange", folly::dynamic::array(0, 1))(
            "outputRange", folly::dynamic::array(fromColor, toColor))(
            "outputType", "color")("extrapolateLeft", "extend")(
            "extrapolateRight", "extend"));
    nodesManager_->connectAnimatedNodes(valueTag, interpolationTag);

    const auto styleTag = ++rootTag_;
    nodesManager_->createAnimatedNode(
        styleTag,
        folly::dynamic::object("type", "style")(
            "style", folly::dynamic::object(styleProp, interpolationTag)));
    nodesManager_->connectAnimatedNodes(interpolationTag, styleTag);

    const auto propsTag = ++rootTag_;
    nodesManager_->createAnimatedNode(
        propsTag,
        folly::dynamic::object("type", "props")(
            "props", folly::dynamic::object("style", styleTag)));
    nodesManager_->connectAnimatedNodes(styleTag, propsTag);

    const auto viewTag = ++rootTag_;
    nodesManager_->connectAnimatedNodeToView(propsTag, viewTag);

    runAnimationFrame(0);
    return ColorGraph{
        .valueTag = valueTag, .propsTag = propsTag, .viewTag = viewTag};
  }

  void startTiming(int animationId, Tag valueTag, double toValue) {
    nodesManager_->startAnimatingNode(
        animationId,
        valueTag,
        folly::dynamic::object("type", "frames")(
            "frames", folly::dynamic::array(0.0f, 0.25f, 0.5f, 0.75f, 1.0f))(
            "toValue", toValue),
        std::nullopt);
  }

  static constexpr int32_t kRed = static_cast<int32_t>(0xffff0000u);
  static constexpr int32_t kBlueHalfAlpha = static_cast<int32_t>(0x800000ffu);

  Tag rootTag_{getNextRootViewTag()};
};

#pragma mark - Nonzero duration

// The case that never worked: during an interpolated color animation every
// intermediate frame used to be written with direct manipulation only, so the
// text kept React's color until the animation finished and the final frame
// forced a commit.
TEST_F(AnimatedCommitOnlyPropsTests, interpolatedColorCommitsEveryFrame) {
  enableCommitOnlyProps();
  initNodesManager();

  const auto graph = buildColorGraph("color", kRed, kBlueHalfAlpha);
  startTiming(1, graph.valueTag, 1.0);

  const double start = 12345;
  // Frame 0 only latches the animation's start time; frames 1..3 are the
  // intermediate frames that used to paint nothing.
  runAnimationFrame(start);
  for (int frame = 1; frame < 4; frame++) {
    resetCommitTracking();
    runAnimationFrame(start + SingleFrameIntervalMs * frame);

    EXPECT_EQ(fabricCommitCount, 1) << "frame " << frame;
    EXPECT_TRUE(hasProp(lastCommittedProps, "color")) << "frame " << frame;
    EXPECT_EQ(lastUpdatedNodeTag, graph.viewTag) << "frame " << frame;

    // and never through a path the text view would drop
    EXPECT_EQ(directUpdateCount, 0) << "frame " << frame;
  }
}

// The final value has to be the exact literal, alpha included, not whatever
// the last interpolated frame happened to land on.
TEST_F(AnimatedCommitOnlyPropsTests, finalFrameCommitsExactColorWithAlpha) {
  enableCommitOnlyProps();
  initNodesManager();

  const auto graph = buildColorGraph("color", kRed, kBlueHalfAlpha);
  startTiming(1, graph.valueTag, 1.0);

  const double start = 12345;
  resetCommitTracking();
  for (int frame = 0; frame <= 6; frame++) {
    runAnimationFrame(start + SingleFrameIntervalMs * frame);
  }

  const auto committed =
      static_cast<Color>(lastCommittedProps["color"].asInt());
  EXPECT_EQ(redFromColor({committed}), 0);
  EXPECT_EQ(greenFromColor({committed}), 0);
  EXPECT_EQ(blueFromColor({committed}), 255);
  EXPECT_EQ(alphaFromColor({committed}), 128);
  EXPECT_EQ(directUpdateCount, 0);
}

#pragma mark - Duration 0 / handlePropEvent

// Duration-0 focus-state changes reach the manager as a props event rather
// than an animation (ViewEventManager::handlePropEvent). They already forced a
// commit; what was missing is that they stopped writing the same value through
// direct manipulation as well.
TEST_F(AnimatedCommitOnlyPropsTests, durationZeroPropEventIsCommitOnly) {
  enableCommitOnlyProps();
  initNodesManager();

  const auto viewTag = ++rootTag_;
  resetCommitTracking();

  nodesManager_->schedulePropsCommit(
      viewTag,
      folly::dynamic::object("color", kRed),
      /* layoutStyleUpdated */ false,
      /* forceFabricCommit */ true);
  nodesManager_->commitProps();

  EXPECT_EQ(fabricCommitCount, 1);
  EXPECT_EQ(lastCommittedProps["color"].asInt(), kRed);
  EXPECT_EQ(directUpdateCount, 0);
}

#pragma mark - Tearing

// A focus state that moves `color` and `backgroundColor` together must land as
// one update. `backgroundColor` is a real view prop on both platforms, so
// before this it went out synchronously by direct manipulation while `color`
// waited for the commit: the background changed a frame or more before the
// text did.
TEST_F(AnimatedCommitOnlyPropsTests, colorAndBackgroundColorShareOnePath) {
  enableCommitOnlyProps();
  initNodesManager();

  const auto viewTag = ++rootTag_;
  resetCommitTracking();

  nodesManager_->schedulePropsCommit(
      viewTag,
      folly::dynamic::object("color", kRed)("backgroundColor", kBlueHalfAlpha),
      /* layoutStyleUpdated */ false,
      /* forceFabricCommit */ false);
  nodesManager_->commitProps();

  EXPECT_EQ(fabricCommitCount, 1);
  EXPECT_TRUE(hasProp(lastCommittedProps, "color"));
  EXPECT_TRUE(hasProp(lastCommittedProps, "backgroundColor"));
  EXPECT_EQ(directUpdateCount, 0)
      << "backgroundColor must not race ahead of color on the direct path";
}

TEST_F(
    AnimatedCommitOnlyPropsTests,
    colorAndOpacityRefreshTheSynchronousMountOverride) {
  enableCommitOnlyProps();
  initNodesManager();

  const auto viewTag = ++rootTag_;
  resetCommitTracking();

  nodesManager_->schedulePropsCommit(
      viewTag,
      folly::dynamic::object("color", kRed)("opacity", 0.8),
      /* layoutStyleUpdated */ false,
      /* forceFabricCommit */ false);
  nodesManager_->commitProps();

  EXPECT_EQ(fabricCommitCount, 1);
  EXPECT_TRUE(hasProp(lastCommittedProps, "color"));
  EXPECT_TRUE(hasProp(lastCommittedProps, "opacity"));
  EXPECT_EQ(directUpdateCount, 1);
  EXPECT_TRUE(hasProp(lastCommittedPropsDirect, "opacity"));
  EXPECT_FALSE(hasProp(lastCommittedPropsDirect, "color"));
}

#pragma mark - No regression for directly manipulable props

// Props the view really can apply keep their synchronous path: `tintColor` on
// an image, `opacity`, `transform`, `backgroundColor` on their own.
TEST_F(AnimatedCommitOnlyPropsTests, directlyManipulablePropsStayDirect) {
  enableCommitOnlyProps();
  initNodesManager();

  for (const auto* prop : {"backgroundColor", "tintColor", "opacity"}) {
    const auto viewTag = ++rootTag_;
    resetCommitTracking();

    nodesManager_->schedulePropsCommit(
        viewTag,
        folly::dynamic::object(prop, 1),
        /* layoutStyleUpdated */ false,
        /* forceFabricCommit */ false);
    nodesManager_->commitProps();

    EXPECT_EQ(directUpdateCount, 1) << prop;
    EXPECT_EQ(fabricCommitCount, 0) << prop;
  }
}

// An interpolated `backgroundColor` animation keeps committing nothing to
// Fabric until it finishes, exactly as before.
TEST_F(AnimatedCommitOnlyPropsTests, backgroundColorAnimationStaysDirect) {
  enableCommitOnlyProps();
  initNodesManager();

  const auto graph = buildColorGraph("backgroundColor", kRed, kBlueHalfAlpha);
  startTiming(1, graph.valueTag, 1.0);

  const double start = 12345;
  runAnimationFrame(start);
  for (int frame = 1; frame < 4; frame++) {
    resetCommitTracking();
    runAnimationFrame(start + SingleFrameIntervalMs * frame);
    EXPECT_EQ(directUpdateCount, 1) << "frame " << frame;
    EXPECT_EQ(fabricCommitCount, 0) << "frame " << frame;
  }
}

#pragma mark - Repeated toggling, cancellation and replacement

// Rapid focus/unfocus: each toggle has to produce its own commit, and the last
// one has to win.
TEST_F(AnimatedCommitOnlyPropsTests, repeatedTogglingCommitsEachValue) {
  enableCommitOnlyProps();
  initNodesManager();

  const auto viewTag = ++rootTag_;

  for (int i = 0; i < 6; i++) {
    const auto color = (i % 2 == 0) ? kRed : kBlueHalfAlpha;
    resetCommitTracking();
    nodesManager_->schedulePropsCommit(
        viewTag,
        folly::dynamic::object("color", color),
        /* layoutStyleUpdated */ false,
        /* forceFabricCommit */ true);
    nodesManager_->commitProps();

    EXPECT_EQ(fabricCommitCount, 1) << "toggle " << i;
    EXPECT_EQ(lastCommittedProps["color"].asInt(), color) << "toggle " << i;
    EXPECT_EQ(directUpdateCount, 0) << "toggle " << i;
  }
}

// Replacing an in-flight animation must not leave the interrupted animation's
// value behind on either path.
TEST_F(AnimatedCommitOnlyPropsTests, replacedAnimationCommitsNewTarget) {
  enableCommitOnlyProps();
  initNodesManager();

  const auto graph = buildColorGraph("color", kRed, kBlueHalfAlpha);

  const double start = 12345;
  startTiming(1, graph.valueTag, 1.0);
  runAnimationFrame(start);
  runAnimationFrame(start + SingleFrameIntervalMs);

  // Interrupt and send it back to the start colour.
  nodesManager_->stopAnimation(1);
  startTiming(2, graph.valueTag, 0.0);

  resetCommitTracking();
  for (int frame = 2; frame <= 8; frame++) {
    runAnimationFrame(start + SingleFrameIntervalMs * frame);
  }

  const auto committed =
      static_cast<Color>(lastCommittedProps["color"].asInt());
  EXPECT_EQ(redFromColor({committed}), 255);
  EXPECT_EQ(alphaFromColor({committed}), 255);
  EXPECT_EQ(directUpdateCount, 0);
}

#pragma mark - Ownership across React renders

// While the props node is connected, the animated value owns `color` and the
// mounting override re-applies it over whatever React committed. Once the node
// disconnects, nothing of the animation is left to win over a later render.
TEST_F(AnimatedCommitOnlyPropsTests, managedPropsReleasedOnDisconnect) {
  enableCommitOnlyProps();
  initNodesManager();

  const auto graph = buildColorGraph("color", kRed, kBlueHalfAlpha);
  startTiming(1, graph.valueTag, 1.0);
  runAnimationFrame(12345);
  runAnimationFrame(12345 + SingleFrameIntervalMs);

  EXPECT_TRUE(nodesManager_->hasManagedProps());
  EXPECT_TRUE(hasProp(nodesManager_->getManagedProps(graph.viewTag), "color"));

  nodesManager_->disconnectAnimatedNodeFromView(graph.propsTag, graph.viewTag);

  EXPECT_TRUE(nodesManager_->getManagedProps(graph.viewTag).isNull())
      << "a disconnected animation must not keep overriding React's color";
}

#pragma mark - Flag off

// With the flag off the routing is byte-for-byte what shipped before.
TEST_F(AnimatedCommitOnlyPropsTests, flagOffKeepsLegacyDualWrite) {
  ReactNativeFeatureFlags::dangerouslyReset();
  initNodesManager();

  const auto viewTag = ++rootTag_;
  resetCommitTracking();

  nodesManager_->schedulePropsCommit(
      viewTag,
      folly::dynamic::object("color", kRed),
      /* layoutStyleUpdated */ false,
      /* forceFabricCommit */ true);
  nodesManager_->commitProps();

  EXPECT_EQ(fabricCommitCount, 1);
  EXPECT_EQ(directUpdateCount, 1);
}

TEST_F(
    AnimatedCommitOnlyPropsTests,
    flagOffLeavesInterpolatedColorUncommitted) {
  ReactNativeFeatureFlags::dangerouslyReset();
  initNodesManager();

  const auto graph = buildColorGraph("color", kRed, kBlueHalfAlpha);
  startTiming(1, graph.valueTag, 1.0);

  const double start = 12345;
  runAnimationFrame(start);
  resetCommitTracking();
  runAnimationFrame(start + SingleFrameIntervalMs);
  runAnimationFrame(start + SingleFrameIntervalMs * 2);

  // This is the bug, pinned: mid-animation frames only ever reached direct
  // manipulation, which a text view drops.
  EXPECT_EQ(fabricCommitCount, 0);
  EXPECT_GT(directUpdateCount, 0);
}

} // namespace facebook::react
