/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTDefaultReactNativeFactoryDelegate.h"
#import <React/RCTRootView.h>
#import <ReactCommon/RCTHost.h>
#import "RCTAppSetupUtils.h"
#import "RCTDependencyProvider.h"
#if USE_THIRD_PARTY_JSC != 1
#import <React/RCTHermesInstanceFactory.h>
#endif

#import <RCTAnimatedModuleProvider/RCTAnimatedModuleProvider.h>
#import <React/RCTStatusBarAppearance.h>
#import <react/featureflags/ReactNativeFeatureFlags.h>
#import <react/nativemodule/defaults/DefaultTurboModules.h>

@interface RCTRootViewController : UIViewController
@end

@implementation RCTRootViewController

#if !TARGET_OS_TV
- (UIStatusBarStyle)preferredStatusBarStyle
{
  return RCTStatusBarAppearance.style;
}

- (BOOL)prefersStatusBarHidden
{
  return RCTStatusBarAppearance.hidden;
}

- (UIStatusBarAnimation)preferredStatusBarUpdateAnimation
{
  return RCTStatusBarAppearance.updateAnimation;
}

#if defined(__IPHONE_OS_VERSION_MAX_ALLOWED) && __IPHONE_OS_VERSION_MAX_ALLOWED >= 270100 /* __IPHONE_27_1 */
- (UIVerticalBarBehavior)preferredVerticalBarBehavior API_AVAILABLE(ios(27.1))
{
  return RCTStatusBarAppearance.verticalBarDisabled ? UIVerticalBarBehaviorDisabled
                                                    : [super preferredVerticalBarBehavior];
}
#endif
#endif

@end

@implementation RCTDefaultReactNativeFactoryDelegate {
  // C++ Native Animated provider, created once on first use (getTurboModule: may be called
  // concurrently for different module names).
  RCTAnimatedModuleProvider *_animatedModuleProvider;
  dispatch_once_t _animatedModuleProviderToken;
}

@synthesize dependencyProvider;

- (UIViewController *)createRootViewController
{
  return [RCTRootViewController new];
}

- (void)setRootView:(UIView *)rootView toRootViewController:(UIViewController *)rootViewController
{
  rootViewController.view = rootView;
}

- (JSRuntimeFactoryRef)createJSRuntimeFactory
{
#if USE_THIRD_PARTY_JSC != 1
  return jsrt_create_hermes_factory();
#else
  [NSException raise:@"JSRuntimeFactory"
              format:@"createJSRuntimeFactory must be overridden when using third-party JSC"];
  return nil;
#endif
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
- (void)customizeRootView:(RCTRootView *)rootView
{
  // Override point for customization after application launch.
}
#pragma clang diagnostic pop

- (RCTColorSpace)defaultColorSpace
{
  return RCTColorSpaceSRGB;
}

- (NSURL *_Nullable)bundleURL
{
  [NSException raise:@"RCTReactNativeFactoryDelegate::bundleURL not implemented"
              format:@"Subclasses must implement a valid getBundleURL method"];
  return nullptr;
}

- (NSDictionary<NSString *, Class<RCTComponentViewProtocol>> *)thirdPartyFabricComponents
{
  return (self.dependencyProvider != nullptr) ? self.dependencyProvider.thirdPartyFabricComponents : @{};
}

- (void)hostDidStart:(RCTHost *)host
{
}

- (NSArray<NSString *> *)unstableModulesRequiringMainQueueSetup
{
  return (self.dependencyProvider != nullptr)
      ? RCTAppSetupUnstableModulesRequiringMainQueueSetup(self.dependencyProvider)
      : @[];
}

- (nullable id<RCTModuleProvider>)getModuleProvider:(const char *)name
{
  NSString *providerName = [NSString stringWithCString:name encoding:NSUTF8StringEncoding];
  return (self.dependencyProvider != nullptr) ? self.dependencyProvider.moduleProviders[providerName] : nullptr;
}

- (std::shared_ptr<facebook::react::TurboModule>)getTurboModule:(const std::string &)name
                                                      jsInvoker:(std::shared_ptr<facebook::react::CallInvoker>)jsInvoker
{
  // The dedicated provider supplies the platform-driven C++ Animated module only when the shared
  // animated backend is off; with it on, DefaultTurboModules serves AnimatedModule instead.
  if (!facebook::react::ReactNativeFeatureFlags::useSharedAnimatedBackend()) {
    dispatch_once(&_animatedModuleProviderToken, ^{
      _animatedModuleProvider = [RCTAnimatedModuleProvider new];
    });
    if (auto animatedModule = [_animatedModuleProvider getTurboModule:name jsInvoker:jsInvoker]) {
      return animatedModule;
    }
  }
  return facebook::react::DefaultTurboModules::getTurboModule(name, jsInvoker);
}

#pragma mark - RCTArchConfiguratorProtocol

- (Class)getModuleClassFromName:(const char *)name
{
  return nullptr;
}

- (id<RCTTurboModule>)getModuleInstanceFromClass:(Class)moduleClass
{
  return nullptr;
}

@end
