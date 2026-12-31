/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTConversions.h>
#import <React/RCTSwitchComponentView.h>
#import <XCTest/XCTest.h>
#import <react/renderer/components/switch/AppleSwitchComponentDescriptor.h>
#import <react/renderer/core/EventBeat.h>
#import <react/renderer/core/EventDispatcher.h>
#import <react/renderer/core/EventQueueProcessor.h>
#import <react/renderer/core/StateUpdate.h>
#import <react/renderer/runtimescheduler/RuntimeScheduler.h>
#import <react/utils/ContextContainer.h>

#import <memory>
#import <optional>

#if TARGET_OS_IOS

using namespace facebook::react;

namespace {

// Creates Switch nodes and records the state updates that their views send.
class SwitchHarness {
 public:
  SwitchHarness() : runtimeScheduler_([](std::function<void(facebook::jsi::Runtime &)> && /*callback*/) {})
  {
    StatePipe statePipe = [this](const StateUpdate &update) {
      auto data = update.callback(std::make_shared<const SwitchState>());
      updatedSize = std::static_pointer_cast<const SwitchState>(data)->switchSize;
    };
    auto ownerBox = std::make_shared<EventBeat::OwnerBox>();
    dispatcher_ = std::make_shared<EventDispatcher>(
        EventQueueProcessor({}, {}, statePipe, {}),
        std::make_unique<EventBeat>(ownerBox, runtimeScheduler_),
        statePipe,
        std::weak_ptr<EventLogger>{});
    ownerBox->owner = dispatcher_;
    descriptor_ = std::make_unique<SwitchComponentDescriptor>(ComponentDescriptorParameters{
        .eventDispatcher = dispatcher_, .contextContainer = std::make_shared<ContextContainer>(), .flavor = nullptr});
  }

  std::shared_ptr<const SwitchShadowNode> createNode()
  {
    auto family = descriptor_->createFamily({.tag = nextTag_++, .surfaceId = 1, .instanceHandle = nullptr});
    auto props = SwitchShadowNode::defaultSharedProps();
    auto state = descriptor_->createInitialState(props, family);
    return std::static_pointer_cast<const SwitchShadowNode>(
        descriptor_->createShadowNode({.props = props, .state = state}, family));
  }

  std::optional<facebook::react::Size> updatedSize;

 private:
  RuntimeScheduler runtimeScheduler_;
  std::shared_ptr<EventDispatcher> dispatcher_;
  std::unique_ptr<SwitchComponentDescriptor> descriptor_;
  Tag nextTag_{1};
};

facebook::react::Size measure(const SwitchShadowNode &node)
{
  return node.measureContent(LayoutContext{}, LayoutConstraints{});
}

} // namespace

@interface RCTSwitchComponentViewTests : XCTestCase
@end

@implementation RCTSwitchComponentViewTests

// The main thread can wait for a layout on the JavaScript thread, for example for the lock of a
// commit. A layout that waits for the main thread then never ends.
- (void)testMeasureDoesNotWaitForMainThread
{
  auto harness = std::make_shared<SwitchHarness>();
  dispatch_semaphore_t measured = dispatch_semaphore_create(0);
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
    measure(*harness->createNode());
    dispatch_semaphore_signal(measured);
  });

  XCTAssertEqual(dispatch_semaphore_wait(measured, dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC)), 0);
}

- (void)testMountCorrectsWrongSize
{
  const auto uiSwitchSize = RCTSizeFromCGSize([UISwitch new].frame.size);
  SwitchHarness harness;
  SwitchShadowNode::setInitialSwitchSize({.width = 1, .height = 1});
  auto node = harness.createNode();
  XCTAssertTrue((measure(*node) == facebook::react::Size{.width = 1, .height = 1}));

  [[RCTSwitchComponentView new] updateState:node->getState() oldState:nullptr];

  // The update is synchronous, and nodes created from now on start with the correct size.
  XCTAssertTrue(harness.updatedSize == uiSwitchSize);
  XCTAssertTrue(measure(*harness.createNode()) == uiSwitchSize);
}

- (void)testMountDoesNotUpdateCorrectSize
{
  SwitchHarness harness;
  SwitchShadowNode::setInitialSwitchSize(RCTSizeFromCGSize([UISwitch new].frame.size));

  [[RCTSwitchComponentView new] updateState:harness.createNode()->getState() oldState:nullptr];

  XCTAssertFalse(harness.updatedSize.has_value());
}

@end

#endif
