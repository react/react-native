/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTComponentViewFactory.h>
#import <React/RCTComponentViewRegistry.h>
#import <React/RCTEnhancedScrollView.h>
#import <React/RCTLog.h>
#import <React/RCTMountingManager.h>
#import <React/RCTMountingManagerDelegate.h>
#import <React/RCTScrollContentViewComponentView.h>
#import <React/RCTScrollViewComponentView.h>
#import <React/RCTSurfaceTouchHandler.h>
#import <React/RCTTouchableComponentViewProtocol.h>
#import <React/RCTViewComponentView.h>
#import <XCTest/XCTest.h>
#import <react/featureflags/ReactNativeFeatureFlags.h>
#import <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#import <react/renderer/components/scrollview/ScrollContentViewComponentDescriptor.h>
#import <react/renderer/components/scrollview/ScrollContentViewState.h>
#import <react/renderer/components/scrollview/ScrollViewComponentDescriptor.h>
#import <react/renderer/components/scrollview/ScrollViewProps.h>
#import <react/renderer/components/scrollview/ScrollViewShadowNode.h>
#import <react/renderer/components/view/TouchEventEmitter.h>
#import <react/renderer/components/view/ViewComponentDescriptor.h>
#import <react/renderer/core/EventBeat.h>
#import <react/renderer/core/EventDispatcher.h>
#import <react/renderer/core/EventListener.h>
#import <react/renderer/core/EventQueueProcessor.h>
#import <react/renderer/core/StateUpdate.h>
#import <react/renderer/mounting/MountingCoordinator.h>
#import <react/renderer/mounting/ShadowTree.h>
#import <react/renderer/mounting/ShadowTreeDelegate.h>
#import <react/renderer/runtimescheduler/RuntimeScheduler.h>
#import <react/utils/ContextContainer.h>

#import <functional>
#import <memory>
#import <utility>

using facebook::react::Props;
using facebook::react::ScrollViewMaintainVisibleContentPosition;
using facebook::react::ScrollViewProps;
using facebook::react::ScrollViewShadowNode;

#if TARGET_OS_IOS

static Props::Shared makeScrollViewProps(bool automaticallyAdjustKeyboardInsets)
{
  auto props = std::make_shared<ScrollViewProps>();
  props->automaticallyAdjustKeyboardInsets = automaticallyAdjustKeyboardInsets;
  return props;
}

namespace {

using facebook::react::ComponentDescriptorParameters;
using facebook::react::ContextContainer;
using facebook::react::EventBeat;
using facebook::react::EventDispatcher;
using facebook::react::EventListener;
using facebook::react::EventLogger;
using facebook::react::EventQueue;
using facebook::react::EventQueueProcessor;
using facebook::react::RawEvent;
using facebook::react::ReactNativeFeatureFlags;
using facebook::react::ReactNativeFeatureFlagsDefaults;
using facebook::react::RuntimeScheduler;
using facebook::react::ScrollContentViewComponentDescriptor;
using facebook::react::ScrollContentViewShadowNode;
using facebook::react::ScrollContentViewState;
using facebook::react::ShadowNodeFamily;
using facebook::react::SharedTouchEventEmitter;
using facebook::react::State;
using facebook::react::StateData;
using facebook::react::StatePipe;
using facebook::react::StateUpdate;
using facebook::react::TouchEventEmitter;

class ImmediateScrollContentFeatureFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableImmediateUpdateModeForScrollContentView() override
  {
    return true;
  }
};

class ScopedScrollContentFeatureFlags {
 public:
  explicit ScopedScrollContentFeatureFlags(bool enabled)
  {
    ReactNativeFeatureFlags::dangerouslyReset();
    if (enabled) {
      ReactNativeFeatureFlags::override(std::make_unique<ImmediateScrollContentFeatureFlags>());
    }
  }

  ~ScopedScrollContentFeatureFlags()
  {
    ReactNativeFeatureFlags::dangerouslyReset();
  }
};

class ScrollPreDiffFeatureFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableFabricScrollPreDiff() override
  {
    return true;
  }
};

class ScopedScrollPreDiffFeatureFlags {
 public:
  explicit ScopedScrollPreDiffFeatureFlags(bool enabled)
  {
    ReactNativeFeatureFlags::dangerouslyReset();
    if (enabled) {
      ReactNativeFeatureFlags::override(std::make_unique<ScrollPreDiffFeatureFlags>());
    }
  }

  ~ScopedScrollPreDiffFeatureFlags()
  {
    ReactNativeFeatureFlags::dangerouslyReset();
  }
};

class NoOpShadowTreeDelegate final : public facebook::react::ShadowTreeDelegate {
 public:
  facebook::react::RootShadowNode::Unshared shadowTreeWillCommit(
      const facebook::react::ShadowTree & /*shadowTree*/,
      const facebook::react::RootShadowNode::Shared & /*oldRootShadowNode*/,
      const facebook::react::RootShadowNode::Unshared &newRootShadowNode,
      const facebook::react::ShadowTreeCommitOptions & /*commitOptions*/) const override
  {
    return newRootShadowNode;
  }

  void shadowTreeDidFinishTransaction(
      std::shared_ptr<const facebook::react::MountingCoordinator> /*mountingCoordinator*/,
      bool /*mountSynchronously*/) const override
  {
  }

  void shadowTreeDidFinishReactCommit(const facebook::react::ShadowTree & /*shadowTree*/) const override {}
};

class ScrollContentStateDispatch {
 public:
  ScrollContentStateDispatch() : runtimeScheduler_([](std::function<void(facebook::jsi::Runtime &)> && /*callback*/) {})
  {
    StatePipe statePipe = [this](const StateUpdate &update) {
      auto data = update.callback(initialData_);
      if (update.family == contentFamily_) {
        latestData = *std::static_pointer_cast<const ScrollContentViewState>(data);
        nativeStateChanges++;
      } else if (update.family == unrelatedFamily_) {
        latestUnrelatedData = *std::static_pointer_cast<const ScrollContentViewState>(data);
        unrelatedStateChanges++;
      }
    };
    auto ownerBox = std::make_shared<EventBeat::OwnerBox>();
    dispatcher_ = std::make_shared<EventDispatcher>(
        EventQueueProcessor({}, {}, statePipe, {}),
        std::make_unique<EventBeat>(ownerBox, runtimeScheduler_),
        statePipe,
        std::weak_ptr<EventLogger>{});
    ownerBox->owner = dispatcher_;
    descriptor_ = std::make_unique<ScrollContentViewComponentDescriptor>(ComponentDescriptorParameters{
        .eventDispatcher = dispatcher_, .contextContainer = std::make_shared<ContextContainer>(), .flavor = nullptr});
    contentFamily_ = descriptor_->createFamily({.tag = 1, .surfaceId = 1, .instanceHandle = nullptr});
    unrelatedFamily_ = descriptor_->createFamily({.tag = 2, .surfaceId = 1, .instanceHandle = nullptr});
    flushFamily_ = descriptor_->createFamily({.tag = 3, .surfaceId = 1, .instanceHandle = nullptr});
    state_ = descriptor_->createInitialState(ScrollContentViewShadowNode::defaultSharedProps(), contentFamily_);
  }

  const State::Shared &state() const
  {
    return state_;
  }

  void queueUnrelatedState()
  {
    auto data = ScrollContentViewState{};
    data.safeAreaPadding.top = 99;
    auto newData = std::make_shared<const ScrollContentViewState>(data);
    dispatcher_->dispatchStateUpdate(
        {.family = unrelatedFamily_,
         .callback = [newData](const StateData::Shared & /*oldData*/) -> StateData::Shared { return newData; }},
        EventQueue::UpdateMode::Asynchronous);
  }

  void flushQueuedState()
  {
    // A distinct-family legacy immediate update drains the dispatcher's private queue without a JavaScript runtime.
    dispatcher_->dispatchStateUpdate(
        {.family = flushFamily_,
         .callback = [data = initialData_](const StateData::Shared & /*oldData*/) -> StateData::Shared {
           return data;
         }},
        EventQueue::UpdateMode::unstable_Immediate);
  }

  ScrollContentViewState latestData{};
  ScrollContentViewState latestUnrelatedData{};
  unsigned nativeStateChanges{0};
  unsigned unrelatedStateChanges{0};

 private:
  RuntimeScheduler runtimeScheduler_;
  std::unique_ptr<ScrollContentViewComponentDescriptor> descriptor_;
  std::shared_ptr<EventDispatcher> dispatcher_;
  ShadowNodeFamily::Shared contentFamily_;
  ShadowNodeFamily::Shared unrelatedFamily_;
  ShadowNodeFamily::Shared flushFamily_;
  State::Shared state_;
  std::shared_ptr<const ScrollContentViewState> initialData_ = std::make_shared<const ScrollContentViewState>();
};

// Records the types of the events that a touch event emitter dispatches, in order.
class TouchEventRecorder {
 public:
  TouchEventRecorder() : runtimeScheduler_([](std::function<void(facebook::jsi::Runtime &)> && /*callback*/) {})
  {
    StatePipe statePipe = [](const StateUpdate & /*update*/) {};
    auto ownerBox = std::make_shared<EventBeat::OwnerBox>();
    dispatcher_ = std::make_shared<EventDispatcher>(
        EventQueueProcessor({}, {}, statePipe, {}),
        std::make_unique<EventBeat>(ownerBox, runtimeScheduler_),
        statePipe,
        std::weak_ptr<EventLogger>{});
    ownerBox->owner = dispatcher_;
    // Return true to keep the event out of the queue, which needs a JavaScript runtime to drain
    dispatcher_->addListener(std::make_shared<const EventListener>([this](const RawEvent &event) {
      [eventTypes addObject:@(event.type.c_str())];
      return true;
    }));
    eventEmitter = std::make_shared<const TouchEventEmitter>(nullptr, dispatcher_);
  }

  NSMutableArray<NSString *> *eventTypes = [NSMutableArray new];
  SharedTouchEventEmitter eventEmitter;

 private:
  RuntimeScheduler runtimeScheduler_;
  std::shared_ptr<EventDispatcher> dispatcher_;
};

} // namespace

// A view that takes touches as a component view does and records the touch events sent to it.
@interface RCTTouchRecordingView : UIView <RCTTouchableComponentViewProtocol>
@property (nonatomic, readonly) NSArray<NSString *> *eventTypes;
@end

@implementation RCTTouchRecordingView {
  TouchEventRecorder _recorder;
}

- (SharedTouchEventEmitter)touchEventEmitterAtPoint:(CGPoint)point
{
  return _recorder.eventEmitter;
}

- (NSArray<NSString *> *)eventTypes
{
  return [_recorder.eventTypes copy];
}

@end

// A touch on a given view. `RCTSurfaceTouchHandler` reads only what is overridden here.
@interface RCTTestTouch : UITouch
@property (nonatomic, strong) UIView *testView;
@property (nonatomic, assign) UITouchPhase testPhase;
@end

@implementation RCTTestTouch

+ (instancetype)touchOnView:(UIView *)view
{
  RCTTestTouch *touch = [RCTTestTouch new];
  touch.testView = view;
  touch.testPhase = UITouchPhaseBegan;
  return touch;
}

- (UIView *)view
{
  return _testView;
}

- (UITouchPhase)phase
{
  return _testPhase;
}

- (CGPoint)locationInView:(UIView *)view
{
  return CGPointZero;
}

- (NSTimeInterval)timestamp
{
  return 1;
}

- (CGFloat)force
{
  return 0;
}

- (CGFloat)maximumPossibleForce
{
  return 1;
}

@end

@interface RCTTestTouchEvent : UIEvent
@property (nonatomic, copy) NSSet<UITouch *> *testTouches;
@end

@implementation RCTTestTouchEvent

- (NSSet<UITouch *> *)allTouches
{
  return _testTouches;
}

@end

@interface RCTScrollViewComponentView (Tests)
- (void)_keyboardWillChangeFrame:(NSNotification *)notification;
- (void)_prepareForMaintainVisibleScrollPosition;
- (void)_adjustForMaintainVisibleContentPosition;
- (void)setScrollCoordinator:(const std::shared_ptr<const facebook::react::MountingCoordinator> &)coordinator;
@end

@interface RCTPreDiffOrderTestDelegate : NSObject <RCTMountingManagerDelegate>
@property (nonatomic, assign) facebook::react::Tag scrollViewTag;
@property (nonatomic, assign) BOOL didMountScrollView;
@property (nonatomic, assign) CGFloat scrollOffsetAtFirstMount;
@end

@implementation RCTPreDiffOrderTestDelegate

- (void)mountingManager:(RCTMountingManager *)mountingManager willMountComponentsWithRootTag:(ReactTag)rootTag
{
}

- (void)mountingManager:(RCTMountingManager *)mountingManager didMountComponentsWithRootTag:(ReactTag)rootTag
{
  if (_didMountScrollView) {
    return;
  }
  UIView<RCTComponentViewProtocol> *componentView =
      [mountingManager.componentViewRegistry findComponentViewWithTag:_scrollViewTag];
  if ([componentView isKindOfClass:[RCTScrollViewComponentView class]]) {
    _didMountScrollView = YES;
    _scrollOffsetAtFirstMount = ((RCTScrollViewComponentView *)componentView).scrollView.contentOffset.y;
  }
}

@end

@interface RCTInsetTestScrollView : RCTEnhancedScrollView
@property (nonatomic, assign) UIEdgeInsets simulatedSafeAreaInsets;
@property (nonatomic, assign) BOOL notifiesInsetChangesSynchronously;
@property (nonatomic, assign) BOOL keepsContentOffsetOnInsetChange;
@end

@implementation RCTInsetTestScrollView

- (void)setContentInset:(UIEdgeInsets)contentInset
{
  CGPoint offset = self.contentOffset;
  [super setContentInset:contentInset];
  if (_keepsContentOffsetOnInsetChange) {
    self.contentOffset = offset;
  }
  if (_notifiesInsetChangesSynchronously) {
    [self adjustedContentInsetDidChange];
  }
}

- (UIEdgeInsets)adjustedContentInset
{
  UIEdgeInsets inset = self.contentInset;
  inset.top += _simulatedSafeAreaInsets.top;
  inset.left += _simulatedSafeAreaInsets.left;
  inset.bottom += _simulatedSafeAreaInsets.bottom;
  inset.right += _simulatedSafeAreaInsets.right;
  return inset;
}

@end

@interface RCTScrollViewComponentViewTests : XCTestCase
@end

@implementation RCTScrollViewComponentViewTests

- (void)testAutomaticallyAdjustKeyboardInsetsAcrossRecycling
{
  RCTScrollViewComponentView *view = [[RCTScrollViewComponentView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  auto props = makeScrollViewProps(true);
  [view updateProps:props oldProps:ScrollViewShadowNode::defaultSharedProps()];

  NSNotification *notification = [NSNotification
      notificationWithName:UIKeyboardWillChangeFrameNotification
                    object:nil
                  userInfo:@{
                    UIKeyboardAnimationDurationUserInfoKey : @0,
                    UIKeyboardAnimationCurveUserInfoKey : @(UIViewAnimationCurveLinear),
                    UIKeyboardFrameBeginUserInfoKey : [NSValue valueWithCGRect:CGRectMake(0, 100, 100, 50)],
                    UIKeyboardFrameEndUserInfoKey : [NSValue valueWithCGRect:CGRectMake(0, 50, 100, 50)],
                  }];

  [view _keyboardWillChangeFrame:notification];
  XCTAssertEqual(view.scrollView.contentInset.bottom, 50);

  [view prepareForRecycle];
  UIEdgeInsets insetsAfterRecycle = view.scrollView.contentInset;
  [view _keyboardWillChangeFrame:notification];
  XCTAssertTrue(UIEdgeInsetsEqualToEdgeInsets(view.scrollView.contentInset, insetsAfterRecycle));

  [view updateProps:props oldProps:nullptr];
  [view _keyboardWillChangeFrame:notification];
  XCTAssertEqual(view.scrollView.contentInset.bottom, 50);
}

- (void)testMaintainVisibleContentPositionWithoutAnchorDoesNotReuseThePreviousOne
{
  RCTScrollViewComponentView *view = [[RCTScrollViewComponentView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  auto props = std::make_shared<ScrollViewProps>();
  props->maintainVisibleContentPosition = ScrollViewMaintainVisibleContentPosition{.minIndexForVisible = 1};
  [view updateProps:props oldProps:ScrollViewShadowNode::defaultSharedProps()];

  RCTViewComponentView *contentView = [[RCTViewComponentView alloc] initWithFrame:CGRectMake(0, 0, 100, 1000)];
  [view mountChildComponentView:contentView index:0];
  UIView *header = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 50)];
  UIView *row = [[UIView alloc] initWithFrame:CGRectMake(0, 50, 100, 50)];
  [contentView addSubview:header];
  [contentView addSubview:row];

  [view _prepareForMaintainVisibleScrollPosition];
  [header removeFromSuperview];
  row.frame = CGRectMake(0, 0, 100, 50);
  [view _adjustForMaintainVisibleContentPosition];
  XCTAssertEqual(view.scrollView.contentOffset.y, -50);

  [view _prepareForMaintainVisibleScrollPosition];
  [view _adjustForMaintainVisibleContentPosition];
  XCTAssertEqual(view.scrollView.contentOffset.y, -50);
}

- (void)testViewJSResponderDisablesScrollingAndIsNotCancelled
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  RCTSurfaceTouchHandler *touchHandler = [RCTSurfaceTouchHandler new];
  [touchHandler attachToView:window];
  RCTViewComponentView *responder = [RCTViewComponentView new];
  [window addSubview:responder];
  RCTScrollViewComponentView *scrollView =
      [[RCTScrollViewComponentView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  [responder addSubview:scrollView];
  RCTTouchRecordingView *content = [RCTTouchRecordingView new];
  [scrollView.scrollView addSubview:content];

  XCTAssertTrue([scrollView.scrollView touchesShouldCancelInContentView:content]);

  [responder setIsJSResponder:YES];
  XCTAssertFalse([scrollView.scrollView touchesShouldCancelInContentView:content]);

  RCTTestTouch *touch = [RCTTestTouch touchOnView:content];
  RCTTestTouchEvent *event = [RCTTestTouchEvent new];
  event.testTouches = [NSSet setWithObject:touch];
  [touchHandler touchesBegan:event.testTouches withEvent:event];
  [(id<UIScrollViewDelegate>)scrollView scrollViewWillBeginDragging:scrollView.scrollView];
  XCTAssertEqualObjects(content.eventTypes, (@[ @"topTouchStart" ]));

  [responder setIsJSResponder:NO];
  XCTAssertTrue([scrollView.scrollView touchesShouldCancelInContentView:content]);

  // Take the window out of its scene, where UIKit would keep laying it out
  window.windowScene = nil;
}

- (void)testDragUnderScrollViewJSResponderCancelsOnlyTheTouchesInsideTheScrollView
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  RCTSurfaceTouchHandler *touchHandler = [RCTSurfaceTouchHandler new];
  [touchHandler attachToView:window];
  RCTScrollViewComponentView *responder = [[RCTScrollViewComponentView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  [window addSubview:responder];
  RCTTouchRecordingView *outside = [RCTTouchRecordingView new];
  [responder.scrollView addSubview:outside];
  RCTScrollViewComponentView *scrollView = [[RCTScrollViewComponentView alloc] initWithFrame:CGRectMake(0, 0, 100, 50)];
  [responder.scrollView addSubview:scrollView];
  RCTTouchRecordingView *inside = [RCTTouchRecordingView new];
  [scrollView.scrollView addSubview:inside];

  [responder setIsJSResponder:YES];
  XCTAssertTrue([scrollView.scrollView touchesShouldCancelInContentView:inside]);

  // The touch handler warns when UIKit reports a touch it does not know
  __block NSUInteger warningCount = 0;
  RCTLogFunction previousLogFunction = RCTGetLogFunction();
  RCTSetLogFunction(
      ^(RCTLogLevel level, RCTLogSource source, NSString *fileName, NSNumber *lineNumber, NSString *message) {
        if (level >= RCTLogLevelWarning) {
          warningCount++;
        }
      });
  [self addTeardownBlock:^{
    RCTSetLogFunction(previousLogFunction);
  }];

  RCTTestTouch *insideTouch = [RCTTestTouch touchOnView:inside];
  RCTTestTouch *outsideTouch = [RCTTestTouch touchOnView:outside];
  RCTTestTouchEvent *event = [RCTTestTouchEvent new];
  event.testTouches = [NSSet setWithObjects:insideTouch, outsideTouch, nil];
  [touchHandler touchesBegan:event.testTouches withEvent:event];

  [(id<UIScrollViewDelegate>)scrollView scrollViewWillBeginDragging:scrollView.scrollView];
  XCTAssertEqualObjects(inside.eventTypes, (@[ @"topTouchStart", @"topTouchCancel" ]));
  XCTAssertEqualObjects(outside.eventTypes, (@[ @"topTouchStart" ]));

  // A finger that lands inside the scroll view during its gesture is not reported to JavaScript
  RCTTestTouch *lateTouch = [RCTTestTouch touchOnView:inside];
  RCTTestTouchEvent *lateEvent = [RCTTestTouchEvent new];
  lateEvent.testTouches = [NSSet setWithObjects:insideTouch, outsideTouch, lateTouch, nil];
  [touchHandler touchesBegan:[NSSet setWithObject:lateTouch] withEvent:lateEvent];
  lateTouch.testPhase = UITouchPhaseCancelled;
  [touchHandler touchesCancelled:[NSSet setWithObject:lateTouch] withEvent:lateEvent];
  XCTAssertEqualObjects(inside.eventTypes, (@[ @"topTouchStart", @"topTouchCancel" ]));

  // UIKit keeps reporting the cancelled touch; only the other one reaches JavaScript
  insideTouch.testPhase = UITouchPhaseMoved;
  outsideTouch.testPhase = UITouchPhaseMoved;
  [touchHandler touchesMoved:event.testTouches withEvent:event];
  insideTouch.testPhase = UITouchPhaseEnded;
  outsideTouch.testPhase = UITouchPhaseEnded;
  [touchHandler touchesEnded:event.testTouches withEvent:event];
  XCTAssertEqualObjects(inside.eventTypes, (@[ @"topTouchStart", @"topTouchCancel" ]));
  XCTAssertEqualObjects(outside.eventTypes, (@[ @"topTouchStart", @"topTouchMove", @"topTouchEnd" ]));

  // The next touch inside the scroll view is delivered as usual
  RCTTestTouch *nextTouch = [RCTTestTouch touchOnView:inside];
  event.testTouches = [NSSet setWithObject:nextTouch];
  [touchHandler touchesBegan:event.testTouches withEvent:event];
  nextTouch.testPhase = UITouchPhaseEnded;
  [touchHandler touchesEnded:event.testTouches withEvent:event];
  XCTAssertEqualObjects(
      inside.eventTypes, (@[ @"topTouchStart", @"topTouchCancel", @"topTouchStart", @"topTouchEnd" ]));

  // A zoom that a command animates begins without a pinch and takes no gesture from JavaScript
  RCTTestTouch *heldTouch = [RCTTestTouch touchOnView:inside];
  event.testTouches = [NSSet setWithObject:heldTouch];
  [touchHandler touchesBegan:event.testTouches withEvent:event];
  scrollView.scrollView.maximumZoomScale = 2;
  XCTAssertNotNil(scrollView.scrollView.pinchGestureRecognizer);
  [(id<UIScrollViewDelegate>)scrollView scrollViewWillBeginZooming:scrollView.scrollView withView:nil];
  XCTAssertEqualObjects(inside.eventTypes.lastObject, @"topTouchStart");

  XCTAssertEqual(warningCount, 0u);
  // Take the window out of its scene, where UIKit would keep laying it out
  window.windowScene = nil;
}

// XCTest assertion macros use variadic reporting and catch framework exceptions by value.
// NOLINTBEGIN(cppcoreguidelines-pro-type-vararg, misc-throw-by-value-catch-by-reference)
- (void)testSafeAreaCorrectionPreservesPullToRefreshInset
{
  RCTInsetTestScrollView *view = [RCTInsetTestScrollView new];
  view.padsContentForSafeArea = YES;
  view.contentInset = UIEdgeInsetsMake(60, 0, 0, 0);

  [view adjustedContentInsetDidChange];
  view.horizontal = NO;
  [view adjustedContentInsetDidChange];
  XCTAssertEqual(view.contentInset.top, 60);

  UIEdgeInsets inset = view.contentInset;
  inset.top -= 60;
  view.contentInset = inset;
  [view adjustedContentInsetDidChange];
  XCTAssertEqual(view.contentInset.top, 0);
}

- (void)testSafeAreaCorrectionPreservesKeyboardInset
{
  RCTInsetTestScrollView *view = [RCTInsetTestScrollView new];
  view.baseContentInset = UIEdgeInsetsMake(10, 20, 30, 40);
  view.simulatedSafeAreaInsets = UIEdgeInsetsMake(0, 15, 0, 25);
  view.padsContentForSafeArea = YES;
  UIEdgeInsets inset = view.contentInset;
  inset.bottom += 300;
  view.contentInset = inset;

  [view adjustedContentInsetDidChange];
  XCTAssertTrue(UIEdgeInsetsEqualToEdgeInsets(view.contentInset, UIEdgeInsetsMake(10, 5, 330, 15)));
  [view adjustedContentInsetDidChange];
  XCTAssertTrue(UIEdgeInsetsEqualToEdgeInsets(view.contentInset, UIEdgeInsetsMake(10, 5, 330, 15)));
}

- (void)testSafeAreaChangesPreserveExternalInsets
{
  RCTInsetTestScrollView *view = [RCTInsetTestScrollView new];
  view.baseContentInset = UIEdgeInsetsMake(10, 20, 30, 40);
  view.simulatedSafeAreaInsets = UIEdgeInsetsMake(0, 15, 0, 25);
  view.padsContentForSafeArea = YES;
  UIEdgeInsets inset = view.contentInset;
  inset.top += 60;
  inset.left += 7;
  view.contentInset = inset;

  view.simulatedSafeAreaInsets = UIEdgeInsetsMake(0, 25, 0, 35);
  [view adjustedContentInsetDidChange];
  XCTAssertTrue(UIEdgeInsetsEqualToEdgeInsets(view.contentInset, UIEdgeInsetsMake(70, 2, 30, 5)));

  view.padsContentForSafeArea = NO;
  XCTAssertTrue(UIEdgeInsetsEqualToEdgeInsets(view.contentInset, UIEdgeInsetsMake(70, 27, 30, 40)));
}

- (void)testHorizontalSafeAreaCorrectionPreservesExternalInsets
{
  RCTInsetTestScrollView *view = [RCTInsetTestScrollView new];
  view.horizontal = YES;
  view.baseContentInset = UIEdgeInsetsMake(10, 20, 30, 40);
  view.simulatedSafeAreaInsets = UIEdgeInsetsMake(5, 0, 15, 0);
  view.padsContentForSafeArea = YES;
  UIEdgeInsets inset = view.contentInset;
  inset.left += 60;
  view.contentInset = inset;

  [view adjustedContentInsetDidChange];
  XCTAssertTrue(UIEdgeInsetsEqualToEdgeInsets(view.contentInset, UIEdgeInsetsMake(5, 80, 15, 40)));

  view.horizontal = NO;
  XCTAssertTrue(UIEdgeInsetsEqualToEdgeInsets(view.contentInset, UIEdgeInsetsMake(10, 80, 30, 40)));
}

- (void)testBaseInsetReplacementKeepsContentPinnedAcrossTheScrollAxis
{
  RCTInsetTestScrollView *view = [RCTInsetTestScrollView new];
  view.keepsContentOffsetOnInsetChange = YES;
  view.simulatedSafeAreaInsets = UIEdgeInsetsMake(0, 15, 0, 25);
  view.padsContentForSafeArea = YES;
  view.contentOffset = CGPointZero;

  view.baseContentInset = UIEdgeInsetsMake(10, 20, 30, 40);
  XCTAssertEqual(view.contentOffset.x, -20);

  view.contentOffset = CGPointMake(100, 0);
  view.baseContentInset = UIEdgeInsetsMake(20, 30, 40, 50);
  XCTAssertEqual(view.contentOffset.x, 100);
}

- (void)testSynchronousInsetCallbacksPreserveFractionalInsets
{
  RCTInsetTestScrollView *view = [RCTInsetTestScrollView new];
  view.notifiesInsetChangesSynchronously = YES;
  view.simulatedSafeAreaInsets = UIEdgeInsetsMake(0, 15.5, 0, 25.25);
  view.padsContentForSafeArea = YES;
  view.contentInset = UIEdgeInsetsMake(60.5, -15.5, 0, -25.25);

  [view adjustedContentInsetDidChange];
  [view adjustedContentInsetDidChange];
  XCTAssertTrue(UIEdgeInsetsEqualToEdgeInsets(view.contentInset, UIEdgeInsetsMake(60.5, -15.5, 0, -25.25)));

  view.baseContentInset = UIEdgeInsetsZero;
  view.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
  view.padsContentForSafeArea = NO;
  XCTAssertTrue(UIEdgeInsetsEqualToEdgeInsets(view.contentInset, UIEdgeInsetsZero));

  view.baseContentInset = UIEdgeInsetsMake(1.25, 2.5, 3.75, 4.5);
  XCTAssertTrue(UIEdgeInsetsEqualToEdgeInsets(view.contentInset, UIEdgeInsetsMake(1.25, 2.5, 3.75, 4.5)));
}

- (void)testBaseContentInsetReplacesPreviousInsetWithoutAccumulatingSafeAreaCorrection
{
  RCTInsetTestScrollView *view = [RCTInsetTestScrollView new];
  view.simulatedSafeAreaInsets = UIEdgeInsetsMake(0, 15, 0, 25);
  view.padsContentForSafeArea = YES;
  view.baseContentInset = UIEdgeInsetsMake(10, 20, 30, 40);
  XCTAssertTrue(UIEdgeInsetsEqualToEdgeInsets(view.contentInset, UIEdgeInsetsMake(10, 5, 30, 15)));

  view.baseContentInset = UIEdgeInsetsMake(20, 30, 40, 50);
  [view adjustedContentInsetDidChange];
  XCTAssertTrue(UIEdgeInsetsEqualToEdgeInsets(view.contentInset, UIEdgeInsetsMake(20, 15, 40, 25)));
}

- (void)testScrollContentSafeAreaSetterDefaultsToAsynchronousStateUpdate
{
  ScopedScrollContentFeatureFlags flags(false);
  ScrollContentStateDispatch stateDispatch;
  RCTScrollContentViewComponentView *view = [RCTScrollContentViewComponentView new];
  [view updateState:stateDispatch.state() oldState:nullptr];
  XCTAssertFalse(facebook::react::ReactNativeFeatureFlags::enableImmediateUpdateModeForScrollContentView());

  [view setSafeAreaPadding:UIEdgeInsetsMake(20, 0, 10, 0) contentInsetAdjustment:UIEdgeInsetsMake(7, 0, 3, 0)];

  XCTAssertEqual(stateDispatch.nativeStateChanges, 0u);
  stateDispatch.flushQueuedState();
  XCTAssertEqual(stateDispatch.nativeStateChanges, 1u);
  XCTAssertEqual(stateDispatch.latestData.safeAreaPadding.top, 20);
  XCTAssertEqual(stateDispatch.latestData.safeAreaPadding.bottom, 10);
  XCTAssertEqual(stateDispatch.latestData.contentInsetAdjustment.top, 7);
  XCTAssertEqual(stateDispatch.latestData.contentInsetAdjustment.bottom, 3);
}

- (void)testScrollContentSafeAreaSetterFlagUsesImmediateStateUpdate
{
  ScopedScrollContentFeatureFlags flags(true);
  ScrollContentStateDispatch stateDispatch;
  RCTScrollContentViewComponentView *view = [RCTScrollContentViewComponentView new];
  [view updateState:stateDispatch.state() oldState:nullptr];
  stateDispatch.queueUnrelatedState();
  XCTAssertTrue(facebook::react::ReactNativeFeatureFlags::enableImmediateUpdateModeForScrollContentView());

  [view setSafeAreaPadding:UIEdgeInsetsMake(20, 0, 10, 0) contentInsetAdjustment:UIEdgeInsetsMake(7, 0, 3, 0)];

  XCTAssertEqual(stateDispatch.nativeStateChanges, 1u);
  XCTAssertEqual(stateDispatch.unrelatedStateChanges, 1u);
  XCTAssertEqual(stateDispatch.latestUnrelatedData.safeAreaPadding.top, 99);
  XCTAssertEqual(stateDispatch.latestData.safeAreaPadding.top, 20);
  XCTAssertEqual(stateDispatch.latestData.contentInsetAdjustment.top, 7);

  [view setSafeAreaPadding:UIEdgeInsetsMake(30, 0, 12, 0) contentInsetAdjustment:UIEdgeInsetsMake(9, 0, 4, 0)];

  XCTAssertEqual(stateDispatch.nativeStateChanges, 2u);
  XCTAssertEqual(stateDispatch.unrelatedStateChanges, 1u);
  XCTAssertEqual(stateDispatch.latestData.safeAreaPadding.top, 30);
  XCTAssertEqual(stateDispatch.latestData.contentInsetAdjustment.top, 9);
  stateDispatch.flushQueuedState();
  XCTAssertEqual(stateDispatch.nativeStateChanges, 2u);
  XCTAssertEqual(stateDispatch.unrelatedStateChanges, 1u);
  XCTAssertEqual(stateDispatch.latestUnrelatedData.safeAreaPadding.top, 99);
}

- (void)testScrollContentFinalizeDefaultsToAsynchronousStateUpdate
{
  ScopedScrollContentFeatureFlags flags(false);
  ScrollContentStateDispatch stateDispatch;
  RCTScrollContentViewComponentView *view = [RCTScrollContentViewComponentView new];
  [view setSafeAreaPadding:UIEdgeInsetsMake(20, 0, 10, 0) contentInsetAdjustment:UIEdgeInsetsMake(7, 0, 3, 0)];
  [view updateState:stateDispatch.state() oldState:nullptr];
  XCTAssertEqual(stateDispatch.nativeStateChanges, 0u);
  XCTAssertFalse(facebook::react::ReactNativeFeatureFlags::enableImmediateUpdateModeForScrollContentView());

  [view finalizeUpdates:RNComponentViewUpdateMaskState];

  XCTAssertEqual(stateDispatch.nativeStateChanges, 0u);
  stateDispatch.flushQueuedState();
  XCTAssertEqual(stateDispatch.nativeStateChanges, 1u);
  XCTAssertEqual(stateDispatch.latestData.safeAreaPadding.top, 20);
  XCTAssertEqual(stateDispatch.latestData.contentInsetAdjustment.top, 7);
}

- (void)testScrollContentFinalizeFlagUsesImmediateStateUpdate
{
  ScopedScrollContentFeatureFlags flags(true);
  ScrollContentStateDispatch stateDispatch;
  RCTScrollContentViewComponentView *view = [RCTScrollContentViewComponentView new];
  [view setSafeAreaPadding:UIEdgeInsetsMake(20, 0, 10, 0) contentInsetAdjustment:UIEdgeInsetsMake(7, 0, 3, 0)];
  [view updateState:stateDispatch.state() oldState:nullptr];
  stateDispatch.queueUnrelatedState();
  XCTAssertEqual(stateDispatch.nativeStateChanges, 0u);
  XCTAssertTrue(facebook::react::ReactNativeFeatureFlags::enableImmediateUpdateModeForScrollContentView());

  [view finalizeUpdates:RNComponentViewUpdateMaskState];

  XCTAssertEqual(stateDispatch.nativeStateChanges, 1u);
  XCTAssertEqual(stateDispatch.unrelatedStateChanges, 1u);
  XCTAssertEqual(stateDispatch.latestUnrelatedData.safeAreaPadding.top, 99);
  XCTAssertEqual(stateDispatch.latestData.safeAreaPadding.top, 20);
  XCTAssertEqual(stateDispatch.latestData.contentInsetAdjustment.top, 7);
  stateDispatch.flushQueuedState();
  XCTAssertEqual(stateDispatch.nativeStateChanges, 1u);
  XCTAssertEqual(stateDispatch.unrelatedStateChanges, 1u);
  XCTAssertEqual(stateDispatch.latestUnrelatedData.safeAreaPadding.top, 99);
}

- (void)testScrollPreDiffIgnoresInitialSafeAreaInsetAndTracksRealScroll
{
  ScopedScrollPreDiffFeatureFlags flags(true);
  NoOpShadowTreeDelegate shadowTreeDelegate;
  ContextContainer contextContainer;
  facebook::react::ShadowTree firstTree(11, {}, {}, shadowTreeDelegate, contextContainer);
  facebook::react::ShadowTree secondTree(21, {}, {}, shadowTreeDelegate, contextContainer);
  auto firstCoordinator = firstTree.getMountingCoordinator();
  auto secondCoordinator = secondTree.getMountingCoordinator();

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 390, 844)];
  RCTScrollViewComponentView *view = [[RCTScrollViewComponentView alloc] initWithFrame:window.bounds];
  [window addSubview:view];
  [view setScrollCoordinator:firstCoordinator];

  // Rest offset matching `-adjustedContentInset.top` (including @3x 1/3 pt rounding) must not arm scroll Pre-Diff.
  view.scrollView.contentInset = UIEdgeInsetsMake(44.0, 0, 0, 0);
  view.scrollView.contentOffset = CGPointMake(0, -44.0 + (1.0 / 3.0));
  XCTAssertFalse(firstCoordinator->isScrollActive());

  // Real scrolling past the 0.5pt deadzone marks scroll activity on the bound surface coordinator.
  view.scrollView.contentOffset = CGPointMake(0, 48.0);
  XCTAssertTrue(firstCoordinator->isScrollActive());

  // Recycling clears `_scrollCoordinator` so subsequent scroll callbacks cannot leak across surfaces.
  [view setScrollCoordinator:secondCoordinator];
  [view prepareForRecycle];
  view.scrollView.contentOffset = CGPointMake(0, 96.0);
  XCTAssertFalse(secondCoordinator->isScrollActive());
}

- (void)testMountingManagerOrdersCommandsBehindPendingPreDiff
{
  ScopedScrollPreDiffFeatureFlags flags(true);
  constexpr facebook::react::SurfaceId kSurfaceId = 11;
  constexpr facebook::react::Tag kScrollViewTag = 100;
  constexpr facebook::react::Tag kTrailingViewTag = 102;

  RuntimeScheduler runtimeScheduler([](std::function<void(facebook::jsi::Runtime &)> && /*callback*/) {});
  StatePipe statePipe = [](const StateUpdate & /*update*/) {};
  auto ownerBox = std::make_shared<EventBeat::OwnerBox>();
  auto dispatcher = std::make_shared<EventDispatcher>(
      EventQueueProcessor({}, {}, statePipe, {}),
      std::make_unique<EventBeat>(ownerBox, runtimeScheduler),
      statePipe,
      std::weak_ptr<EventLogger>{});
  ownerBox->owner = dispatcher;
  auto contextContainer = std::make_shared<ContextContainer>();
  ComponentDescriptorParameters descriptorParams{
      .eventDispatcher = dispatcher, .contextContainer = contextContainer, .flavor = nullptr};
  facebook::react::ViewComponentDescriptor viewDescriptor(descriptorParams);
  facebook::react::ScrollViewComponentDescriptor scrollDescriptor(descriptorParams);

  NoOpShadowTreeDelegate shadowTreeDelegate;
  facebook::react::ShadowTree shadowTree(kSurfaceId, {}, {}, shadowTreeDelegate, *contextContainer);
  auto coordinator = shadowTree.getMountingCoordinator();

  RCTMountingManager *mountingManager = [RCTMountingManager new];
  [mountingManager.componentViewRegistry.componentViewFactory registerComponentViewClass:[RCTViewComponentView class]];
  [mountingManager.componentViewRegistry.componentViewFactory
      registerComponentViewClass:[RCTScrollViewComponentView class]];
  RCTPreDiffOrderTestDelegate *delegate = [RCTPreDiffOrderTestDelegate new];
  delegate.scrollViewTag = kScrollViewTag;
  mountingManager.delegate = delegate;

  UIView *hostView = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 390, 844)];
  [mountingManager attachSurfaceToView:hostView surfaceId:kSurfaceId];

  using ChildList = std::vector<std::shared_ptr<const facebook::react::ShadowNode>>;
  auto viewProps = std::make_shared<facebook::react::ViewProps>();
  viewProps->collapsable = false;
  auto *viewDescriptorPtr = &viewDescriptor;
  auto makeViewChildren = [viewDescriptorPtr, viewProps, kSurfaceId](int count, facebook::react::Tag baseTag) {
    auto list = std::make_shared<ChildList>();
    list->reserve(static_cast<size_t>(count) + 2);
    for (int i = 0; i < count; ++i) {
      auto family = viewDescriptorPtr->createFamily(
          {.tag = baseTag + static_cast<facebook::react::Tag>(i * 2),
           .surfaceId = kSurfaceId,
           .instanceHandle = nullptr});
      auto state = viewDescriptorPtr->createInitialState(viewProps, family);
      list->push_back(viewDescriptorPtr->createShadowNode(
          facebook::react::ShadowNodeFragment{.props = viewProps, .state = state}, family));
    }
    return list;
  };

  int heavyCount = 512;
  facebook::react::Tag nextBaseTag = 200;
  while (!coordinator->shouldPreDiff() && heavyCount <= 16384) {
    auto heavyChildren = makeViewChildren(heavyCount, nextBaseTag);
    nextBaseTag += static_cast<facebook::react::Tag>(heavyCount * 2 + 10);
    shadowTree.commit(
        [heavyChildren](const facebook::react::RootShadowNode &oldRoot) {
          return std::static_pointer_cast<facebook::react::RootShadowNode>(
              oldRoot.ShadowNode::clone(facebook::react::ShadowNodeFragment{.children = heavyChildren}));
        },
        {.enableStateReconciliation = false, .mountSynchronously = true});
    // Measure pure C++ diff cost without allocating hundreds of UIViews so slow CI runners cannot
    // expire the 450ms scroll window mid-mount.
    coordinator->precomputeMutations();
    coordinator->noteScrollActivity();
    if (!coordinator->shouldPreDiff()) {
      heavyCount *= 2;
    }
  }
  XCTAssertTrue(coordinator->shouldPreDiff());
  shadowTree.commitEmptyTree();
  [mountingManager scheduleTransaction:coordinator];

  auto scrollProps = std::make_shared<ScrollViewProps>();
  scrollProps->scrollToOverflowEnabled = true;
  auto scrollFamily =
      scrollDescriptor.createFamily({.tag = kScrollViewTag, .surfaceId = kSurfaceId, .instanceHandle = nullptr});
  auto scrollState = scrollDescriptor.createInitialState(scrollProps, scrollFamily);
  auto scrollNode = scrollDescriptor.createShadowNode(
      facebook::react::ShadowNodeFragment{.props = scrollProps, .state = scrollState}, scrollFamily);

  auto trailingFamily =
      viewDescriptor.createFamily({.tag = kTrailingViewTag, .surfaceId = kSurfaceId, .instanceHandle = nullptr});
  auto trailingState = viewDescriptor.createInitialState(viewProps, trailingFamily);
  auto trailingNode = viewDescriptor.createShadowNode(
      facebook::react::ShadowNodeFragment{.props = viewProps, .state = trailingState}, trailingFamily);

  auto firstChildren = makeViewChildren(32, nextBaseTag);
  firstChildren->push_back(scrollNode);
  auto secondChildren = std::make_shared<ChildList>(*firstChildren);
  secondChildren->push_back(trailingNode);

  auto *shadowTreePtr = &shadowTree;
  coordinator->noteScrollActivity();
  dispatch_queue_t bgQueue = dispatch_queue_create("com.facebook.react.tests.prediff", DISPATCH_QUEUE_SERIAL);
  dispatch_sync(bgQueue, ^{
    shadowTreePtr->commit(
        [firstChildren](const facebook::react::RootShadowNode &oldRoot) {
          return std::static_pointer_cast<facebook::react::RootShadowNode>(
              oldRoot.ShadowNode::clone(facebook::react::ShadowNodeFragment{.children = firstChildren}));
        },
        {.enableStateReconciliation = false, .mountSynchronously = true});
    [mountingManager scheduleTransaction:coordinator];

    shadowTreePtr->commit(
        [secondChildren](const facebook::react::RootShadowNode &oldRoot) {
          return std::static_pointer_cast<facebook::react::RootShadowNode>(
              oldRoot.ShadowNode::clone(facebook::react::ShadowNodeFragment{.children = secondChildren}));
        },
        {.enableStateReconciliation = false, .mountSynchronously = true});
    [mountingManager dispatchCommand:kScrollViewTag commandName:@"scrollTo" args:@[ @0, @48, @NO ]];
    [mountingManager scheduleTransaction:coordinator];
  });

  NSPredicate *settled = [NSPredicate predicateWithBlock:^BOOL(id _Nullable, NSDictionary<NSString *, id> *_Nullable) {
    UIView<RCTComponentViewProtocol> *trailingView =
        [mountingManager.componentViewRegistry findComponentViewWithTag:kTrailingViewTag];
    RCTScrollViewComponentView *scrollView =
        (RCTScrollViewComponentView *)[mountingManager.componentViewRegistry findComponentViewWithTag:kScrollViewTag];
    return trailingView != nil && scrollView != nil && fabs(scrollView.scrollView.contentOffset.y - 48.0) < 0.01;
  }];
  XCTNSPredicateExpectation *expectation = [[XCTNSPredicateExpectation alloc] initWithPredicate:settled object:nil];
  [self waitForExpectations:@[ expectation ] timeout:5];

  RCTScrollViewComponentView *mountedScrollView =
      (RCTScrollViewComponentView *)[mountingManager.componentViewRegistry findComponentViewWithTag:kScrollViewTag];
  XCTAssertNotNil(mountedScrollView);
  XCTAssertTrue(delegate.didMountScrollView);
  XCTAssertEqualWithAccuracy(delegate.scrollOffsetAtFirstMount, 0.0, 0.01);
  XCTAssertEqualWithAccuracy(mountedScrollView.scrollView.contentOffset.y, 48.0, 0.01);

  // Drain any trailing coalesced block on `_preDiffQueue` before tearing down the surface.
  dispatch_sync(bgQueue, ^{
    [mountingManager dispatchCommand:kScrollViewTag commandName:@"scrollTo" args:@[ @0, @64, @NO ]];
  });
  NSPredicate *drained = [NSPredicate predicateWithBlock:^BOOL(id _Nullable, NSDictionary<NSString *, id> *_Nullable) {
    return fabs(mountedScrollView.scrollView.contentOffset.y - 64.0) < 0.01;
  }];
  XCTNSPredicateExpectation *drainExpectation = [[XCTNSPredicateExpectation alloc] initWithPredicate:drained
                                                                                              object:nil];
  [self waitForExpectations:@[ drainExpectation ] timeout:5];

  shadowTree.commitEmptyTree();
  [mountingManager scheduleTransaction:coordinator];
  [mountingManager detachSurfaceFromView:hostView surfaceId:kSurfaceId];
}
// NOLINTEND(cppcoreguidelines-pro-type-vararg, misc-throw-by-value-catch-by-reference)

@end

#endif
