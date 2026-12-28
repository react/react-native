/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <hermes/hermes.h>
#include <jsi/jsi.h>
#include <react/renderer/element/Element.h>
#include <react/renderer/element/testUtils.h>
#include <react/renderer/runtimescheduler/RuntimeScheduler.h>
#include <react/renderer/uimanager/MainThreadPointerEventsProcessor.h>
#include <react/renderer/uimanager/PointerEventsProcessor.h>
#include <react/renderer/uimanager/PointerHoverTracker.h>
#include <react/renderer/uimanager/UIManager.h>

namespace facebook::react {

struct PointerEventTestLogEntry {
  Tag tag;
  std::string eventName;
  PointerEvent payload;
};

using EventLog = std::vector<PointerEventTestLogEntry>;

static inline void listenToAllPointerEvents(ViewProps& props) {
  props.events[ViewEvents::Offset::PointerDown] = true;
  props.events[ViewEvents::Offset::PointerMove] = true;
  props.events[ViewEvents::Offset::PointerUp] = true;
  props.events[ViewEvents::Offset::PointerEnter] = true;
  props.events[ViewEvents::Offset::PointerLeave] = true;
  props.events[ViewEvents::Offset::PointerOver] = true;
  props.events[ViewEvents::Offset::PointerOut] = true;
}

class PointerEventsProcessorTest : public ::testing::Test {
 public:
  PointerEventsProcessorTest() {
    auto contextContainer = std::make_shared<ContextContainer>();

    ComponentDescriptorProviderRegistry componentDescriptorProviderRegistry{};
    auto eventDispatcher = EventDispatcher::Shared{};
    auto componentDescriptorRegistry =
        componentDescriptorProviderRegistry.createComponentDescriptorRegistry(
            ComponentDescriptorParameters{
                .eventDispatcher = eventDispatcher,
                .contextContainer = contextContainer,
                .flavor = nullptr});

    componentDescriptorProviderRegistry.add(
        concreteComponentDescriptorProvider<RootComponentDescriptor>());
    componentDescriptorProviderRegistry.add(
        concreteComponentDescriptorProvider<ViewComponentDescriptor>());

    auto builder = ComponentBuilder{componentDescriptorRegistry};

    // Set up UIManager (with no-op executors since we don't need them for
    // tests)
    RuntimeExecutor runtimeExecutor =
        [](std::function<void(facebook::jsi::Runtime & runtime)>&& callback) {};
    uiManager_ = std::make_unique<UIManager>(runtimeExecutor, contextContainer);
    uiManager_->setComponentDescriptorRegistry(componentDescriptorRegistry);

    // Create a hierarchy of nodes
    /*
     * Test Hierarchy:
     *  ┌────────────────────┐
     *  │ROOT                │
     *  │  ┌───────┬──────┐  │
     *  │  │A      │B     │  │
     *  │  │  ┌────┼────┐ │  │
     *  │  │  │AA  │BB  │ │  │
     *  │  │  │    │    │ │  │
     *  │  │  └────┼────┘ │  │
     *  │  └───────┴──────┘  │
     *  └────────────────────┘
     */
    // clang-format off
    auto elementRoot =
        Element<RootShadowNode>()
          .tag(1)
          .surfaceId(surfaceId_)
          .reference(rootNode_)
          .props([] {
            auto sharedProps = std::make_shared<RootProps>();
            auto &props = *sharedProps;
            listenToAllPointerEvents(props);
            props.layoutConstraints = LayoutConstraints{.minimumSize={.width=0,.height=0}, .maximumSize={.width=500, .height=500}};
            auto &yogaStyle = props.yogaStyle;
            yogaStyle.setDimension(yoga::Dimension::Width, yoga::StyleSizeLength::points(400));
            yogaStyle.setDimension(yoga::Dimension::Height, yoga::StyleSizeLength::points(400));
            yogaStyle.setDisplay(yoga::Display::Flex);
            yogaStyle.setFlexDirection(yoga::FlexDirection::Row);
            yogaStyle.setAlignItems(yoga::Align::Center);
            yogaStyle.setJustifyContent(yoga::Justify::Center);
            return sharedProps;
          })
          .children({
            Element<ViewShadowNode>()
              .tag(2)
              .surfaceId(surfaceId_)
              .reference(nodeA_)
              .props([] {
                auto sharedProps = std::make_shared<ViewProps>();
                auto &props = *sharedProps;
                listenToAllPointerEvents(props);
                props.events[ViewEvents::Offset::PointerEnterCapture] = true;
                props.events[ViewEvents::Offset::PointerLeaveCapture] = true;
                auto &yogaStyle = props.yogaStyle;
                yogaStyle.setDisplay(yoga::Display::Flex);
                yogaStyle.setFlexDirection(yoga::FlexDirection::Column);
                yogaStyle.setAlignItems(yoga::Align::FlexEnd);
                yogaStyle.setJustifyContent(yoga::Justify::Center);
                yogaStyle.setDimension(yoga::Dimension::Width, yoga::StyleSizeLength::points(150));
                yogaStyle.setDimension(yoga::Dimension::Height, yoga::StyleSizeLength::points(300));
                return sharedProps;
              })
              .children({
                Element<ViewShadowNode>()
                  .tag(3)
                  .surfaceId(surfaceId_)
                  .reference(nodeAA_)
                  .props([] {
                    auto sharedProps = std::make_shared<ViewProps>();
                    auto &props = *sharedProps;
                    listenToAllPointerEvents(props);
                    props.events[ViewEvents::Offset::PointerEnter] = false;
                    props.events[ViewEvents::Offset::PointerLeave] = false;
                    auto &yogaStyle = props.yogaStyle;
                    yogaStyle.setDimension(yoga::Dimension::Width, yoga::StyleSizeLength::points(100));
                    yogaStyle.setDimension(yoga::Dimension::Height, yoga::StyleSizeLength::points(200));
                    return sharedProps;
                  })
              }),
            Element<ViewShadowNode>()
              .tag(4)
              .surfaceId(surfaceId_)
              .reference(nodeB_)
              .props([] {
                auto sharedProps = std::make_shared<ViewProps>();
                auto &props = *sharedProps;
                listenToAllPointerEvents(props);
                auto &yogaStyle = props.yogaStyle;
                yogaStyle.setDisplay(yoga::Display::Flex);
                yogaStyle.setFlexDirection(yoga::FlexDirection::Column);
                yogaStyle.setAlignItems(yoga::Align::FlexStart);
                yogaStyle.setJustifyContent(yoga::Justify::Center);
                yogaStyle.setDimension(yoga::Dimension::Width, yoga::StyleSizeLength::points(150));
                yogaStyle.setDimension(yoga::Dimension::Height, yoga::StyleSizeLength::points(300));
                return sharedProps;
              })
              .children({
                Element<ViewShadowNode>()
                  .tag(5)
                  .surfaceId(surfaceId_)
                  .reference(nodeBB_)
                  .props([] {
                    auto sharedProps = std::make_shared<ViewProps>();
                    auto &props = *sharedProps;
                    listenToAllPointerEvents(props);
                    auto &yogaStyle = props.yogaStyle;
                    yogaStyle.setDimension(yoga::Dimension::Width, yoga::StyleSizeLength::points(100));
                    yogaStyle.setDimension(yoga::Dimension::Height, yoga::StyleSizeLength::points(200));
                    return sharedProps;
                  })
              })
          })
          .finalize([](RootShadowNode &shadowNode) {
            shadowNode.layoutIfNeeded();
            shadowNode.sealRecursive();
          });
    // clang-format on

    // Build the node heirarchy
    builder.build(elementRoot);

    // Initialize shadow tree
    auto layoutConstraints = LayoutConstraints{};
    auto layoutContext = LayoutContext{};
    auto shadowTree = std::make_unique<ShadowTree>(
        surfaceId_,
        layoutConstraints,
        layoutContext,
        *uiManager_,
        *contextContainer);
    shadowTree->commit(
        [this](const RootShadowNode& /*oldRootShadowNode*/) {
          return std::static_pointer_cast<RootShadowNode>(this->rootNode_);
        },
        {true});

    // Start the surface in UIManager
    uiManager_->startSurface(
        std::move(shadowTree),
        "test",
        folly::dynamic::object,
        DisplayMode::Visible);
  }

  void TearDown() override {
    uiManager_->stopSurface(surfaceId_);
  }

  EventLog dispatchPointerEvent(
      const std::shared_ptr<const ShadowNode>& target,
      const std::string& eventName,
      const PointerEvent& eventPayload) {
    EventLog eventLog;
    auto dispatchCallback = [&eventLog](
                                const ShadowNode& targetNode,
                                const std::string& type,
                                ReactEventPriority /*priority*/,
                                const EventPayload& eventPayload) {
      eventLog.push_back({
          .tag = targetNode.getTag(),
          .eventName = type,
          .payload = static_cast<const PointerEvent&>(eventPayload),
      });
    };
    processor_.interceptPointerEvent(
        target,
        eventName,
        ReactEventPriority::Default,
        eventPayload,
        dispatchCallback,
        *uiManager_);
    return eventLog;
  }

  SurfaceId surfaceId_{0};

  std::shared_ptr<RootShadowNode> rootNode_;
  std::shared_ptr<ViewShadowNode> nodeA_;
  std::shared_ptr<ViewShadowNode> nodeAA_;
  std::shared_ptr<ViewShadowNode> nodeB_;
  std::shared_ptr<ViewShadowNode> nodeBB_;

  PointerEventsProcessor processor_;
  std::unique_ptr<UIManager> uiManager_;
  std::unique_ptr<jsi::Runtime> runtime_;
};

class ManualPointerEventBeat final : public EventBeat {
 public:
  using EventBeat::EventBeat;

  void flush(jsi::Runtime& runtime) {
    beatCallback_(runtime);
  }
};

TEST_F(PointerEventsProcessorTest, uniqueMovesWithoutNativePreprocessing) {
  RuntimeScheduler runtimeScheduler([](auto&&) {});
  const StatePipe statePipe = [](const StateUpdate&) {};
  auto beat = std::make_unique<ManualPointerEventBeat>(
      std::make_shared<EventBeat::OwnerBox>(), runtimeScheduler);
  auto& manualBeat = *beat;
  std::vector<int> moves;
  EventDispatcher dispatcher(
      EventQueueProcessor(
          [&](jsi::Runtime&,
              EventTarget*,
              const std::string&,
              ReactEventPriority,
              const EventPayload& payload,
              HighResTimeStamp) {
            moves.push_back(static_cast<const PointerEvent&>(payload).detail);
          },
          [](jsi::Runtime&) {},
          statePipe,
          {}),
      std::move(beat),
      statePipe,
      {});
  dispatcher.addListener(
      std::make_shared<EventListener>([](const RawEvent& event) {
        EXPECT_FALSE(event.isUnique);
        return static_cast<const PointerEvent&>(*event.eventPayload).detail ==
            3;
      }));

  for (int detail : {1, 2, 3}) {
    auto pointer = std::make_shared<PointerEvent>();
    pointer->detail = detail;
    dispatcher.dispatchUniqueEvent(
        RawEvent{
            "topPointerMove", pointer, nullptr, nodeA_->getFamilyShared()});
  }

  auto runtime = hermes::makeHermesRuntime();
  manualBeat.flush(*runtime);
  EXPECT_EQ(moves, std::vector{2});
}

TEST_F(PointerEventsProcessorTest, nativeHoverCarriesBoundariesInQueueOrder) {
  RuntimeScheduler runtimeScheduler([](auto&&) {});
  const StatePipe statePipe = [](const StateUpdate&) {};
  auto beat = std::make_unique<ManualPointerEventBeat>(
      std::make_shared<EventBeat::OwnerBox>(), runtimeScheduler);
  auto& manualBeat = *beat;
  std::vector<std::pair<std::string, Tag>> jsEvents;
  std::vector<int> moveDetails;
  EventDispatcher dispatcher(
      EventQueueProcessor(
          [&](jsi::Runtime&,
              EventTarget*,
              const std::string& type,
              ReactEventPriority,
              const EventPayload& payload,
              HighResTimeStamp) {
            const auto& pointer = static_cast<const PointerEvent&>(payload);
            EXPECT_TRUE(pointer.nativeHover);
            for (const auto& entry :
                 dispatchPointerEvent(nullptr, type, pointer)) {
              jsEvents.emplace_back(entry.eventName, entry.tag);
              if (entry.eventName == "topPointerMove") {
                moveDetails.push_back(entry.payload.detail);
              }
            }
          },
          [](jsi::Runtime&) {},
          statePipe,
          {}),
      std::move(beat),
      statePipe,
      {},
      [processor = MainThreadPointerEventsProcessor{
           [this](SurfaceId) { return rootNode_; }}](RawEvent& event) mutable {
        return processor.interceptPointerEvent(event);
      });

  std::vector<std::pair<std::string, Tag>> nativeEvents;
  dispatcher.addListener(
      std::make_shared<EventListener>([&](const RawEvent& event) {
        if (auto family = event.shadowNodeFamily.lock()) {
          nativeEvents.emplace_back(event.type, family->getTag());
        }
        if (event.type == "topPointerMove") {
          const auto& pointer =
              static_cast<const PointerEvent&>(*event.eventPayload);
          return pointer.detail == 1 || pointer.detail == 6;
        }
        return false;
      }));

  auto move = [&](const ShadowNode& node, int detail) {
    auto pointer = std::make_shared<PointerEvent>();
    pointer->pointerType = "mouse";
    pointer->detail = detail;
    dispatcher.dispatchUniqueEvent(
        RawEvent{"topPointerMove", pointer, nullptr, node.getFamilyShared()});
  };
  move(*nodeA_, 1);
  move(*nodeAA_, 2);
  move(*nodeBB_, 3);
  move(*nodeBB_, 4);
  move(*nodeBB_, 5);
  // Both the first (boundary) and last (unchanged) move are handled by the
  // native listener. Only the boundary carrier still reaches JS.
  move(*nodeBB_, 6);
  auto exit = std::make_shared<PointerEvent>();
  exit->pointerType = "mouse";
  dispatcher.dispatchEvent(
      RawEvent{"topPointerLeave", exit, nullptr, rootNode_->getFamilyShared()});

  const decltype(nativeEvents) expectedNative{
      {"topPointerEnter", 2},
      {"topPointerMove", 2},
      {"topPointerEnter", 3},
      {"topPointerMove", 3},
      {"topPointerLeave", 3},
      {"topPointerLeave", 2},
      {"topPointerEnter", 4},
      {"topPointerEnter", 5},
      {"topPointerMove", 5},
      {"topPointerMove", 5},
      {"topPointerMove", 5},
      {"topPointerMove", 5},
      {"topPointerLeave", 5},
      {"topPointerLeave", 4},
  };
  EXPECT_EQ(nativeEvents, expectedNative);
  EXPECT_TRUE(jsEvents.empty());

  auto runtime = hermes::makeHermesRuntime();
  manualBeat.flush(*runtime);

  // AA has no enter listener of its own: A's capture listener must still get
  // the entry into AA even though A was already hovered.
  const decltype(jsEvents) expectedJS{
      {"topPointerOver", 2},
      {"topPointerEnter", 2},
      {"topPointerMove", 2},
      {"topPointerOut", 2},
      {"topPointerOver", 3},
      {"topPointerEnter", 3},
      {"topPointerMove", 3},
      {"topPointerOut", 3},
      {"topPointerLeave", 3},
      {"topPointerLeave", 2},
      {"topPointerOver", 5},
      {"topPointerEnter", 4},
      {"topPointerEnter", 5},
      {"topPointerMove", 5},
      {"topPointerMove", 5},
      {"topPointerOut", 5},
      {"topPointerLeave", 5},
      {"topPointerLeave", 4},
  };
  EXPECT_EQ(jsEvents, expectedJS);
  EXPECT_EQ(moveDetails, (std::vector{1, 2, 3, 5}));
}

TEST_F(
    PointerEventsProcessorTest,
    nativeHoverHandsPressAndCaptureToJSUntilExit) {
  MainThreadPointerEventsProcessor mainThreadProcessor{
      [this](SurfaceId) { return rootNode_; }};
  using OriginalEventPolicy = EventDispatcher::OriginalEventPolicy;
  auto derive = [&](const char* type,
                    const std::shared_ptr<const ShadowNode>& target,
                    int buttons = 0,
                    OriginalEventPolicy expectedPolicy =
                        OriginalEventPolicy::NativeCanConsume) {
    auto pointer = std::make_shared<PointerEvent>();
    pointer->pointerType = "pen";
    pointer->buttons = buttons;
    RawEvent raw{
        type,
        pointer,
        nullptr,
        target ? target->getFamilyShared()
               : std::shared_ptr<const ShadowNodeFamily>{}};
    raw.isUnique = raw.type == "topPointerMove";
    auto result = mainThreadProcessor.interceptPointerEvent(raw);
    EXPECT_EQ(result.originalEventPolicy, expectedPolicy) << type;
    return std::make_pair(std::move(raw), result.events.size());
  };

  // Queue the physical sequence before JS sees down or requests capture.
  auto [hover, hoverCount] =
      derive("topPointerMove", nodeA_, 0, OriginalEventPolicy::NativeAndJS);
  auto [down, downCount] = derive("topPointerDown", nodeA_, 1);
  auto [drag, dragCount] = derive("topPointerMove", nodeB_);
  auto [pressedExit, pressedExitCount] =
      derive("topPointerLeave", nullptr, 0, OriginalEventPolicy::JSOnly);
  auto [pressedReentry, pressedReentryCount] = derive("topPointerMove", nodeB_);
  auto [up, upCount] =
      derive("topPointerUp", nodeB_, 0, OriginalEventPolicy::NativeAndJS);
  auto [releasedMove, releasedMoveCount] = derive("topPointerMove", nodeB_);
  auto [releasedExit, releasedExitCount] =
      derive("topPointerLeave", nullptr, 0, OriginalEventPolicy::JSOnly);
  auto [hoverAgain, hoverAgainCount] =
      derive("topPointerMove", nodeB_, 0, OriginalEventPolicy::NativeAndJS);

  EXPECT_EQ(hoverCount, 1);
  EXPECT_EQ(
      downCount + dragCount + pressedExitCount + pressedReentryCount + upCount +
          releasedMoveCount + releasedExitCount,
      0);
  EXPECT_EQ(hoverAgainCount, 1);
  EXPECT_FALSE(drag.isUnique);
  EXPECT_FALSE(pressedReentry.isUnique);
  EXPECT_FALSE(releasedMove.isUnique);

  auto deliver = [&](const RawEvent& raw,
                     const std::shared_ptr<const ShadowNode>& target) {
    return dispatchPointerEvent(
        target, raw.type, static_cast<const PointerEvent&>(*raw.eventPayload));
  };
  deliver(hover, nodeA_);
  deliver(down, nodeA_);
  processor_.setPointerCapture(0, nodeA_);
  auto captured = deliver(drag, nodeB_);
  ASSERT_EQ(captured.size(), 2);
  EXPECT_EQ(captured[0].eventName, "topGotPointerCapture");
  EXPECT_EQ(captured[1].eventName, "topPointerMove");
  EXPECT_EQ(captured[1].tag, nodeA_->getTag());
  deliver(pressedExit, nullptr);
  deliver(pressedReentry, nodeB_);
  // The physical target B unmounted between enqueue and JS delivery.
  auto release = deliver(up, nullptr);
  ASSERT_EQ(release.size(), 2);
  EXPECT_EQ(release[0].eventName, "topPointerUp");
  EXPECT_EQ(release[0].tag, nodeA_->getTag());
  EXPECT_EQ(release[1].eventName, "topLostPointerCapture");
  auto released = deliver(releasedMove, nodeB_);
  ASSERT_FALSE(released.empty());
  EXPECT_EQ(released.back().eventName, "topPointerMove");
  EXPECT_EQ(released.back().tag, nodeB_->getTag());
  auto exit = deliver(releasedExit, nullptr);
  ASSERT_FALSE(exit.empty());
  EXPECT_EQ(exit.front().eventName, "topPointerOut");
  auto resumed = deliver(hoverAgain, nodeB_);
  ASSERT_EQ(resumed.size(), 3);
  EXPECT_EQ(resumed[0].eventName, "topPointerOver");
  EXPECT_EQ(resumed[1].eventName, "topPointerEnter");
  EXPECT_EQ(resumed[1].tag, nodeB_->getTag());

  auto [nextDown, nextDownCount] = derive("topPointerDown", nodeB_, 1);
  auto [cancel, cancelCount] =
      derive("topPointerCancel", nullptr, 0, OriginalEventPolicy::NativeAndJS);
  auto [afterCancel, afterCancelCount] =
      derive("topPointerMove", nodeB_, 0, OriginalEventPolicy::NativeAndJS);
  EXPECT_EQ(nextDownCount + cancelCount, 0);
  EXPECT_EQ(afterCancelCount, 1);
  deliver(nextDown, nodeB_);
  processor_.setPointerCapture(0, nodeB_);
  auto cancelled = deliver(cancel, nullptr);
  ASSERT_GE(cancelled.size(), 3);
  EXPECT_EQ(cancelled[0].eventName, "topGotPointerCapture");
  EXPECT_EQ(cancelled[1].eventName, "topPointerCancel");
  EXPECT_EQ(cancelled[1].tag, nodeB_->getTag());
  EXPECT_EQ(cancelled.back().eventName, "topLostPointerCapture");
  auto resumedAfterCancel = deliver(afterCancel, nodeB_);
  ASSERT_EQ(resumedAfterCancel.size(), 3);
  EXPECT_EQ(resumedAfterCancel[0].eventName, "topPointerOver");
  EXPECT_EQ(resumedAfterCancel[1].eventName, "topPointerEnter");
}

TEST_F(PointerEventsProcessorTest, ancestorCaptureAcrossNativeAndJSBoundaries) {
  MainThreadPointerEventsProcessor mainThreadProcessor{
      [this](SurfaceId) { return rootNode_; }};
  auto boundaries = [&](int pointerId, bool preprocess, bool press) {
    auto deliver = [&](const std::shared_ptr<const ShadowNode>& target,
                       const char* type,
                       int buttons = 0) {
      auto pointer = std::make_shared<PointerEvent>();
      pointer->pointerId = pointerId;
      pointer->pointerType = "pen";
      pointer->buttons = buttons;
      RawEvent raw{type, pointer, nullptr, target->getFamilyShared()};
      if (preprocess) {
        mainThreadProcessor.interceptPointerEvent(raw);
      }
      return dispatchPointerEvent(
          target,
          raw.type,
          static_cast<const PointerEvent&>(*raw.eventPayload));
    };

    deliver(nodeA_, "topPointerMove");
    if (press) {
      deliver(nodeA_, "topPointerDown", 1);
    }
    std::vector<std::string> result;
    for (const auto& entry : deliver(nodeAA_, "topPointerMove")) {
      if (entry.tag == nodeAA_->getTag() &&
          entry.eventName == "topPointerEnter") {
        result.push_back(entry.eventName);
      }
    }
    for (const auto& entry : deliver(nodeA_, "topPointerMove")) {
      if (entry.tag == nodeAA_->getTag() &&
          entry.eventName == "topPointerLeave") {
        result.push_back(entry.eventName);
      }
    }
    return result;
  };

  // AA has no listeners. A's capture listener is on the common path for both
  // transitions, so it needs AA's enter and leave on either derivation path.
  const std::vector<std::string> expected{"topPointerEnter", "topPointerLeave"};
  EXPECT_EQ(boundaries(1, true, false), expected);
  EXPECT_EQ(boundaries(2, true, true), expected);
  EXPECT_TRUE(boundaries(3, false, true).empty());
}

TEST_F(PointerEventsProcessorTest, targetlessPointerUpThroughRetainedEmitter) {
  MainThreadPointerEventsProcessor mainThreadProcessor{
      [this](SurfaceId) { return rootNode_; }};
  RuntimeScheduler runtimeScheduler([](auto&&) {});
  const StatePipe statePipe = [](const StateUpdate&) {};
  auto beat = std::make_unique<ManualPointerEventBeat>(
      std::make_shared<EventBeat::OwnerBox>(), runtimeScheduler);
  auto& manualBeat = *beat;
  std::vector<Tag> upTargets;
  std::vector<std::string> captureEvents;
  auto dispatcher = std::make_shared<EventDispatcher>(
      EventQueueProcessor(
          [&](jsi::Runtime&,
              EventTarget* target,
              const std::string& type,
              ReactEventPriority,
              const EventPayload& payload,
              HighResTimeStamp) {
            EXPECT_EQ(target, nullptr);
            const auto& pointer = static_cast<const PointerEvent&>(payload);
            ASSERT_TRUE(pointer.nativeHover);
            for (const auto& entry :
                 dispatchPointerEvent(nullptr, type, pointer)) {
              if (entry.eventName == "topPointerUp") {
                upTargets.push_back(entry.tag);
              }
              if (pointer.pointerId == 1 &&
                  (entry.eventName == "topPointerUp" ||
                   entry.eventName == "topLostPointerCapture")) {
                captureEvents.push_back(entry.eventName);
              }
            }
          },
          [](jsi::Runtime&) {},
          statePipe,
          std::weak_ptr<EventLogger>{}),
      std::move(beat),
      statePipe,
      std::weak_ptr<EventLogger>{},
      [&](RawEvent& event) {
        return mainThreadProcessor.interceptPointerEvent(event);
      });
  dispatcher->addListener(
      std::make_shared<EventListener>([](const RawEvent& event) {
        ADD_FAILURE() << "Unexpected native notification: " << event.type;
        return false;
      }));

  TouchEventEmitter emitter(
      std::make_shared<EventTarget>(nullptr, surfaceId_), dispatcher);
  emitter.setShadowNodeFamily(nodeB_->getFamilyShared());
  auto runtime = hermes::makeHermesRuntime();
  for (int pointerId : {1, 2}) {
    PointerEvent pointer{};
    pointer.pointerType = "mouse";
    pointer.pointerId = pointerId;
    pointer.buttons = 1;
    RawEvent down{
        "topPointerDown",
        std::make_shared<PointerEvent>(pointer),
        nullptr,
        nodeA_->getFamilyShared()};
    mainThreadProcessor.interceptPointerEvent(down);
    dispatchPointerEvent(
        nodeA_,
        down.type,
        static_cast<const PointerEvent&>(*down.eventPayload));
    if (pointerId == 1) {
      processor_.setPointerCapture(pointerId, nodeA_);
    }

    pointer.buttons = 0;
    pointer.isTargetlessPointerEnd = true;
    emitter.onPointerUp(pointer);
    manualBeat.flush(*runtime);
    EXPECT_FALSE(processor_.hasPointerCapture(pointerId, nodeA_.get()));

    pointer.isTargetlessPointerEnd = false;
    RawEvent move{
        "topPointerMove",
        std::make_shared<PointerEvent>(pointer),
        nullptr,
        nodeB_->getFamilyShared()};
    EXPECT_EQ(mainThreadProcessor.interceptPointerEvent(move).events.size(), 1);
  }

  EXPECT_EQ(upTargets, std::vector{nodeA_->getTag()});
  EXPECT_EQ(
      captureEvents,
      (std::vector<std::string>{"topPointerUp", "topLostPointerCapture"}));
}

TEST_F(PointerEventsProcessorTest, captureTargetRemovedBeforePointerUp) {
  PointerEvent event{};
  event.buttons = 1;
  dispatchPointerEvent(nodeA_, "topPointerDown", event);
  processor_.setPointerCapture(event.pointerId, nodeA_);
  dispatchPointerEvent(nodeA_, "topPointerMove", event);

  // Keep the old node alive while removing it from the current tree.
  uiManager_->getShadowTreeRegistry().visit(
      surfaceId_, [](const ShadowTree& tree) {
        tree.commit(
            [](const RootShadowNode& root) {
              return std::static_pointer_cast<RootShadowNode>(
                  root.ShadowNode::clone({
                      .children = ShadowNode::emptySharedShadowNodeSharedList(),
                  }));
            },
            {true});
      });
  ASSERT_FALSE(uiManager_->getNewestCloneOfShadowNode(*nodeA_));

  event.buttons = 0;
  auto release = dispatchPointerEvent(nullptr, "topPointerUp", event);
  for (const auto& entry : release) {
    EXPECT_NE(entry.tag, nodeA_->getTag());
  }
  EXPECT_FALSE(processor_.hasPointerCapture(event.pointerId, nodeA_.get()));
}

TEST_F(PointerEventsProcessorTest, moveAcross) {
  auto eventPayload = PointerEvent{};
  eventPayload.pointerId = 1;

  // First move event inside nodeAA
  auto firstMoveLog =
      dispatchPointerEvent(nodeAA_, "topPointerMove", eventPayload);

  EXPECT_EQ(firstMoveLog.size(), 5);

  EXPECT_EQ(firstMoveLog[0].tag, nodeAA_->getTag());
  EXPECT_EQ(firstMoveLog[0].eventName, "topPointerOver");

  EXPECT_EQ(firstMoveLog[1].tag, rootNode_->getTag());
  EXPECT_EQ(firstMoveLog[1].eventName, "topPointerEnter");

  EXPECT_EQ(firstMoveLog[2].tag, nodeA_->getTag());
  EXPECT_EQ(firstMoveLog[2].eventName, "topPointerEnter");

  EXPECT_EQ(firstMoveLog[3].tag, nodeAA_->getTag());
  EXPECT_EQ(firstMoveLog[3].eventName, "topPointerEnter");

  EXPECT_EQ(firstMoveLog[4].tag, nodeAA_->getTag());
  EXPECT_EQ(firstMoveLog[4].eventName, "topPointerMove");

  // Second move event inside nodeBB
  auto secondMoveLog =
      dispatchPointerEvent(nodeBB_, "topPointerMove", eventPayload);

  EXPECT_EQ(secondMoveLog.size(), 7);

  EXPECT_EQ(secondMoveLog[0].tag, nodeAA_->getTag());
  EXPECT_EQ(secondMoveLog[0].eventName, "topPointerOut");

  EXPECT_EQ(secondMoveLog[1].tag, nodeAA_->getTag());
  EXPECT_EQ(secondMoveLog[1].eventName, "topPointerLeave");

  EXPECT_EQ(secondMoveLog[2].tag, nodeA_->getTag());
  EXPECT_EQ(secondMoveLog[2].eventName, "topPointerLeave");

  EXPECT_EQ(secondMoveLog[3].tag, nodeBB_->getTag());
  EXPECT_EQ(secondMoveLog[3].eventName, "topPointerOver");

  EXPECT_EQ(secondMoveLog[4].tag, nodeB_->getTag());
  EXPECT_EQ(secondMoveLog[4].eventName, "topPointerEnter");

  EXPECT_EQ(secondMoveLog[5].tag, nodeBB_->getTag());
  EXPECT_EQ(secondMoveLog[5].eventName, "topPointerEnter");

  EXPECT_EQ(secondMoveLog[6].tag, nodeBB_->getTag());
  EXPECT_EQ(secondMoveLog[6].eventName, "topPointerMove");

  // Third move event also inside nodeBB (should be no derivative events
  // emitted)
  auto thirdMoveLog =
      dispatchPointerEvent(nodeBB_, "topPointerMove", eventPayload);

  EXPECT_EQ(thirdMoveLog.size(), 1);

  EXPECT_EQ(thirdMoveLog[0].tag, nodeBB_->getTag());
  EXPECT_EQ(thirdMoveLog[0].eventName, "topPointerMove");

  // Last event emulates an event reporting that the pointer has left the root
  // view
  auto leavingMoveLog =
      dispatchPointerEvent(rootNode_, "topPointerLeave", eventPayload);

  EXPECT_EQ(leavingMoveLog.size(), 4);

  EXPECT_EQ(leavingMoveLog[0].tag, nodeBB_->getTag());
  EXPECT_EQ(leavingMoveLog[0].eventName, "topPointerOut");

  EXPECT_EQ(leavingMoveLog[1].tag, nodeBB_->getTag());
  EXPECT_EQ(leavingMoveLog[1].eventName, "topPointerLeave");

  EXPECT_EQ(leavingMoveLog[2].tag, nodeB_->getTag());
  EXPECT_EQ(leavingMoveLog[2].eventName, "topPointerLeave");

  EXPECT_EQ(leavingMoveLog[3].tag, rootNode_->getTag());
  EXPECT_EQ(leavingMoveLog[3].eventName, "topPointerLeave");
}

TEST_F(PointerEventsProcessorTest, directPress) {
  auto eventPayload = PointerEvent{};
  eventPayload.pointerId = 1;

  // Emulate down event from the platform onto nodeA
  auto downLog = dispatchPointerEvent(nodeA_, "topPointerDown", eventPayload);

  EXPECT_EQ(downLog.size(), 4);

  EXPECT_EQ(downLog[0].tag, nodeA_->getTag());
  EXPECT_EQ(downLog[0].eventName, "topPointerOver");

  EXPECT_EQ(downLog[1].tag, rootNode_->getTag());
  EXPECT_EQ(downLog[1].eventName, "topPointerEnter");

  EXPECT_EQ(downLog[2].tag, nodeA_->getTag());
  EXPECT_EQ(downLog[2].eventName, "topPointerEnter");

  EXPECT_EQ(downLog[3].tag, nodeA_->getTag());
  EXPECT_EQ(downLog[3].eventName, "topPointerDown");

  // Emulate an up event on nodeA
  auto upLog = dispatchPointerEvent(nodeA_, "topPointerUp", eventPayload);

  EXPECT_EQ(upLog.size(), 4);

  EXPECT_EQ(upLog[0].tag, nodeA_->getTag());
  EXPECT_EQ(upLog[0].eventName, "topPointerUp");

  EXPECT_EQ(upLog[1].tag, nodeA_->getTag());
  EXPECT_EQ(upLog[1].eventName, "topPointerOut");

  EXPECT_EQ(upLog[2].tag, nodeA_->getTag());
  EXPECT_EQ(upLog[2].eventName, "topPointerLeave");

  EXPECT_EQ(upLog[3].tag, rootNode_->getTag());
  EXPECT_EQ(upLog[3].eventName, "topPointerLeave");
}

TEST_F(PointerEventsProcessorTest, indirectPress) {
  auto eventPayload = PointerEvent{};
  eventPayload.pointerId = 1;

  // Emulate a move event before the press event sequence
  auto moveLog = dispatchPointerEvent(nodeA_, "topPointerMove", eventPayload);

  EXPECT_EQ(moveLog.size(), 4);

  EXPECT_EQ(moveLog[0].tag, nodeA_->getTag());
  EXPECT_EQ(moveLog[0].eventName, "topPointerOver");

  EXPECT_EQ(moveLog[1].tag, rootNode_->getTag());
  EXPECT_EQ(moveLog[1].eventName, "topPointerEnter");

  EXPECT_EQ(moveLog[2].tag, nodeA_->getTag());
  EXPECT_EQ(moveLog[2].eventName, "topPointerEnter");

  EXPECT_EQ(moveLog[3].tag, nodeA_->getTag());
  EXPECT_EQ(moveLog[3].eventName, "topPointerMove");

  // Emulate a down event from the platform onto nodeA
  auto downLog = dispatchPointerEvent(nodeA_, "topPointerDown", eventPayload);

  EXPECT_EQ(downLog.size(), 1);

  EXPECT_EQ(downLog[0].tag, nodeA_->getTag());
  EXPECT_EQ(downLog[0].eventName, "topPointerDown");

  // Emulate an up event on nodeA
  auto upLog = dispatchPointerEvent(nodeA_, "topPointerUp", eventPayload);

  EXPECT_EQ(upLog.size(), 1);

  EXPECT_EQ(upLog[0].tag, nodeA_->getTag());
  EXPECT_EQ(upLog[0].eventName, "topPointerUp");
}

} // namespace facebook::react
