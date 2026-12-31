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
@end

@implementation RCTFakePresentingViewController

- (UIViewController *)presentedViewController
{
  return _trackedPresentedViewController;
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

static void RCTPumpMainQueue(void)
{
  XCTestExpectation *exp = [[XCTestExpectation alloc] initWithDescription:@"main queue"];
  dispatch_async(dispatch_get_main_queue(), ^{
    [exp fulfill];
  });
  (void)[XCTWaiter waitForExpectations:@[ exp ] timeout:2.0];
}

static void RCTUpdateModalVisible(RCTModalHostViewComponentView *modal, BOOL visible, BOOL wasVisible = NO)
{
  auto props = std::make_shared<ModalHostViewProps>();
  props->visible = visible;
  props->animationType = ModalHostViewAnimationType::None;
  props->allowSwipeDismissal = YES;
  auto oldProps = std::make_shared<ModalHostViewProps>();
  oldProps->visible = wasVisible;
  [modal updateProps:props oldProps:oldProps];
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

- (void)testExternalDismissalLetsModalPresentAgainWhenSerializationDisabled
{
  [self assertExternalDismissalLetsModalPresentAgainWithSerialization:NO];
}

- (void)testExternalDismissalLetsModalPresentAgainWhenSerializationEnabled
{
  [self assertExternalDismissalLetsModalPresentAgainWithSerialization:YES];
}

- (void)assertExternalDismissalLetsModalPresentAgainWithSerialization:(BOOL)serialize
{
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(std::make_unique<RCTSerializeModalFeatureFlagsProvider>(serialize));

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
  RCTFakePresentingViewController *presenter = [RCTFakePresentingViewController new];
  [window addSubview:presenter.view];
  RCTTestableModalHostViewComponentView *modal =
      [[RCTTestableModalHostViewComponentView alloc] initWithFrame:CGRectZero];
  modal.fakePresenter = presenter;
  [presenter.view addSubview:modal];

  RCTUpdateModalVisible(modal, YES);
  XCTAssertEqual(modal.presentCallCount, 1);

  // Something else dismisses the modal.
  UIViewController *modalVC = presenter.trackedPresentedViewController;
  presenter.trackedPresentedViewController = nil;
  [modalVC viewDidDisappear:NO];
  RCTPumpMainQueue();

  // An update that doesn't change `visible` doesn't bring it back.
  RCTUpdateModalVisible(modal, YES, YES);
  XCTAssertEqual(modal.presentCallCount, 1);

  // There is nothing left to dismiss, and the next `visible` presents it.
  RCTUpdateModalVisible(modal, NO, YES);
  XCTAssertEqual(modal.dismissCallCount, 0);
  RCTUpdateModalVisible(modal, YES, NO);
  XCTAssertEqual(modal.presentCallCount, 2);
}

- (void)testExternalDismissalDrainsNextQueuedSibling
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

  UIViewController *modalVC = presenter.trackedPresentedViewController;
  presenter.trackedPresentedViewController = nil;
  [modalVC viewDidDisappear:NO];
  RCTPumpMainQueue();

  XCTAssertEqual(modalB.presentCallCount, 1);
}

@end

#endif
