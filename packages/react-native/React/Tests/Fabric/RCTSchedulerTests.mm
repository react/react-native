/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <React/RCTScheduler.h>
#import <hermes/hermes.h>
#import <react/featureflags/ReactNativeFeatureFlags.h>
#import <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#import <react/renderer/componentregistry/ComponentDescriptorProviderRegistry.h>
#import <react/renderer/components/view/ViewComponentDescriptor.h>
#import <react/renderer/core/EventBeat.h>
#import <react/renderer/core/PropsParserContext.h>
#import <react/renderer/runtimescheduler/RuntimeScheduler.h>
#import <react/renderer/scheduler/SchedulerToolbox.h>
#import <react/renderer/uimanager/UIManager.h>
#import <react/utils/ContextContainer.h>

#include <functional>
#include <memory>
#include <queue>

using namespace facebook::react;
using facebook::jsi::Runtime;

namespace {

class TestFeatureFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  // Selects RuntimeScheduler_Modern, which defers rendering updates to the end of the event loop tick.
  bool enableBridgelessArchitecture() override
  {
    return true;
  }
};

class StubEventBeat : public EventBeat {
 public:
  StubEventBeat(std::shared_ptr<OwnerBox> ownerBox, RuntimeScheduler &runtimeScheduler)
      : EventBeat(std::move(ownerBox), runtimeScheduler)
  {
  }
};

constexpr SurfaceId kSurfaceId = 1;

} // namespace

@interface RCTSchedulerDelegateRecorder : NSObject <RCTSchedulerDelegate>
@property (nonatomic, assign) NSUInteger dispatchedCommandCount;
@end

@implementation RCTSchedulerDelegateRecorder

- (void)schedulerDidFinishTransaction:(std::shared_ptr<const MountingCoordinator>)mountingCoordinator
{
}

- (void)schedulerShouldRenderTransactions:(std::shared_ptr<const MountingCoordinator>)mountingCoordinator
{
}

- (void)schedulerShouldMergeReactRevision:(SurfaceId)surfaceId
{
}

- (void)schedulerDidDispatchCommand:(const ShadowView &)shadowView
                        commandName:(const std::string &)commandName
                               args:(const folly::dynamic &)args
{
  self.dispatchedCommandCount++;
}

- (void)schedulerDidSendAccessibilityEvent:(const ShadowView &)shadowView eventType:(const std::string &)eventType
{
}

- (void)schedulerDidSetIsJSResponder:(BOOL)isJSResponder
                blockNativeResponder:(BOOL)blockNativeResponder
                       forShadowView:(const ShadowView &)shadowView
{
}

- (void)schedulerDidSynchronouslyUpdateViewOnUIThread:(Tag)reactTag props:(folly::dynamic)props
{
}

@end

@interface RCTSchedulerTests : XCTestCase
@end

@implementation RCTSchedulerTests {
  std::unique_ptr<facebook::hermes::HermesRuntime> _runtime;
  // Work sent to the JS thread. Tests drain it on the main thread, so every step is ordered explicitly.
  std::shared_ptr<std::queue<std::function<void()>>> _jsQueue;
  std::shared_ptr<RuntimeScheduler> _runtimeScheduler;
  std::shared_ptr<ContextContainer> _contextContainer;
  std::unique_ptr<ViewComponentDescriptor> _viewComponentDescriptor;
  std::shared_ptr<const ShadowNode> _shadowNode;
}

- (void)setUp
{
  [super setUp];

  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<TestFeatureFlags>());

  _runtime =
      facebook::hermes::makeHermesRuntime(::hermes::vm::RuntimeConfig::Builder().withMicrotaskQueue(true).build());
  _jsQueue = std::make_shared<std::queue<std::function<void()>>>();

  RuntimeExecutor runtimeExecutor = [jsQueue = _jsQueue,
                                     runtime = _runtime.get()](std::function<void(Runtime &)> &&callback) {
    jsQueue->push([runtime, callback = std::move(callback)]() { callback(*runtime); });
  };
  _runtimeScheduler = std::make_shared<RuntimeScheduler>(runtimeExecutor);

  _contextContainer = std::make_shared<ContextContainer>();
  _contextContainer->insert(RuntimeSchedulerKey, std::weak_ptr<RuntimeScheduler>(_runtimeScheduler));

  _viewComponentDescriptor = std::make_unique<ViewComponentDescriptor>(
      ComponentDescriptorParameters{.eventDispatcher = {}, .contextContainer = _contextContainer, .flavor = nullptr});
  PropsParserContext parserContext{kSurfaceId, *_contextContainer};
  auto props = _viewComponentDescriptor->cloneProps(parserContext, nullptr, RawProps{});
  auto family = _viewComponentDescriptor->createFamily({.tag = 2, .surfaceId = kSurfaceId, .instanceHandle = nullptr});
  _shadowNode = _viewComponentDescriptor->createShadowNode(ShadowNodeFragment{.props = props}, family);
}

- (void)tearDown
{
  _shadowNode.reset();
  _viewComponentDescriptor.reset();
  _runtimeScheduler.reset();
  _contextContainer.reset();
  _jsQueue.reset();
  _runtime.reset();
  ReactNativeFeatureFlags::dangerouslyReset();

  [super tearDown];
}

- (RCTScheduler *)createScheduler
{
  SchedulerToolbox toolbox{};
  toolbox.contextContainer = _contextContainer;
  toolbox.runtimeExecutor = [jsQueue = _jsQueue, runtime = _runtime.get()](std::function<void(Runtime &)> &&callback) {
    jsQueue->push([runtime, callback = std::move(callback)]() { callback(*runtime); });
  };
  toolbox.componentRegistryFactory = [](const EventDispatcher::Weak &eventDispatcher,
                                        const std::shared_ptr<const ContextContainer> &contextContainer) {
    ComponentDescriptorProviderRegistry providerRegistry{};
    providerRegistry.add(concreteComponentDescriptorProvider<ViewComponentDescriptor>());
    return providerRegistry.createComponentDescriptorRegistry(
        {.eventDispatcher = eventDispatcher, .contextContainer = contextContainer, .flavor = nullptr});
  };
  auto runtimeScheduler = _runtimeScheduler;
  toolbox.eventBeatFactory = [runtimeScheduler](std::shared_ptr<EventBeat::OwnerBox> ownerBox) {
    return std::make_unique<StubEventBeat>(std::move(ownerBox), *runtimeScheduler);
  };

  return [[RCTScheduler alloc] initWithToolbox:toolbox];
}

// Goes through the same path as a JS `UIManager.dispatchCommand` call, which queues a rendering update.
- (void)dispatchCommandWithScheduler:(RCTScheduler *)scheduler
{
  scheduler.uiManager->getDelegate()->uiManagerDidDispatchCommand(_shadowNode, "scrollTo", folly::dynamic::array());
}

- (void)drainJSQueue
{
  while (!_jsQueue->empty()) {
    auto work = std::move(_jsQueue->front());
    _jsQueue->pop();
    work();
  }
}

- (void)testQueuedCommandReachesDelegateAtEndOfTick
{
  RCTSchedulerDelegateRecorder *delegate = [RCTSchedulerDelegateRecorder new];
  RCTScheduler *scheduler = [self createScheduler];
  scheduler.delegate = delegate;
  XCTAssertEqual(scheduler.delegate, delegate);

  [self dispatchCommandWithScheduler:scheduler];
  XCTAssertEqual(delegate.dispatchedCommandCount, 0u);

  _runtimeScheduler->scheduleWork([](Runtime &) {});
  [self drainJSQueue];
  XCTAssertEqual(delegate.dispatchedCommandCount, 1u);
}

- (void)testQueuedCommandIsDroppedAfterSchedulerIsReleased
{
  RCTSchedulerDelegateRecorder *delegate = [RCTSchedulerDelegateRecorder new];
  __weak RCTScheduler *weakScheduler;
  @autoreleasepool {
    RCTScheduler *scheduler = [self createScheduler];
    scheduler.delegate = delegate;
    weakScheduler = scheduler;
    [self dispatchCommandWithScheduler:scheduler];
  }

  // Released off the JS thread while a rendering update that captured its delegate proxy is still queued, as when
  // the app terminates. The next tick runs that update, which must reach neither the delegate nor freed memory.
  XCTAssertNil(weakScheduler);
  _runtimeScheduler->scheduleWork([](Runtime &) {});
  [self drainJSQueue];
  XCTAssertEqual(delegate.dispatchedCommandCount, 0u);
}

@end
