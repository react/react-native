/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTFabricModalHostViewController.h>
#import <React/RCTModalHostViewComponentView.h>
#import <XCTest/XCTest.h>
#import <react/featureflags/ReactNativeFeatureFlags.h>
#import <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#import <react/renderer/components/FBReactNativeSpec/Props.h>

#if TARGET_OS_IOS

@interface RCTModalHostViewComponentView (RCTTesting)
- (RCTFabricModalHostViewController *)viewController;
@end

using facebook::react::ModalHostViewAnimationType;
using facebook::react::ModalHostViewProps;
using facebook::react::ReactNativeFeatureFlags;
using facebook::react::ReactNativeFeatureFlagsDefaults;

namespace {

class RCTSerializeModalFeatureFlagsProvider : public ReactNativeFeatureFlagsDefaults {
 public:
  explicit RCTSerializeModalFeatureFlagsProvider(bool enabled) : _enabled(enabled) {}

  bool serializeModalPresentationIOS() override
  {
    return _enabled;
  }

 private:
  bool _enabled;
};

} // namespace

// Simulates a modal that is itself presenting a child, without a window or presentation animation.
@interface RCTFakeModalViewController : UIViewController
@property (nonatomic, strong) UIViewController *fakePresentedViewController;
@property (nonatomic, weak) UIViewController *fakePresentingViewController;
@property (nonatomic, assign) NSInteger dismissCallCount;
@end

@implementation RCTFakeModalViewController

- (UIViewController *)presentedViewController
{
  return _fakePresentedViewController;
}

- (UIViewController *)presentingViewController
{
  return _fakePresentingViewController;
}

- (void)dismissViewControllerAnimated:(BOOL)animated completion:(void (^)(void))completion
{
  self.dismissCallCount++;
  if (completion) {
    completion();
  }
}

@end

@interface RCTModalHostViewComponentViewTests : XCTestCase
@end

@implementation RCTModalHostViewComponentViewTests

// Dismissing a modal that is itself presenting a child (e.g. the "Undo Typing" alert) must
// dismiss the whole stack through the presenting view controller, otherwise the modal is left
// stuck onscreen (#58326).
- (void)testDismissViewControllerDismissesWholeStackWhenChildIsPresented
{
  RCTModalHostViewComponentView *view = [[RCTModalHostViewComponentView alloc] initWithFrame:CGRectZero];

  RCTFakeModalViewController *presentingViewController = [RCTFakeModalViewController new];
  RCTFakeModalViewController *modalViewController = [RCTFakeModalViewController new];
  RCTFakeModalViewController *presentedChildViewController = [RCTFakeModalViewController new];

  modalViewController.fakePresentedViewController = presentedChildViewController;
  modalViewController.fakePresentingViewController = presentingViewController;

  __block BOOL completionCalled = NO;
  [view dismissViewController:modalViewController
                     animated:NO
                   completion:^{
                     completionCalled = YES;
                   }];

  XCTAssertEqual(presentingViewController.dismissCallCount, 1);
  XCTAssertEqual(modalViewController.dismissCallCount, 0);
  XCTAssertTrue(completionCalled);
}

- (void)testDismissViewControllerFallsBackToModalWhenPresentingViewControllerIsNil
{
  RCTModalHostViewComponentView *view = [[RCTModalHostViewComponentView alloc] initWithFrame:CGRectZero];

  RCTFakeModalViewController *modalViewController = [RCTFakeModalViewController new];
  modalViewController.fakePresentedViewController = [RCTFakeModalViewController new];
  modalViewController.fakePresentingViewController = nil;

  __block BOOL completionCalled = NO;
  [view dismissViewController:modalViewController
                     animated:NO
                   completion:^{
                     completionCalled = YES;
                   }];

  XCTAssertEqual(modalViewController.dismissCallCount, 1);
  XCTAssertTrue(completionCalled);
}

- (void)testDismissViewControllerWithNoPresentedChildDismissesDirectly
{
  RCTModalHostViewComponentView *view = [[RCTModalHostViewComponentView alloc] initWithFrame:CGRectZero];

  RCTFakeModalViewController *modalViewController = [RCTFakeModalViewController new];

  __block BOOL completionCalled = NO;
  [view dismissViewController:modalViewController
                     animated:NO
                   completion:^{
                     completionCalled = YES;
                   }];

  XCTAssertEqual(modalViewController.dismissCallCount, 1);
  XCTAssertTrue(completionCalled);
}

@end

@interface RCTFakePresentingViewController : UIViewController
@property (nonatomic, strong, nullable) UIViewController *trackedPresentedViewController;
@property (nonatomic, copy, nullable) void (^pendingDismissCompletion)(void);
@property (nonatomic, assign) BOOL deferDismissCompletion;
@property (nonatomic, assign) BOOL refusesPresentation;
@property (nonatomic, assign) BOOL fakeBeingDismissed;
@property (nonatomic, assign) NSInteger presentCallCount;
@property (nonatomic, strong, nullable) id fakeTransitionCoordinator;
@end

@implementation RCTFakePresentingViewController

- (UIViewController *)presentedViewController
{
  return _trackedPresentedViewController;
}

- (BOOL)isBeingDismissed
{
  return _fakeBeingDismissed || [super isBeingDismissed];
}

- (id<UIViewControllerTransitionCoordinator>)transitionCoordinator
{
  return self.fakeTransitionCoordinator ?: [super transitionCoordinator];
}

// Mirrors UIKit: a refused presentation changes no state and never calls the completion.
- (void)presentViewController:(UIViewController *)viewControllerToPresent
                     animated:(BOOL)flag
                   completion:(void (^)(void))completion
{
  self.presentCallCount++;
  if (self.refusesPresentation || self.trackedPresentedViewController != nil) {
    return;
  }
  self.trackedPresentedViewController = viewControllerToPresent;
  if (completion) {
    completion();
  }
}

@end

@interface RCTFakeTransitionCoordinator : NSObject
@property (nonatomic, copy, nullable) void (^completion)(id<UIViewControllerTransitionCoordinatorContext>);
@property (nonatomic, assign) NSInteger animateCallCount;
@end

@implementation RCTFakeTransitionCoordinator

- (BOOL)animateAlongsideTransition:(void (^)(id<UIViewControllerTransitionCoordinatorContext>))animation
                        completion:(void (^)(id<UIViewControllerTransitionCoordinatorContext>))completion
{
  self.animateCallCount++;
  self.completion = completion;
  return YES;
}

@end

@interface RCTTestableModalHostViewComponentView : RCTModalHostViewComponentView
@property (nonatomic, weak) RCTFakePresentingViewController *fakePresenter;
@property (nonatomic, assign) NSInteger presentCallCount;
@property (nonatomic, assign) NSInteger dismissCallCount;
@end

@implementation RCTTestableModalHostViewComponentView

- (UIViewController *)reactViewController
{
  return self.fakePresenter;
}

- (void)presentViewController:(UIViewController *)modalViewController
                     animated:(BOOL)animated
                   completion:(void (^)(void))completion
{
  self.presentCallCount++;
  self.fakePresenter.trackedPresentedViewController = modalViewController;
  if (completion) {
    completion();
  }
}

- (void)dismissViewController:(UIViewController *)modalViewController
                     animated:(BOOL)animated
                   completion:(void (^)(void))completion
{
  self.dismissCallCount++;
  RCTFakePresentingViewController *presenter = self.fakePresenter;
  void (^finish)(void) = ^{
    if (presenter.trackedPresentedViewController == modalViewController) {
      presenter.trackedPresentedViewController = nil;
    }
    if (completion) {
      completion();
    }
  };
  if (presenter.deferDismissCompletion) {
    presenter.pendingDismissCompletion = finish;
  } else {
    finish();
  }
}

@end

// Uses the real presentation walk and refusal handling, while a chain of fake controllers mirrors
// UIKit's presentation state.
@interface RCTWalkTestableModalHostViewComponentView : RCTModalHostViewComponentView
@property (nonatomic, weak) UIViewController *fakeReactViewController;
@property (nonatomic, assign) NSInteger dismissCallCount;
@end

@implementation RCTWalkTestableModalHostViewComponentView

- (UIViewController *)reactViewController
{
  return self.fakeReactViewController;
}

- (void)dismissViewController:(UIViewController *)modalViewController
                     animated:(BOOL)animated
                   completion:(void (^)(void))completion
{
  self.dismissCallCount++;
  RCTFakePresentingViewController *presenter = nil;
  UIViewController *current = self.fakeReactViewController;
  while ([current isKindOfClass:[RCTFakePresentingViewController class]]) {
    RCTFakePresentingViewController *candidate = (RCTFakePresentingViewController *)current;
    if (candidate.trackedPresentedViewController == modalViewController) {
      presenter = candidate;
      break;
    }
    current = candidate.trackedPresentedViewController;
  }
  void (^finish)(void) = ^{
    if (presenter.trackedPresentedViewController == modalViewController) {
      presenter.trackedPresentedViewController = nil;
    }
    if (completion) {
      completion();
    }
  };
  if (presenter.deferDismissCompletion) {
    presenter.pendingDismissCompletion = finish;
  } else {
    finish();
  }
}

@end

static RCTWalkTestableModalHostViewComponentView *RCTMakeWalkTestableModal(
    UIViewController *reactViewController,
    UIView *hostView)
{
  RCTWalkTestableModalHostViewComponentView *modal =
      [[RCTWalkTestableModalHostViewComponentView alloc] initWithFrame:CGRectZero];
  modal.fakeReactViewController = reactViewController;
  [hostView addSubview:modal];
  return modal;
}

static void RCTPumpMainQueue(void)
{
  XCTestExpectation *exp = [[XCTestExpectation alloc] initWithDescription:@"main queue"];
  dispatch_async(dispatch_get_main_queue(), ^{
    [exp fulfill];
  });
  (void)[XCTWaiter waitForExpectations:@[ exp ] timeout:2.0];
}

static void RCTUpdateModalVisible(RCTModalHostViewComponentView *modal, BOOL visible)
{
  auto props = std::make_shared<ModalHostViewProps>();
  props->visible = visible;
  props->animationType = ModalHostViewAnimationType::None;
  props->allowSwipeDismissal = YES;
  [modal updateProps:props oldProps:std::make_shared<ModalHostViewProps>()];
}

@interface RCTModalHostViewSerializationTests : XCTestCase
@end

@implementation RCTModalHostViewSerializationTests

- (void)tearDown
{
  ReactNativeFeatureFlags::dangerouslyReset();
  [super tearDown];
}

- (void)testQueuesOverlappingSiblingAndDrainsAfterDismissal
{
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<RCTSerializeModalFeatureFlagsProvider>(true));

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  RCTFakePresentingViewController *presenter = [RCTFakePresentingViewController new];
  presenter.deferDismissCompletion = YES;
  [window addSubview:presenter.view];

  RCTTestableModalHostViewComponentView *modalA =
      [[RCTTestableModalHostViewComponentView alloc] initWithFrame:CGRectZero];
  modalA.fakePresenter = presenter;
  RCTTestableModalHostViewComponentView *modalB =
      [[RCTTestableModalHostViewComponentView alloc] initWithFrame:CGRectZero];
  modalB.fakePresenter = presenter;
  [presenter.view addSubview:modalA];
  [presenter.view addSubview:modalB];

  RCTUpdateModalVisible(modalA, YES);
  XCTAssertEqual(modalA.presentCallCount, 1);

  // Overlapping sibling B queues while A is presented.
  RCTUpdateModalVisible(modalB, YES);
  XCTAssertEqual(modalB.presentCallCount, 0);

  // B stays queued until A's native dismissal finishes.
  RCTUpdateModalVisible(modalA, NO);
  XCTAssertEqual(modalA.dismissCallCount, 1);
  XCTAssertEqual(modalB.presentCallCount, 0);

  XCTAssertNotNil(presenter.pendingDismissCompletion);
  presenter.pendingDismissCompletion();
  presenter.pendingDismissCompletion = nil;
  RCTPumpMainQueue();

  XCTAssertEqual(modalB.presentCallCount, 1);
}

- (void)testDrainsQueuedSiblingInsideNavigationContainer
{
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<RCTSerializeModalFeatureFlagsProvider>(true));

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  RCTFakePresentingViewController *childPresenter = [RCTFakePresentingViewController new];
  childPresenter.deferDismissCompletion = YES;
  UINavigationController *navController = [[UINavigationController alloc] initWithRootViewController:childPresenter];
  [window addSubview:navController.view];
  [navController.view layoutIfNeeded];

  RCTTestableModalHostViewComponentView *modalA =
      [[RCTTestableModalHostViewComponentView alloc] initWithFrame:CGRectZero];
  modalA.fakePresenter = childPresenter;
  RCTTestableModalHostViewComponentView *modalB =
      [[RCTTestableModalHostViewComponentView alloc] initWithFrame:CGRectZero];
  modalB.fakePresenter = childPresenter;
  [childPresenter.view addSubview:modalA];
  [childPresenter.view addSubview:modalB];

  RCTUpdateModalVisible(modalA, YES);
  RCTUpdateModalVisible(modalB, YES);
  XCTAssertEqual(modalB.presentCallCount, 0);

  RCTUpdateModalVisible(modalA, NO);
  XCTAssertNotNil(childPresenter.pendingDismissCompletion);
  childPresenter.pendingDismissCompletion();
  childPresenter.pendingDismissCompletion = nil;
  RCTPumpMainQueue();

  XCTAssertEqual(modalB.presentCallCount, 1);
}

- (void)testSwipeDismissalDrainsNextQueuedSibling
{
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<RCTSerializeModalFeatureFlagsProvider>(true));

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  RCTFakePresentingViewController *presenter = [RCTFakePresentingViewController new];
  [window addSubview:presenter.view];

  RCTTestableModalHostViewComponentView *modalA =
      [[RCTTestableModalHostViewComponentView alloc] initWithFrame:CGRectZero];
  modalA.fakePresenter = presenter;
  RCTTestableModalHostViewComponentView *modalB =
      [[RCTTestableModalHostViewComponentView alloc] initWithFrame:CGRectZero];
  modalB.fakePresenter = presenter;
  [presenter.view addSubview:modalA];
  [presenter.view addSubview:modalB];

  RCTUpdateModalVisible(modalA, YES);
  RCTUpdateModalVisible(modalB, YES);
  XCTAssertEqual(modalB.presentCallCount, 0);

  presenter.trackedPresentedViewController = nil;
  [modalA presentationControllerDidDismiss:nil];
  RCTPumpMainQueue();

  XCTAssertEqual(modalB.presentCallCount, 1);
}

- (void)testFeatureFlagOffPreservesLegacyBehavior
{
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<RCTSerializeModalFeatureFlagsProvider>(false));

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  RCTFakePresentingViewController *presenter = [RCTFakePresentingViewController new];
  [window addSubview:presenter.view];

  RCTTestableModalHostViewComponentView *modalA =
      [[RCTTestableModalHostViewComponentView alloc] initWithFrame:CGRectZero];
  modalA.fakePresenter = presenter;
  RCTTestableModalHostViewComponentView *modalB =
      [[RCTTestableModalHostViewComponentView alloc] initWithFrame:CGRectZero];
  modalB.fakePresenter = presenter;
  [presenter.view addSubview:modalA];
  [presenter.view addSubview:modalB];

  RCTUpdateModalVisible(modalA, YES);
  RCTUpdateModalVisible(modalB, YES);

  XCTAssertEqual(modalA.presentCallCount, 1);
  XCTAssertEqual(modalB.presentCallCount, 1);
}

@end

@interface RCTModalHostViewPresenterTests : XCTestCase
@end

@implementation RCTModalHostViewPresenterTests

- (void)setUp
{
  [super setUp];
  ReactNativeFeatureFlags::dangerouslyReset();
}

- (void)tearDown
{
  ReactNativeFeatureFlags::dangerouslyReset();
  [super tearDown];
}

- (void)testPresentsOnTopmostPresentedController
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  RCTFakePresentingViewController *root = [RCTFakePresentingViewController new];
  RCTFakePresentingViewController *sheet = [RCTFakePresentingViewController new];
  RCTFakePresentingViewController *detail = [RCTFakePresentingViewController new];
  root.trackedPresentedViewController = sheet;
  sheet.trackedPresentedViewController = detail;
  [window addSubview:root.view];

  RCTWalkTestableModalHostViewComponentView *modal = RCTMakeWalkTestableModal(root, root.view);
  RCTUpdateModalVisible(modal, YES);

  XCTAssertEqual(root.presentCallCount, 0);
  XCTAssertEqual(sheet.presentCallCount, 0);
  XCTAssertEqual(detail.presentCallCount, 1);
  XCTAssertEqual(detail.trackedPresentedViewController, modal.viewController);

  RCTUpdateModalVisible(modal, NO);
  XCTAssertEqual(modal.dismissCallCount, 1);
  XCTAssertNil(detail.trackedPresentedViewController);
}

- (void)testSkipsPresentedControllerBeingDismissed
{
  ReactNativeFeatureFlags::override(std::make_unique<RCTSerializeModalFeatureFlagsProvider>(false));

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  RCTFakePresentingViewController *root = [RCTFakePresentingViewController new];
  RCTFakePresentingViewController *sheet = [RCTFakePresentingViewController new];
  RCTFakePresentingViewController *dismissing = [RCTFakePresentingViewController new];
  root.trackedPresentedViewController = sheet;
  sheet.trackedPresentedViewController = dismissing;
  dismissing.fakeBeingDismissed = YES;
  // The sheet is still presenting the dismissing controller, so UIKit refuses the attempt.
  sheet.refusesPresentation = YES;
  [window addSubview:root.view];

  RCTWalkTestableModalHostViewComponentView *modal = RCTMakeWalkTestableModal(root, root.view);
  RCTUpdateModalVisible(modal, YES);

  XCTAssertEqual(root.presentCallCount, 0);
  XCTAssertEqual(sheet.presentCallCount, 1);
  XCTAssertEqual(dismissing.presentCallCount, 0);
  XCTAssertEqual(sheet.trackedPresentedViewController, dismissing);
}

- (void)testRetriesAfterRefusedPresentationWhenSerializationDisabled
{
  [self assertRetriesAfterRefusedPresentationWithSerialization:NO];
}

- (void)testRetriesAfterRefusedPresentationWhenSerializationEnabled
{
  [self assertRetriesAfterRefusedPresentationWithSerialization:YES];
}

- (void)assertRetriesAfterRefusedPresentationWithSerialization:(BOOL)serialize
{
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<RCTSerializeModalFeatureFlagsProvider>(serialize));

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  RCTFakePresentingViewController *root = [RCTFakePresentingViewController new];
  root.refusesPresentation = YES;
  [window addSubview:root.view];

  RCTWalkTestableModalHostViewComponentView *modal = RCTMakeWalkTestableModal(root, root.view);
  RCTUpdateModalVisible(modal, YES);
  XCTAssertEqual(root.presentCallCount, 1);
  XCTAssertNil(root.trackedPresentedViewController);

  root.refusesPresentation = NO;
  RCTUpdateModalVisible(modal, YES);
  XCTAssertEqual(root.presentCallCount, 2);
  XCTAssertEqual(root.trackedPresentedViewController, modal.viewController);
}

- (void)testAutomaticallyRetriesRefusedPresentationAfterCoordinatorCompletes
{
  ReactNativeFeatureFlags::override(std::make_unique<RCTSerializeModalFeatureFlagsProvider>(false));

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  RCTFakePresentingViewController *root = [RCTFakePresentingViewController new];
  RCTFakeTransitionCoordinator *coordinator = [RCTFakeTransitionCoordinator new];
  root.refusesPresentation = YES;
  root.fakeBeingDismissed = YES;
  root.fakeTransitionCoordinator = coordinator;
  [window addSubview:root.view];

  RCTWalkTestableModalHostViewComponentView *modal = RCTMakeWalkTestableModal(root, root.view);
  RCTUpdateModalVisible(modal, YES);
  XCTAssertEqual(root.presentCallCount, 1);
  XCTAssertEqual(coordinator.animateCallCount, 1);

  // Nothing retries until UIKit reports the transition finished.
  RCTPumpMainQueue();
  XCTAssertEqual(root.presentCallCount, 1);

  root.refusesPresentation = NO;
  root.fakeBeingDismissed = NO;
  root.fakeTransitionCoordinator = nil;
  XCTAssertNotNil(coordinator.completion);
  coordinator.completion(nil);
  RCTPumpMainQueue();

  XCTAssertEqual(root.presentCallCount, 2);
  XCTAssertEqual(root.trackedPresentedViewController, modal.viewController);
}

- (void)testAutomaticallyRetriesRefusedPresentationAfterDismissalWithoutCoordinator
{
  ReactNativeFeatureFlags::override(std::make_unique<RCTSerializeModalFeatureFlagsProvider>(false));

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  RCTFakePresentingViewController *root = [RCTFakePresentingViewController new];
  RCTFakePresentingViewController *sheet = [RCTFakePresentingViewController new];
  sheet.fakeBeingDismissed = YES;
  root.trackedPresentedViewController = sheet;
  [window addSubview:root.view];

  RCTWalkTestableModalHostViewComponentView *modal = RCTMakeWalkTestableModal(root, root.view);
  RCTUpdateModalVisible(modal, YES);
  XCTAssertEqual(root.presentCallCount, 1);
  XCTAssertEqual(root.trackedPresentedViewController, sheet);

  // The sheet is dismissed without a coordinator; the one-shot retry presents on the root.
  sheet.fakeBeingDismissed = NO;
  root.trackedPresentedViewController = nil;
  RCTPumpMainQueue();

  XCTAssertEqual(root.presentCallCount, 2);
  XCTAssertEqual(root.trackedPresentedViewController, modal.viewController);
}

- (void)testDoesNotLoopWhenRefusedPresentationStaysInTransition
{
  ReactNativeFeatureFlags::override(std::make_unique<RCTSerializeModalFeatureFlagsProvider>(false));

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  RCTFakePresentingViewController *root = [RCTFakePresentingViewController new];
  RCTFakePresentingViewController *sheet = [RCTFakePresentingViewController new];
  sheet.fakeBeingDismissed = YES;
  root.trackedPresentedViewController = sheet;
  [window addSubview:root.view];

  RCTWalkTestableModalHostViewComponentView *modal = RCTMakeWalkTestableModal(root, root.view);
  RCTUpdateModalVisible(modal, YES);
  XCTAssertEqual(root.presentCallCount, 1);

  // The single fallback retry is also refused because the fake transition never finishes.
  RCTPumpMainQueue();
  XCTAssertEqual(root.presentCallCount, 2);
  RCTPumpMainQueue();
  XCTAssertEqual(root.presentCallCount, 2);
  XCTAssertEqual(root.trackedPresentedViewController, sheet);
}

- (void)testDoesNotStackSiblingOverReactNativeModalWhenSerializationDisabled
{
  ReactNativeFeatureFlags::override(std::make_unique<RCTSerializeModalFeatureFlagsProvider>(false));

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  RCTFakePresentingViewController *root = [RCTFakePresentingViewController new];
  [window addSubview:root.view];

  RCTWalkTestableModalHostViewComponentView *modalA = RCTMakeWalkTestableModal(root, root.view);
  RCTWalkTestableModalHostViewComponentView *modalB = RCTMakeWalkTestableModal(root, root.view);
  RCTUpdateModalVisible(modalA, YES);
  XCTAssertEqual(root.presentCallCount, 1);
  XCTAssertEqual(root.trackedPresentedViewController, modalA.viewController);

  // With serialization off, B stops below A's React Native modal and UIKit refuses it on the root
  // rather than stacking B on top of A.
  RCTUpdateModalVisible(modalB, YES);
  XCTAssertEqual(root.presentCallCount, 2);
  XCTAssertEqual(root.trackedPresentedViewController, modalA.viewController);
  XCTAssertNotEqual(root.trackedPresentedViewController, modalB.viewController);
}

- (void)testSerializesModalsPresentedOverForeignController
{
  ReactNativeFeatureFlags::override(std::make_unique<RCTSerializeModalFeatureFlagsProvider>(true));

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  RCTFakePresentingViewController *root = [RCTFakePresentingViewController new];
  RCTFakePresentingViewController *sheet = [RCTFakePresentingViewController new];
  root.trackedPresentedViewController = sheet;
  [window addSubview:root.view];

  RCTWalkTestableModalHostViewComponentView *modalA = RCTMakeWalkTestableModal(root, root.view);
  RCTWalkTestableModalHostViewComponentView *modalB = RCTMakeWalkTestableModal(root, root.view);

  // The sheet already presented by the root must not block the modal.
  RCTUpdateModalVisible(modalA, YES);
  XCTAssertEqual(root.presentCallCount, 0);
  XCTAssertEqual(sheet.presentCallCount, 1);
  XCTAssertEqual(sheet.trackedPresentedViewController, modalA.viewController);

  // A sibling still waits for the active React Native modal, even though it was presented on the
  // sheet rather than on the root.
  RCTUpdateModalVisible(modalB, YES);
  XCTAssertEqual(sheet.presentCallCount, 1);
  XCTAssertEqual(root.presentCallCount, 0);

  RCTUpdateModalVisible(modalA, NO);
  XCTAssertEqual(modalA.dismissCallCount, 1);
  XCTAssertEqual(sheet.presentCallCount, 1);
  RCTPumpMainQueue();

  XCTAssertEqual(sheet.presentCallCount, 2);
  XCTAssertEqual(root.presentCallCount, 0);
  XCTAssertEqual(sheet.trackedPresentedViewController, modalB.viewController);
}

@end

#endif
