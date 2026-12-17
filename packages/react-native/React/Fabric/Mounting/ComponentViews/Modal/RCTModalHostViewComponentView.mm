/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTModalHostViewComponentView.h"

#import <React/RCTMountingTransactionObserving.h>
#import <React/UIView+React.h>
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

// Matches the dimming UIKit applies behind its own sheets.
static const CGFloat RCTModalHostContentSizedDimAmount = 0.4;

/**
 * Presents a content-sized modal centered in the safe area over a dimming view. The dimming view fades alongside the
 * modal's own transition and receives every press outside the modal content.
 */
@interface RCTModalHostPresentationController : UIPresentationController

@property (nonatomic, assign) BOOL dimsBackground;
@property (nonatomic, copy) void (^onOutsidePress)(void);
@property (nonatomic, copy) void (^onContainerBoundsChange)(CGRect bounds, CGRect safeAreaBounds);

@end

@implementation RCTModalHostPresentationController {
  UIView *_dimmingView;
  CGRect _containerSafeAreaBounds;
}

- (UIView *)dimmingView
{
  if (!_dimmingView) {
    _dimmingView = [UIView new];
    _dimmingView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    [self updateDimmingColor];
    [_dimmingView addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:self
                                                                               action:@selector(handleOutsidePress)]];
  }
  return _dimmingView;
}

- (void)updateDimmingColor
{
  _dimmingView.backgroundColor = [UIColor colorWithWhite:0
                                                   alpha:_dimsBackground ? RCTModalHostContentSizedDimAmount : 0];
}

- (void)handleOutsidePress
{
  if (_onOutsidePress) {
    _onOutsidePress();
  }
}

- (void)setDimsBackground:(BOOL)dimsBackground
{
  _dimsBackground = dimsBackground;
  [self updateDimmingColor];
}

- (CGRect)containerSafeAreaBounds
{
  return UIEdgeInsetsInsetRect(self.containerView.bounds, self.containerView.safeAreaInsets);
}

- (CGRect)frameOfPresentedViewInContainerView
{
  CGRect area = [self containerSafeAreaBounds];
  CGSize size = self.presentedViewController.preferredContentSize;
  return CGRectMake(
      round(CGRectGetMidX(area) - size.width / 2),
      round(CGRectGetMidY(area) - size.height / 2),
      size.width,
      size.height);
}

- (void)presentationTransitionWillBegin
{
  [super presentationTransitionWillBegin];
  UIView *dimmingView = self.dimmingView;
  dimmingView.frame = self.containerView.bounds;
  dimmingView.alpha = 0;
  [self.containerView insertSubview:dimmingView atIndex:0];
  self.containerView.accessibilityViewIsModal = YES;
  [self animateDimmingViewToAlpha:1];
}

- (void)dismissalTransitionWillBegin
{
  [super dismissalTransitionWillBegin];
  [self animateDimmingViewToAlpha:0];
}

- (void)animateDimmingViewToAlpha:(CGFloat)alpha
{
  UIView *dimmingView = _dimmingView;
  id<UIViewControllerTransitionCoordinator> coordinator = self.presentedViewController.transitionCoordinator;
  if (coordinator.isAnimated) {
    [coordinator
        animateAlongsideTransition:^(id<UIViewControllerTransitionCoordinatorContext> context) {
          dimmingView.alpha = alpha;
        }
                        completion:nil];
  } else {
    dimmingView.alpha = alpha;
  }
}

- (void)containerViewWillLayoutSubviews
{
  [super containerViewWillLayoutSubviews];
  CGRect bounds = self.containerView.bounds;
  _dimmingView.frame = bounds;
  self.presentedView.frame = [self frameOfPresentedViewInContainerView];
  CGRect safeAreaBounds = [self containerSafeAreaBounds];
  if (!CGRectEqualToRect(_containerSafeAreaBounds, safeAreaBounds)) {
    _containerSafeAreaBounds = safeAreaBounds;
    if (_onContainerBoundsChange) {
      _onContainerBoundsChange(bounds, safeAreaBounds);
    }
  }
}

- (CGSize)sizeForChildContentContainer:(id<UIContentContainer>)container withParentContainerSize:(CGSize)parentSize
{
  return container.preferredContentSize;
}

- (void)preferredContentSizeDidChangeForChildContentContainer:(id<UIContentContainer>)container
{
  [super preferredContentSizeDidChangeForChildContentContainer:container];
  [self.containerView setNeedsLayout];
}

@end

static ModalHostViewEventEmitter::OnOrientationChange onOrientationChangeStruct(CGRect rect)
{
  ;
  auto orientation = rect.size.width < rect.size.height
      ? ModalHostViewEventEmitter::OnOrientationChangeOrientation::Portrait
      : ModalHostViewEventEmitter::OnOrientationChangeOrientation::Landscape;
  return {orientation};
}

@interface RCTModalHostViewComponentView () <
    RCTFabricModalHostViewControllerDelegate,
    RCTMountingTransactionObserving,
    UIViewControllerTransitioningDelegate>

@property (nonatomic, weak) UIView *accessibilityFocusedView;

@end

@implementation RCTModalHostViewComponentView {
  RCTFabricModalHostViewController *_viewController;
  ModalHostViewShadowNode::ConcreteState::Shared _state;
  BOOL _shouldAnimatePresentation;
  BOOL _shouldPresent;
  BOOL _isPresented;
  BOOL _modalInPresentation;
  BOOL _contentSized;
  BOOL _isChangingPresentation;
  BOOL _presentsAgain;
  BOOL _needsPresentationChange;
  BOOL _allowOutsidePressDismissal;
  BOOL _transparent;
  CGSize _contentSizedScreenSize;
  __weak UIView *_contentView;
  __weak RCTModalHostPresentationController *_presentationController;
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
  if (!_shouldPresent && _presentsAgain && !_isChangingPresentation) {
    // Hidden while waiting to be presented again: the modal session ends here.
    _presentsAgain = NO;
    auto eventEmitter = [self modalEventEmitter];
    if (eventEmitter) {
      eventEmitter->onDismiss(ModalHostViewEventEmitter::OnDismiss{});
    }
    [self restoreAccessibilityFocusedView];
  }
  BOOL hasContentSize = !_contentSized ||
      (self.viewController.preferredContentSize.width > 0 && self.viewController.preferredContentSize.height > 0);
  BOOL shouldBePresented =
      !_isPresented && !_isChangingPresentation && _shouldPresent && self.window != nil && hasContentSize;
  if (shouldBePresented) {
    // Presenting again for a presentation change continues the same modal session.
    BOOL isPresentationChange = _presentsAgain;
    _presentsAgain = NO;
    _needsPresentationChange = NO;
    // Sheets size themselves from it, so a previous content size must not carry over.
    if (!_contentSized) {
      self.viewController.preferredContentSize = CGSizeZero;
    }
    if (!isPresentationChange) {
      [self saveAccessibilityFocusedView];
    }
    self.viewController.presentationController.delegate = self;
    self.viewController.modalInPresentation = _modalInPresentation;
#if !TARGET_OS_TV
    [self.viewController captureStatusBarAppearance];
#endif

    _isPresented = YES;
    [self presentViewController:self.viewController
                       animated:_shouldAnimatePresentation
                     completion:^{
                       auto eventEmitter = [self modalEventEmitter];
                       if (eventEmitter && !isPresentationChange) {
                         eventEmitter->onShow(ModalHostViewEventEmitter::OnShow{});
                       }
                       [self presentAgainIfNeeded];
                     }];
  }

  BOOL shouldBeHidden = _isPresented && (!_shouldPresent || !self.superview);
  if (shouldBeHidden) {
    _isPresented = NO;
    // To animate dismissal of view controller, snapshot of
    // view hierarchy needs to be added to the UIViewController.
    UIView *snapshot = [self.viewController.view snapshotViewAfterScreenUpdates:NO];
    if (_shouldPresent) {
      [self.viewController.view addSubview:snapshot];
    }

    [self dismissViewController:self.viewController
                       animated:_shouldAnimatePresentation
                     completion:^{
                       [snapshot removeFromSuperview];
                       auto eventEmitter = [self modalEventEmitter];
                       if (eventEmitter) {
                         eventEmitter->onDismiss(ModalHostViewEventEmitter::OnDismiss{});
                       }

                       [self restoreAccessibilityFocusedView];
                     }];
  }
}

// A presented modal only changes presentation style by being presented again, once no transition is running.
- (void)presentAgainIfNeeded
{
  if (!_needsPresentationChange || !_isPresented || !_shouldPresent) {
    return;
  }
  UIViewController *viewController = self.viewController;
  id<UIViewControllerTransitionCoordinator> coordinator = viewController.transitionCoordinator;
  __weak __typeof(self) weakSelf = self;
  void (^retry)(void) = ^{
    dispatch_async(dispatch_get_main_queue(), ^{
      [weakSelf presentAgainIfNeeded];
    });
  };
  if (coordinator != nil &&
      [coordinator animateAlongsideTransition:nil
                                   completion:^(id<UIViewControllerTransitionCoordinatorContext> context) {
                                     retry();
                                   }]) {
    return;
  }
  // The present completion tries again.
  if (viewController.isBeingPresented) {
    return;
  }
  if (coordinator != nil || viewController.isBeingDismissed) {
    retry();
    return;
  }
  _needsPresentationChange = NO;
  [self presentAgainForPresentationChange];
}

- (void)presentAgainForPresentationChange
{
  _isPresented = NO;
  _isChangingPresentation = YES;
  _presentsAgain = YES;
  [self dismissViewController:self.viewController
                     animated:NO
                   completion:^{
                     self->_isChangingPresentation = NO;
                     [self ensurePresentedOnlyIfNeeded];
                   }];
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
  if (_contentSized && self.window != nil) {
    [self updateContentSizedScreenSize:UIEdgeInsetsInsetRect(self.window.bounds, self.window.safeAreaInsets).size];
  }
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
  // A content-sized modal's view is only as large as its content; its container reports the screen bounds instead.
  if (_contentSized) {
    return;
  }
  [self emitOrientationChange:newBounds];
  [self updateScreenSize:newBounds.size];
}

- (void)emitOrientationChange:(CGRect)bounds
{
  auto eventEmitter = [self modalEventEmitter];
  if (eventEmitter) {
    eventEmitter->onOrientationChange(onOrientationChangeStruct(bounds));
  }
}

- (void)updateScreenSize:(CGSize)size
{
  if (_state != nullptr) {
    auto newState = ModalHostViewState{RCTSizeFromCGSize(size)};
    _state->updateState(std::move(newState));
  }
}

- (void)updateContentSizedScreenSize:(CGSize)size
{
  if (size.width > 0 && size.height > 0 && !CGSizeEqualToSize(_contentSizedScreenSize, size)) {
    _contentSizedScreenSize = size;
    [self updateScreenSize:size];
  }
}

#pragma mark - RCTComponentViewProtocol

+ (ComponentDescriptorProvider)componentDescriptorProvider
{
  return concreteComponentDescriptorProvider<ModalHostViewComponentDescriptor>();
}

#pragma mark - RCTMountingTransactionObserving

- (void)mountingTransactionDidMount:(const MountingTransaction &)transaction
               withSurfaceTelemetry:(const SurfaceTelemetry &)surfaceTelemetry
{
  if (!_contentSized) {
    return;
  }
  CGSize contentSize = _contentView.frame.size;
  if (!CGSizeEqualToSize(self.viewController.preferredContentSize, contentSize)) {
    self.viewController.preferredContentSize = contentSize;
  }
  [self ensurePresentedOnlyIfNeeded];
}

- (void)prepareForRecycle
{
  [super prepareForRecycle];
  _state.reset();
  _viewController = nil;
  _isPresented = NO;
  _shouldPresent = NO;
  _presentationController.onOutsidePress = nil;
  _presentationController.onContainerBoundsChange = nil;
  _presentationController = nil;
  _contentView = nil;
  _contentSized = NO;
  _isChangingPresentation = NO;
  _presentsAgain = NO;
  _needsPresentationChange = NO;
  _allowOutsidePressDismissal = NO;
  _transparent = NO;
  _contentSizedScreenSize = CGSizeZero;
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

  BOOL contentSizedChanged = _contentSized != newProps.contentSized;
  _contentSized = newProps.contentSized;
  if (contentSizedChanged) {
    _contentSizedScreenSize = CGSizeZero;
  }
  if (contentSizedChanged && _contentSized) {
    self.viewController.preferredContentSize = CGSizeZero;
    if (self.window != nil) {
      [self updateContentSizedScreenSize:UIEdgeInsetsInsetRect(self.window.bounds, self.window.safeAreaInsets).size];
    }
  }
  _allowOutsidePressDismissal = newProps.allowOutsidePressDismissal;
  _transparent = newProps.transparent;
  if (_contentSized) {
    self.viewController.modalPresentationStyle = UIModalPresentationCustom;
    self.viewController.transitioningDelegate = self;
  } else {
    self.viewController.modalPresentationStyle = presentationConfiguration(newProps);
    self.viewController.transitioningDelegate = nil;
  }
#if !TARGET_OS_TV
  self.viewController.modalPresentationCapturesStatusBarAppearance = _contentSized;
#endif
  [self configurePresentationController:_presentationController];

  if (oldViewProps.allowSwipeDismissal != newProps.allowSwipeDismissal) {
    _modalInPresentation = !newProps.allowSwipeDismissal;
    self.viewController.modalInPresentation = _modalInPresentation;
  }

  _shouldPresent = newProps.visible;
  if (contentSizedChanged && _isPresented && _shouldPresent) {
    _needsPresentationChange = YES;
    [self presentAgainIfNeeded];
  } else {
    [self ensurePresentedOnlyIfNeeded];
  }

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
  if (index == 0) {
    _contentView = childComponentView;
  }
}

- (void)unmountChildComponentView:(UIView<RCTComponentViewProtocol> *)childComponentView index:(NSInteger)index
{
  [childComponentView removeFromSuperview];
  if (childComponentView == _contentView) {
    _contentView = nil;
  }
}

#pragma mark - UIViewControllerTransitioningDelegate

- (UIPresentationController *)presentationControllerForPresentedViewController:(UIViewController *)presented
                                                      presentingViewController:(UIViewController *)presenting
                                                          sourceViewController:(UIViewController *)source
{
  RCTModalHostPresentationController *presentationController =
      [[RCTModalHostPresentationController alloc] initWithPresentedViewController:presented
                                                         presentingViewController:presenting];
  __weak __typeof(self) weakSelf = self;
  presentationController.onOutsidePress = ^{
    [weakSelf handleOutsidePress];
  };
  presentationController.onContainerBoundsChange = ^(CGRect bounds, CGRect safeAreaBounds) {
    [weakSelf containerBoundsDidChange:bounds safeAreaBounds:safeAreaBounds];
  };
  [self configurePresentationController:presentationController];
  _presentationController = presentationController;
  return presentationController;
}

- (void)configurePresentationController:(RCTModalHostPresentationController *)presentationController
{
  presentationController.dimsBackground = !_transparent;
}

- (void)containerBoundsDidChange:(CGRect)bounds safeAreaBounds:(CGRect)safeAreaBounds
{
  if (_contentSized) {
    [self emitOrientationChange:bounds];
    [self updateContentSizedScreenSize:safeAreaBounds.size];
  }
}

- (void)handleOutsidePress
{
  auto eventEmitter = [self modalEventEmitter];
  if (eventEmitter && _contentSized && _allowOutsidePressDismissal) {
    eventEmitter->onRequestClose({});
  }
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
  auto eventEmitter = [self modalEventEmitter];
  const auto &props = static_cast<const ModalHostViewProps &>(*_props);

  if (eventEmitter && props.allowSwipeDismissal) {
    eventEmitter->onRequestClose({});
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
