/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTModalHostViewComponentView.h"

#import <React/UIView+React.h>
#import <react/featureflags/ReactNativeFeatureFlags.h>
#import <react/renderer/components/FBReactNativeSpec/EventEmitters.h>
#import <react/renderer/components/FBReactNativeSpec/Props.h>
#import <react/renderer/components/modal/ModalHostViewComponentDescriptor.h>
#import <react/renderer/components/modal/ModalHostViewState.h>

#import "RCTConversions.h"

#import "RCTFabricModalHostViewController.h"

#if !TARGET_OS_TV
@interface RCTFabricModalHostViewController ()
- (void)captureStatusBarAppearance;
@end
#endif

using namespace facebook::react;

#if !TARGET_OS_TV
static UIInterfaceOrientationMask supportedOrientationsMask(ModalHostViewSupportedOrientationsMask mask)
{
  UIInterfaceOrientationMask supportedOrientations = 0;

  if (mask & ModalHostViewSupportedOrientations::Portrait) {
    supportedOrientations |= UIInterfaceOrientationMaskPortrait;
  }

  if (mask & ModalHostViewSupportedOrientations::PortraitUpsideDown) {
    supportedOrientations |= UIInterfaceOrientationMaskPortraitUpsideDown;
  }

  if (mask & ModalHostViewSupportedOrientations::Landscape) {
    supportedOrientations |= UIInterfaceOrientationMaskLandscape;
  }

  if (mask & ModalHostViewSupportedOrientations::LandscapeLeft) {
    supportedOrientations |= UIInterfaceOrientationMaskLandscapeLeft;
  }

  if (mask & ModalHostViewSupportedOrientations::LandscapeRight) {
    supportedOrientations |= UIInterfaceOrientationMaskLandscapeRight;
  }

  if (supportedOrientations == 0) {
    if ([[UIDevice currentDevice] userInterfaceIdiom] == UIUserInterfaceIdiomPad) {
      return UIInterfaceOrientationMaskAll;
    } else {
      return UIInterfaceOrientationMaskPortrait;
    }
  }

  return supportedOrientations;
}
#endif

static std::tuple<BOOL, UIModalTransitionStyle> animationConfiguration(const ModalHostViewAnimationType animation)
{
  switch (animation) {
    case ModalHostViewAnimationType::None:
      return std::make_tuple(NO, UIModalTransitionStyleCoverVertical);
    case ModalHostViewAnimationType::Slide:
      return std::make_tuple(YES, UIModalTransitionStyleCoverVertical);
    case ModalHostViewAnimationType::Fade:
      return std::make_tuple(YES, UIModalTransitionStyleCrossDissolve);
  }
}

static UIModalPresentationStyle presentationConfiguration(const ModalHostViewProps &props)
{
  if (props.transparent) {
    return UIModalPresentationOverFullScreen;
  }
  switch (props.presentationStyle) {
    case ModalHostViewPresentationStyle::FullScreen:
      return UIModalPresentationFullScreen;
    case ModalHostViewPresentationStyle::PageSheet:
#if !TARGET_OS_TV
      return UIModalPresentationPageSheet;
#else
      return UIModalPresentationFullScreen;
#endif
    case ModalHostViewPresentationStyle::FormSheet:
#if TARGET_OS_TV
      if (@available(tvOS 26.0, *)) {
        return UIModalPresentationFormSheet;
      } else {
        return UIModalPresentationFullScreen;
      }
#else
      return UIModalPresentationFormSheet;
#endif
    case ModalHostViewPresentationStyle::OverFullScreen:
      return UIModalPresentationOverFullScreen;
  }
}

static ModalHostViewEventEmitter::OnOrientationChange onOrientationChangeStruct(CGRect rect)
{
  ;
  auto orientation = rect.size.width < rect.size.height
      ? ModalHostViewEventEmitter::OnOrientationChangeOrientation::Portrait
      : ModalHostViewEventEmitter::OnOrientationChangeOrientation::Landscape;
  return {orientation};
}

@interface RCTModalHostViewComponentView () <RCTFabricModalHostViewControllerDelegate>

@property (nonatomic, weak) UIView *accessibilityFocusedView;

- (void)ensurePresentedOnlyIfNeeded;

@end

static UIViewController *RCTPresentationContextViewController(UIViewController *controller)
{
  if (!controller) {
    return nil;
  }
  if (controller.presentedViewController.presentingViewController) {
    return controller.presentedViewController.presentingViewController;
  }
  UIViewController *current = controller;
  while (current.parentViewController && !current.definesPresentationContext) {
    current = current.parentViewController;
  }
  return current;
}

static NSMapTable<UIViewController *, NSPointerArray *> *RCTPendingModalsByController(void)
{
  static NSMapTable<UIViewController *, NSPointerArray *> *table;
  static dispatch_once_t onceToken;
  dispatch_once(&onceToken, ^{
    table = [NSMapTable weakToStrongObjectsMapTable];
  });
  return table;
}

static void RCTEnqueuePendingModal(UIViewController *controller, RCTModalHostViewComponentView *modal)
{
  if (!controller || !modal) {
    return;
  }
  NSMapTable<UIViewController *, NSPointerArray *> *table = RCTPendingModalsByController();
  NSPointerArray *queue = [table objectForKey:controller];
  if (!queue) {
    queue = [NSPointerArray weakObjectsPointerArray];
    [table setObject:queue forKey:controller];
  }
  [queue compact];
  for (NSUInteger i = 0; i < queue.count; i++) {
    if ([queue pointerAtIndex:i] == (__bridge void *)modal) {
      return;
    }
  }
  [queue addPointer:(__bridge void *)modal];
}

static void RCTDrainNextPendingModal(UIViewController *controller)
{
  if (!controller) {
    return;
  }
  NSMapTable<UIViewController *, NSPointerArray *> *table = RCTPendingModalsByController();
  NSPointerArray *queue = [table objectForKey:controller];
  NSUInteger remaining = queue.count;
  while (remaining-- > 0 && queue.count > 0) {
    void *ptr = [queue pointerAtIndex:0];
    [queue removePointerAtIndex:0];
    if (ptr == NULL) {
      continue;
    }
    RCTModalHostViewComponentView *next = (__bridge RCTModalHostViewComponentView *)ptr;
    NSUInteger countBefore = queue.count;
    [next ensurePresentedOnlyIfNeeded];
    if (controller.presentedViewController != nil || queue.count > countBefore) {
      break;
    }
  }
  if (queue && queue.count == 0) {
    [table removeObjectForKey:controller];
  }
}

@implementation RCTModalHostViewComponentView {
  RCTFabricModalHostViewController *_viewController;
  ModalHostViewShadowNode::ConcreteState::Shared _state;
  __weak UIViewController *_presentingViewController;
  BOOL _shouldAnimatePresentation;
  BOOL _shouldPresent;
  BOOL _isPresented;
  BOOL _modalInPresentation;
  BOOL _wasDismissedBySwipe;
  BOOL _wasDismissedExternally;
}

- (instancetype)initWithFrame:(CGRect)frame
{
  if (self = [super initWithFrame:frame]) {
    _props = ModalHostViewShadowNode::defaultSharedProps();
    _shouldAnimatePresentation = YES;

    _isPresented = NO;
    _modalInPresentation = YES;
  }

  return self;
}

- (RCTFabricModalHostViewController *)viewController
{
  if (!_viewController) {
    _viewController = [RCTFabricModalHostViewController new];
    _viewController.modalTransitionStyle = UIModalTransitionStyleCoverVertical;
    _viewController.delegate = self;
    _viewController.modalInPresentation = _modalInPresentation;
  }
  return _viewController;
}

- (void)presentViewController:(UIViewController *)modalViewController
                     animated:(BOOL)animated
                   completion:(void (^)(void))completion
{
  UIViewController *controller = [self reactViewController];
  [controller presentViewController:modalViewController animated:animated completion:completion];
}

- (void)dismissViewController:(UIViewController *)modalViewController
                     animated:(BOOL)animated
                   completion:(void (^)(void))completion
{
  if (modalViewController.presentedViewController) {
    // Dismissing a controller that is itself presenting only dismisses its child, so dismiss both.
    UIViewController *presentingViewController = modalViewController.presentingViewController ?: modalViewController;
    [presentingViewController dismissViewControllerAnimated:animated completion:completion];
  } else {
    [modalViewController dismissViewControllerAnimated:animated completion:completion];
  }
}

- (void)ensurePresentedOnlyIfNeeded
{
  BOOL serialize = ReactNativeFeatureFlags::serializeModalPresentationIOS();
  BOOL shouldBePresented = !_isPresented && _shouldPresent && self.window;
  if (shouldBePresented) {
    UIViewController *contextController = nil;
    if (serialize) {
      UIViewController *controller = [self reactViewController];
      contextController = RCTPresentationContextViewController(controller);
      UIViewController *existing = controller.presentedViewController ?: contextController.presentedViewController;
      BOOL transitioning = self.viewController.isBeingDismissed || contextController.isBeingDismissed ||
          contextController.isBeingPresented || contextController.transitionCoordinator != nil ||
          existing.isBeingDismissed || existing.isBeingPresented || existing.transitionCoordinator != nil;
      BOOL existingIsRNModal = [existing isKindOfClass:[RCTFabricModalHostViewController class]];

      if (!controller || transitioning || existingIsRNModal) {
        if (contextController) {
          RCTEnqueuePendingModal(contextController, self);
        }
        if (transitioning) {
          id<UIViewControllerTransitionCoordinator> coordinator = existing.transitionCoordinator
              ?: contextController.transitionCoordinator ?: self.viewController.transitionCoordinator;
          __weak RCTModalHostViewComponentView *weakSelf = self;
          void (^retry)(void) = ^{
            dispatch_async(dispatch_get_main_queue(), ^{
              [weakSelf ensurePresentedOnlyIfNeeded];
            });
          };
          if (!coordinator ||
              ![coordinator animateAlongsideTransition:nil
                                            completion:^(id<UIViewControllerTransitionCoordinatorContext> _ctx) {
                                              retry();
                                            }]) {
            retry();
          }
        }
        return;
      }
    }

    [self saveAccessibilityFocusedView];
    self.viewController.presentationController.delegate = self;
    self.viewController.modalInPresentation = _modalInPresentation;
#if !TARGET_OS_TV
    [self.viewController captureStatusBarAppearance];
#endif

    _isPresented = YES;
    _wasDismissedBySwipe = NO;
    _presentingViewController = contextController;
    UIViewController *modalVC = self.viewController;
    [self presentViewController:modalVC
                       animated:_shouldAnimatePresentation
                     completion:^{
                       if (serialize && self->_viewController != modalVC) {
                         UIViewController *presentingVC = modalVC.presentingViewController ?: contextController;
                         [modalVC dismissViewControllerAnimated:NO
                                                     completion:^{
                                                       dispatch_async(dispatch_get_main_queue(), ^{
                                                         RCTDrainNextPendingModal(presentingVC);
                                                       });
                                                     }];
                         return;
                       }
                       auto eventEmitter = [self modalEventEmitter];
                       if (eventEmitter) {
                         eventEmitter->onShow(ModalHostViewEventEmitter::OnShow{});
                       }
                       if (serialize && self->_isPresented && (!self->_shouldPresent || !self.superview)) {
                         [self ensurePresentedOnlyIfNeeded];
                       }
                     }];
    if (serialize && modalVC.presentingViewController) {
      _presentingViewController = modalVC.presentingViewController;
    }
  }

  BOOL shouldBeHidden = _isPresented && (!_shouldPresent || !self.superview);
  if (shouldBeHidden) {
    if (serialize && self.viewController.isBeingPresented) {
      return;
    }
    _isPresented = NO;
    UIViewController *modalVC = self.viewController;
    UIViewController *presentingVC = modalVC.presentingViewController ?: _presentingViewController;
    _presentingViewController = nil;
    // To animate dismissal of view controller, snapshot of
    // view hierarchy needs to be added to the UIViewController.
    UIView *snapshot = [modalVC.view snapshotViewAfterScreenUpdates:NO];
    if (_shouldPresent) {
      [modalVC.view addSubview:snapshot];
    }

    __weak UIViewController *weakPresentingVC = presentingVC;
    [self dismissViewController:modalVC
                       animated:_shouldAnimatePresentation
                     completion:^{
                       [snapshot removeFromSuperview];
                       auto eventEmitter = [self modalEventEmitter];
                       if (eventEmitter) {
                         eventEmitter->onDismiss(ModalHostViewEventEmitter::OnDismiss{});
                       }

                       [self restoreAccessibilityFocusedView];
                       if (serialize) {
                         dispatch_async(dispatch_get_main_queue(), ^{
                           if (self->_shouldPresent && self.window) {
                             [self ensurePresentedOnlyIfNeeded];
                           } else {
                             RCTDrainNextPendingModal(weakPresentingVC);
                           }
                         });
                       }
                     }];
  }
}

- (std::shared_ptr<const ModalHostViewEventEmitter>)modalEventEmitter
{
  if (!_eventEmitter) {
    return nullptr;
  }

  assert(std::dynamic_pointer_cast<const ModalHostViewEventEmitter>(_eventEmitter));
  return std::static_pointer_cast<const ModalHostViewEventEmitter>(_eventEmitter);
}

#pragma mark - UIView methods

- (void)didMoveToWindow
{
  [super didMoveToWindow];
  [self ensurePresentedOnlyIfNeeded];
}

- (void)didMoveToSuperview
{
  [super didMoveToSuperview];
  [self ensurePresentedOnlyIfNeeded];
}

- (void)saveAccessibilityFocusedView
{
  id focusedElement = UIAccessibilityFocusedElement(nil);
  if (focusedElement && [focusedElement isKindOfClass:[UIView class]]) {
    self.accessibilityFocusedView = (UIView *)focusedElement;
  }
}

- (void)restoreAccessibilityFocusedView
{
  id viewToFocus = self.accessibilityFocusedView;
  if (viewToFocus) {
    UIAccessibilityPostNotification(UIAccessibilityScreenChangedNotification, viewToFocus);
    self.accessibilityFocusedView = nil;
  }
}

#pragma mark - RCTFabricModalHostViewControllerDelegate

- (void)boundsDidChange:(CGRect)newBounds
{
  auto eventEmitter = [self modalEventEmitter];
  if (eventEmitter) {
    eventEmitter->onOrientationChange(onOrientationChangeStruct(newBounds));
  }

  if (_state != nullptr) {
    auto newState = ModalHostViewState{RCTSizeFromCGSize(newBounds.size)};
    _state->updateState(std::move(newState));
  }
}

- (void)modalHostViewControllerDidEndPresentation
{
  // Our own dismissals have already cleared `_isPresented`. For a swipe, UIKit calls
  // `presentationControllerDidDismiss:` after this, so wait for it before deciding who dismissed the modal.
  UIViewController *modalVC = _viewController;
  __weak RCTModalHostViewComponentView *weakSelf = self;
  dispatch_async(dispatch_get_main_queue(), ^{
    [weakSelf handleExternalDismissalOfViewController:modalVC];
  });
}

// Something other than this view dismissed the modal, for example a native sheet it was presented over was closed.
// UIKit doesn't call the presentation controller delegate in that case.
- (void)handleExternalDismissalOfViewController:(UIViewController *)modalVC
{
  if (!_isPresented || _wasDismissedBySwipe || modalVC != _viewController || modalVC.presentingViewController != nil) {
    return;
  }

  UIViewController *presentingVC = _presentingViewController;
  _isPresented = NO;
  _shouldPresent = NO;
  _wasDismissedExternally = YES;
  _presentingViewController = nil;

  auto eventEmitter = [self modalEventEmitter];
  if (eventEmitter) {
    eventEmitter->onDismiss(ModalHostViewEventEmitter::OnDismiss{});
  }
  [self restoreAccessibilityFocusedView];
  if (ReactNativeFeatureFlags::serializeModalPresentationIOS()) {
    RCTDrainNextPendingModal(presentingVC);
  }
}

#pragma mark - RCTComponentViewProtocol

+ (ComponentDescriptorProvider)componentDescriptorProvider
{
  return concreteComponentDescriptorProvider<ModalHostViewComponentDescriptor>();
}

- (void)prepareForRecycle
{
  [super prepareForRecycle];
  if (ReactNativeFeatureFlags::serializeModalPresentationIOS()) {
    _props = ModalHostViewShadowNode::defaultSharedProps();
    _modalInPresentation = YES;
  }
  _state.reset();
  _viewController = nil;
  _presentingViewController = nil;
  _isPresented = NO;
  _shouldPresent = NO;
  _wasDismissedBySwipe = NO;
  _wasDismissedExternally = NO;
}

- (void)updateProps:(const Props::Shared &)props oldProps:(const Props::Shared &)oldProps
{
  const auto &oldViewProps = static_cast<const ModalHostViewProps &>(*_props);
  const auto &newProps = static_cast<const ModalHostViewProps &>(*props);

#if !TARGET_OS_TV
  self.viewController.supportedInterfaceOrientations = supportedOrientationsMask(newProps.supportedOrientations);
#endif

  const auto [shouldAnimate, transitionStyle] = animationConfiguration(newProps.animationType);
  _shouldAnimatePresentation = shouldAnimate;
  self.viewController.modalTransitionStyle = transitionStyle;

  self.viewController.modalPresentationStyle = presentationConfiguration(newProps);

  if (oldViewProps.allowSwipeDismissal != newProps.allowSwipeDismissal) {
    _modalInPresentation = !newProps.allowSwipeDismissal;
    self.viewController.modalInPresentation = _modalInPresentation;
  }

  // After an external dismissal, wait for `visible` to change instead of presenting again on the next update.
  if (oldViewProps.visible != newProps.visible ||
      (!ReactNativeFeatureFlags::serializeModalPresentationIOS() && !_wasDismissedExternally)) {
    _shouldPresent = newProps.visible;
    _wasDismissedExternally = NO;
  }
  [self ensurePresentedOnlyIfNeeded];

  [super updateProps:props oldProps:oldProps];
}

- (void)updateState:(const facebook::react::State::Shared &)state
           oldState:(const facebook::react::State::Shared &)oldState
{
  _state = std::static_pointer_cast<const ModalHostViewShadowNode::ConcreteState>(state);
}

- (void)mountChildComponentView:(UIView<RCTComponentViewProtocol> *)childComponentView index:(NSInteger)index
{
  [self.viewController.view insertSubview:childComponentView atIndex:index];
}

- (void)unmountChildComponentView:(UIView<RCTComponentViewProtocol> *)childComponentView index:(NSInteger)index
{
  [childComponentView removeFromSuperview];
}

#pragma mark - UIAdaptivePresentationControllerDelegate

- (void)presentationControllerDidAttemptToDismiss:(UIPresentationController *)controller
{
  auto eventEmitter = [self modalEventEmitter];
  if (eventEmitter) {
    eventEmitter->onRequestClose({});
  }
}

- (void)presentationControllerDidDismiss:(UIPresentationController *)presentationController
{
  _wasDismissedBySwipe = YES;
  BOOL serialize = ReactNativeFeatureFlags::serializeModalPresentationIOS();
  UIViewController *presentingVC = presentationController.presentingViewController ?: _presentingViewController;
  if (serialize) {
    _isPresented = NO;
    _shouldPresent = NO;
    _presentingViewController = nil;
  }

  auto eventEmitter = [self modalEventEmitter];
  const auto &props = static_cast<const ModalHostViewProps &>(*_props);

  if (eventEmitter && props.allowSwipeDismissal) {
    eventEmitter->onRequestClose({});
  }

  if (serialize) {
    if (eventEmitter) {
      eventEmitter->onDismiss(ModalHostViewEventEmitter::OnDismiss{});
    }
    [self restoreAccessibilityFocusedView];
    dispatch_async(dispatch_get_main_queue(), ^{
      RCTDrainNextPendingModal(presentingVC);
    });
  }
}

@end

#ifdef __cplusplus
extern "C" {
#endif

// Can't the import generated Plugin.h because plugins are not in this BUCK target
Class<RCTComponentViewProtocol> RCTModalHostViewCls(void);

#ifdef __cplusplus
}
#endif

Class<RCTComponentViewProtocol> RCTModalHostViewCls(void)
{
  return RCTModalHostViewComponentView.class;
}
