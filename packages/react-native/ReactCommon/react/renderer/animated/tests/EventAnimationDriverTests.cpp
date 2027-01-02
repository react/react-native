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
#include <react/renderer/components/scrollview/ScrollEvent.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include <react/renderer/core/ReactRootViewTagGenerator.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>

namespace facebook::react {

namespace {

// Runs event-driven updates at a timestamp the test sets, like a platform
// whose current time is later than the vsync time of the next frame.
class FakeAnimationBackend : public UIManagerAnimationBackend {
 public:
  AnimationTimestamp pushTimestamp{0};
  AnimationMutations lastPushMutations;

  void onAnimationFrame(AnimationTimestamp /*timestamp*/) override {}
  CallbackId start(const Callback& /*callback*/) override {
    return 0;
  }
  void stop(CallbackId /*callbackId*/) override {}
  void clearRegistry(SurfaceId /*surfaceId*/) override {}
  void clearRegistryOnSurfaceStop(SurfaceId /*surfaceId*/) override {}
  void trigger() override {}
  void pushAnimationMutations(const Callback& callback) override {
    lastPushMutations = callback(pushTimestamp);
  }
  void registerJSInvoker(std::shared_ptr<CallInvoker> /*jsInvoker*/) override {}
};

class AnimatedEventEndOnIdleFrameFlags
    : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableAnimatedEventEndOnIdleFrame() override {
    return true;
  }
};

} // namespace

class EventAnimationDriverTests : public AnimationTestsBase {
 protected:
  static constexpr double kStartTime = 1000;
  static constexpr SurfaceId kSurfaceId = 1;

  std::shared_ptr<FakeAnimationBackend> backend_ =
      std::make_shared<FakeAnimationBackend>();
  Tag tag_{getNextRootViewTag()};
  Tag viewTag_{++tag_};
  Tag scrollValueTag_{++tag_};
  Tag animatedValueTag_{++tag_};
  std::shared_ptr<const ShadowNode> animatedView_;

  // A shared-backend manager with a scroll event mapped to scrollValueTag_ and
  // the given animation running on animatedValueTag_.
  void startSharedBackendAnimation(const folly::dynamic& animationConfig) {
    // Marks this thread as the render thread.
    initNodesManager();
    nodesManager_ = std::make_shared<NativeAnimatedNodesManager>(backend_);

    const folly::dynamic valueNodeConfig =
        folly::dynamic::object("type", "value")("value", 0)("offset", 0);
    nodesManager_->createAnimatedNode(scrollValueTag_, valueNodeConfig);
    nodesManager_->addAnimatedEventToView(
        viewTag_,
        "scroll",
        folly::dynamic::object("animatedValueTag", scrollValueTag_)(
            "nativeEventPath", folly::dynamic::array("contentOffset", "y")));
    nodesManager_->createAnimatedNode(animatedValueTag_, valueNodeConfig);
    nodesManager_->startAnimatingNode(
        1, animatedValueTag_, animationConfig, std::nullopt);
  }

  void TearDown() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }

  // A shared-backend manager with only a scroll event mapped to
  // scrollValueTag_, which drives the opacity of a view on surface
  // kSurfaceId, and no time-based animation.
  void startSharedBackendScrollMapping() {
    initNodesManager();
    nodesManager_ = std::make_shared<NativeAnimatedNodesManager>(backend_);

    const folly::dynamic valueNodeConfig =
        folly::dynamic::object("type", "value")("value", 0)("offset", 0);
    nodesManager_->createAnimatedNode(scrollValueTag_, valueNodeConfig);
    nodesManager_->addAnimatedEventToView(
        viewTag_,
        "scroll",
        folly::dynamic::object("animatedValueTag", scrollValueTag_)(
            "nativeEventPath", folly::dynamic::array("contentOffset", "y")));

    const Tag styleTag = ++tag_;
    nodesManager_->createAnimatedNode(
        styleTag,
        folly::dynamic::object("type", "style")(
            "style", folly::dynamic::object("opacity", scrollValueTag_)));
    nodesManager_->connectAnimatedNodes(scrollValueTag_, styleTag);
    const Tag propsTag = ++tag_;
    nodesManager_->createAnimatedNode(
        propsTag,
        folly::dynamic::object("type", "props")(
            "props", folly::dynamic::object("style", styleTag)));
    nodesManager_->connectAnimatedNodes(styleTag, propsTag);

    const Tag animatedViewTag = ++tag_;
    animatedView_ = simpleComponentBuilder().build(
        Element<ViewShadowNode>().tag(animatedViewTag).surfaceId(kSurfaceId));
    nodesManager_->connectAnimatedNodeToView(propsTag, animatedViewTag);
    nodesManager_->connectAnimatedNodeToShadowNodeFamily(
        propsTag, animatedView_->getFamilyShared());
  }

  // Whether these mutations sync the props to the shadow tree, as the end of
  // an event-driven animation does.
  static bool syncsShadowTree(const AnimationMutations& mutations) {
    return mutations.asyncFlushSurfaces.contains(kSurfaceId);
  }

  AnimationMutations runBackendFrame(double timestamp) {
    return nodesManager_->pullAnimationMutations(AnimationTimestamp{timestamp});
  }

  void dispatchScrollAt(double timestamp, double offsetY) {
    backend_->pushTimestamp = AnimationTimestamp{timestamp};
    auto scrollEvent = std::make_shared<ScrollEvent>();
    scrollEvent->contentOffset = {.x = 0, .y = static_cast<Float>(offsetY)};
    (*nodesManager_->getEventEmitterListener())(
        viewTag_, "scroll", *scrollEvent);
  }

  double animatedValue() {
    return nodesManager_->getValue(animatedValueTag_).value();
  }
};

TEST_F(EventAnimationDriverTests, subscribeToViewEvent) {
  initNodesManager();

  auto tag = getNextRootViewTag();

  auto viewTag = ++tag;
  const auto animatedValueTag = ++tag;
  const auto animatedValueTag2 = ++tag;

  const auto eventName = "scroll";

  const folly::dynamic valueNodeConfig =
      folly::dynamic::object("type", "value")("value", 0)("offset", 0);

  // Call onRender once to initialize thread local
  nodesManager_->onRender();

  {
    nodesManager_->createAnimatedNode(animatedValueTag, valueNodeConfig);

    folly::dynamic eventMapping =
        folly::dynamic::object("animatedValueTag", animatedValueTag)(
            "nativeEventPath", folly::dynamic::array("contentOffset", "y"));
    nodesManager_->addAnimatedEventToView(viewTag, eventName, eventMapping);
  }

  {
    nodesManager_->createAnimatedNode(animatedValueTag2, valueNodeConfig);

    folly::dynamic eventMapping =
        folly::dynamic::object("animatedValueTag", animatedValueTag2)(
            "nativeEventPath", folly::dynamic::array("zoomScale"));
    nodesManager_->addAnimatedEventToView(viewTag, eventName, eventMapping);
  }

  EXPECT_EQ(nodesManager_->getValue(animatedValueTag), 0);
  EXPECT_EQ(nodesManager_->getValue(animatedValueTag2), 0);

  auto scrollEvent = std::make_shared<ScrollEvent>();
  scrollEvent->contentSize = {.width = 1, .height = 2};
  scrollEvent->contentOffset = {.x = 3, .y = 4};
  scrollEvent->contentInset = {.left = 5, .top = 6, .right = 7, .bottom = 8};
  scrollEvent->containerSize = {.width = 9, .height = 10};
  scrollEvent->zoomScale = 11.0f;

  const std::string eventType{eventName};
  const SharedEventPayload payload = scrollEvent;
  (*nodesManager_->getEventEmitterListener())(viewTag, eventName, *scrollEvent);

  EXPECT_EQ(nodesManager_->getValue(animatedValueTag), 4);
  EXPECT_EQ(nodesManager_->getValue(animatedValueTag2), 11);
}

TEST_F(
    EventAnimationDriverTests,
    sharedBackendEventDoesNotStepTimingAnimationAheadOfFrames) {
  startSharedBackendAnimation(
      folly::dynamic::object("type", "frames")(
          "frames", folly::dynamic::array(0.0, 0.25, 0.5, 0.75, 1.0))(
          "toValue", 100));

  runBackendFrame(kStartTime);
  runBackendFrame(kStartTime + SingleFrameIntervalMs);
  const auto valueBeforeEvent = animatedValue();
  EXPECT_GT(valueBeforeEvent, 0);

  // The event is handled later than the next frame's vsync time.
  dispatchScrollAt(kStartTime + SingleFrameIntervalMs * 3, 4);
  EXPECT_EQ(nodesManager_->getValue(scrollValueTag_), 4);
  EXPECT_EQ(animatedValue(), valueBeforeEvent);

  runBackendFrame(kStartTime + SingleFrameIntervalMs * 2);
  EXPECT_GT(animatedValue(), valueBeforeEvent);
}

TEST_F(EventAnimationDriverTests, sharedBackendEventDoesNotEndDecayAnimation) {
  startSharedBackendAnimation(
      folly::dynamic::object("type", "decay")("velocity", 1.0)(
          "deceleration", 0.998)("iterations", 1));

  runBackendFrame(kStartTime);
  runBackendFrame(kStartTime + SingleFrameIntervalMs);
  dispatchScrollAt(kStartTime + SingleFrameIntervalMs * 2, 4);
  runBackendFrame(kStartTime + SingleFrameIntervalMs * 2);
  const auto valueAfterEvent = animatedValue();

  runBackendFrame(kStartTime + SingleFrameIntervalMs * 3);
  EXPECT_GT(animatedValue(), valueAfterEvent);
}

TEST_F(EventAnimationDriverTests, sharedBackendEventAnimationEndsEveryFrame) {
  startSharedBackendScrollMapping();

  // Without the flag, the frame after each scroll event ends the event
  // animation and syncs the props to the shadow tree again, even though the
  // scroll goes on.
  for (int frame = 0; frame < 3; frame++) {
    const double timestamp = kStartTime + SingleFrameIntervalMs * frame;
    dispatchScrollAt(timestamp, 0.1 * (frame + 1));
    EXPECT_EQ(backend_->lastPushMutations.batch.size(), 1);
    EXPECT_TRUE(syncsShadowTree(runBackendFrame(timestamp)));
    EXPECT_FALSE(isEventAnimationInProgress());
  }
}

TEST_F(
    EventAnimationDriverTests,
    sharedBackendEventAnimationEndsOnFrameWithoutEvent) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(
      std::make_unique<AnimatedEventEndOnIdleFrameFlags>());
  startSharedBackendScrollMapping();

  // One event per frame, as during a scroll: each event updates the view and
  // the frames sync nothing.
  for (int frame = 0; frame < 5; frame++) {
    const double timestamp = kStartTime + SingleFrameIntervalMs * frame;
    dispatchScrollAt(timestamp, 0.1 * (frame + 1));
    EXPECT_EQ(backend_->lastPushMutations.batch.size(), 1);
    EXPECT_FALSE(syncsShadowTree(backend_->lastPushMutations));
    const auto mutations = runBackendFrame(timestamp);
    EXPECT_TRUE(mutations.batch.empty());
    EXPECT_TRUE(isEventAnimationInProgress());
  }

  // The first frame without an event ends it and syncs the last value once.
  const auto lastSync = runBackendFrame(kStartTime + SingleFrameIntervalMs * 5);
  EXPECT_FALSE(isEventAnimationInProgress());
  EXPECT_TRUE(syncsShadowTree(lastSync));
  ASSERT_EQ(lastSync.batch.size(), 1);
  EXPECT_EQ(lastSync.batch[0].tag, animatedView_->getTag());

  EXPECT_TRUE(
      runBackendFrame(kStartTime + SingleFrameIntervalMs * 6).batch.empty());

  // A new scroll starts a new event animation.
  dispatchScrollAt(kStartTime + SingleFrameIntervalMs * 7, 0.9);
  EXPECT_TRUE(isEventAnimationInProgress());
  EXPECT_FALSE(
      syncsShadowTree(runBackendFrame(kStartTime + SingleFrameIntervalMs * 7)));
  EXPECT_TRUE(
      syncsShadowTree(runBackendFrame(kStartTime + SingleFrameIntervalMs * 8)));
}

} // namespace facebook::react
