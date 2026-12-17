/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTReactNativeFactory.h"
#import <React/RCTBundleManager.h>
#import <React/RCTColorSpaceUtils.h>
#import <React/RCTDevMenu.h>
#import <React/RCTLog.h>
#import <React/RCTRootView.h>
#import <React/RCTSurfacePresenterBridgeAdapter.h>
#import <React/RCTUtils.h>
#import <ReactCommon/RCTHost.h>
#import <folly/json.h>
#import <objc/runtime.h>
#import <react/featureflags/ReactNativeFeatureFlags.h>
#import <react/featureflags/ReactNativeFeatureFlagsDynamicProvider.h>
#import <react/featureflags/ReactNativeFeatureFlagsOverridesOSSCanary.h>
#import <react/featureflags/ReactNativeFeatureFlagsOverridesOSSExperimental.h>
#import <react/featureflags/ReactNativeFeatureFlagsOverridesOSSStable.h>
#import <react/renderer/graphics/ColorComponents.h>
#import <react/utils/FollyConvert.h>
#import "RCTAppSetupUtils.h"
#import "RCTReactNativeFactory+Internal.h"

#if RN_DISABLE_OSS_PLUGIN_HEADER
#import <RCTTurboModulePlugin/RCTTurboModulePlugin.h>
#else
#import <React/CoreModulesPlugins.h>
#endif
#import <React/RCTComponentViewFactory.h>
#import <React/RCTComponentViewProtocol.h>
#import <react/nativemodule/defaults/DefaultTurboModules.h>

#import "RCTDependencyProvider.h"

using namespace facebook::react;

@interface RCTReactNativeFactory () <
    RCTComponentViewFactoryComponentProvider,
    RCTHostDelegate,
    RCTJSRuntimeConfiguratorProtocol,
    RCTTurboModuleManagerDelegate>

@end

static NSDictionary *RCTConvertConnectionOptionsToLaunchOptions(UISceneConnectionOptions *connectionOptions)
{
  NSMutableDictionary *launchOptions = [NSMutableDictionary dictionary];

  if (connectionOptions.URLContexts.count > 0) {
    UIOpenURLContext *urlContext = connectionOptions.URLContexts.allObjects.firstObject;

    if (urlContext.URL != nil) {
      launchOptions[UIApplicationLaunchOptionsURLKey] = urlContext.URL;
    }
  }

  if (connectionOptions.userActivities.count > 0) {
    NSUserActivity *activity = connectionOptions.userActivities.allObjects.firstObject;

    if (activity != nil) {
      NSMutableDictionary *userActivityDict = [NSMutableDictionary dictionary];
      userActivityDict[UIApplicationLaunchOptionsUserActivityTypeKey] = activity.activityType;
      userActivityDict[@"UIApplicationLaunchOptionsUserActivityKey"] = activity;

      launchOptions[UIApplicationLaunchOptionsUserActivityDictionaryKey] = userActivityDict;
    }
  }

  return launchOptions;
}

static std::unique_ptr<ReactNativeFeatureFlagsProvider> RCTFeatureFlagsProviderForReleaseLevel(
    RCTReleaseLevel releaseLevel)
{
  switch (releaseLevel) {
    case Canary:
      return std::make_unique<ReactNativeFeatureFlagsOverridesOSSCanary>();
    case Experimental:
      return std::make_unique<ReactNativeFeatureFlagsOverridesOSSExperimental>();
    case Stable:
    default:
      return std::make_unique<ReactNativeFeatureFlagsOverridesOSSStable>();
  }
}

static NSString *RCTAppliedFeatureFlagOverridesDescription(
    const folly::dynamic &overrides,
    const std::vector<std::string> &unknownFlagNames)
{
  NSMutableArray<NSString *> *descriptions = [NSMutableArray new];
  for (const auto &[flagName, value] : overrides.items()) {
    bool isUnknown = std::ranges::find(unknownFlagNames, flagName.asString()) != unknownFlagNames.end();
    if (!isUnknown && !value.isNull()) {
      [descriptions
          addObject:[NSString stringWithFormat:@"%s=%s", flagName.asString().c_str(), folly::toJson(value).c_str()]];
    }
  }
  return [[descriptions sortedArrayUsingSelector:@selector(compare:)] componentsJoinedByString:@", "];
}

@implementation RCTReactNativeFactory

@synthesize bundleConfiguration = _bundleConfiguration;

- (instancetype)initWithDelegate:(id<RCTReactNativeFactoryDelegate>)delegate
{
  return [self initWithDelegate:delegate releaseLevel:Stable];
}

- (instancetype)initWithDelegate:(id<RCTReactNativeFactoryDelegate>)delegate releaseLevel:(RCTReleaseLevel)releaseLevel
{
  return [self initWithDelegate:delegate releaseLevel:releaseLevel featureFlagOverrides:nil];
}

- (instancetype)initWithDelegate:(id<RCTReactNativeFactoryDelegate>)delegate
                    releaseLevel:(RCTReleaseLevel)releaseLevel
            featureFlagOverrides:(NSDictionary<NSString *, id> *_Nullable)featureFlagOverrides
{
  if (self = [super init]) {
    self.delegate = delegate;
    [self _setUpFeatureFlags:releaseLevel overrides:featureFlagOverrides];

    [RCTColorSpaceUtils applyDefaultColorSpace:[self defaultColorSpace]];

    self.rootViewFactory = [self createRCTRootViewFactory];

    [RCTComponentViewFactory currentComponentViewFactory].thirdPartyFabricComponentsProvider = self;
  }

  return self;
}

- (void)startReactNativeWithModuleName:(NSString *)moduleName inWindow:(UIWindow *_Nullable)window
{
  [self startReactNativeWithModuleName:moduleName inWindow:window initialProperties:nil launchOptions:nil];
}

- (void)startReactNativeWithModuleName:(NSString *)moduleName
                              inWindow:(UIWindow *_Nullable)window
                         launchOptions:(NSDictionary *_Nullable)launchOptions
{
  [self startReactNativeWithModuleName:moduleName inWindow:window initialProperties:nil launchOptions:launchOptions];
}

- (void)startReactNativeWithModuleName:(NSString *)moduleName
                              inWindow:(UIWindow *_Nullable)window
                     initialProperties:(NSDictionary *_Nullable)initialProperties
                         launchOptions:(NSDictionary *_Nullable)launchOptions
{
  UIView *rootView = [self.rootViewFactory viewWithModuleName:moduleName
                                            initialProperties:initialProperties
                                                launchOptions:launchOptions
                                          bundleConfiguration:self.bundleConfiguration
                                         devMenuConfiguration:self.devMenuConfiguration];
  UIViewController *rootViewController = [_delegate createRootViewController];
  [_delegate setRootView:rootView toRootViewController:rootViewController];
  window.rootViewController = rootViewController;
  [window makeKeyAndVisible];
}

#pragma mark - UIScene.ConnectionOptions

- (void)startReactNativeWithModuleName:(NSString *)moduleName
                              inWindow:(UIWindow *_Nullable)window
                     connectionOptions:(UISceneConnectionOptions *_Nullable)connectionOptions
{
  [self startReactNativeWithModuleName:moduleName
                              inWindow:window
                     initialProperties:nil
                         launchOptions:RCTConvertConnectionOptionsToLaunchOptions(connectionOptions)];
}

- (void)startReactNativeWithModuleName:(NSString *)moduleName
                              inWindow:(UIWindow *_Nullable)window
                     initialProperties:(NSDictionary *_Nullable)initialProperties
                     connectionOptions:(UISceneConnectionOptions *_Nullable)connectionOptions
{
  [self startReactNativeWithModuleName:moduleName
                              inWindow:window
                     initialProperties:initialProperties
                         launchOptions:RCTConvertConnectionOptionsToLaunchOptions(connectionOptions)];
}

#pragma mark - RCTUIConfiguratorProtocol

- (RCTColorSpace)defaultColorSpace
{
  if ([_delegate respondsToSelector:@selector(defaultColorSpace)]) {
    return [_delegate defaultColorSpace];
  }

  return RCTColorSpaceSRGB;
}

- (NSURL *_Nullable)bundleURL
{
  if (![_delegate respondsToSelector:@selector(bundleURL)]) {
    [NSException raise:@"RCTReactNativeFactoryDelegate::bundleURL not implemented"
                format:@"Delegate must implement a valid getBundleURL method"];
  }

  return _delegate.bundleURL;
}

- (RCTBundleConfiguration *)bundleConfiguration
{
  if (_bundleConfiguration == nullptr) {
    _bundleConfiguration = [RCTBundleConfiguration defaultConfiguration];
  }
  return _bundleConfiguration;
}

#pragma mark - RCTJSRuntimeConfiguratorProtocol

- (JSRuntimeFactoryRef)createJSRuntimeFactory
{
  return [_delegate createJSRuntimeFactory];
}

#pragma mark - RCTTurboModuleManagerDelegate

- (Class)getModuleClassFromName:(const char *)name
{
#if RN_DISABLE_OSS_PLUGIN_HEADER
  return RCTTurboModulePluginClassProvider(name);
#else
  if ([_delegate respondsToSelector:@selector(getModuleClassFromName:)]) {
    Class moduleClass = [_delegate getModuleClassFromName:name];
    if (moduleClass != nil) {
      return moduleClass;
    }
  }
  return RCTCoreModulesClassProvider(name);
#endif
}

- (nullable id<RCTModuleProvider>)getModuleProvider:(const char *)name
{
  if ([_delegate respondsToSelector:@selector(getModuleProvider:)]) {
    return [_delegate getModuleProvider:name];
  }
  return nil;
}

- (std::shared_ptr<facebook::react::TurboModule>)getTurboModule:(const std::string &)name
                                                      jsInvoker:(std::shared_ptr<facebook::react::CallInvoker>)jsInvoker
{
  if ([_delegate respondsToSelector:@selector(getTurboModule:jsInvoker:)]) {
    return [_delegate getTurboModule:name jsInvoker:jsInvoker];
  }

  return facebook::react::DefaultTurboModules::getTurboModule(name, jsInvoker);
}

- (id<RCTTurboModule>)getModuleInstanceFromClass:(Class)moduleClass
{
#if USE_OSS_CODEGEN
  if (self.delegate.dependencyProvider == nil) {
    [NSException raise:@"ReactNativeFactoryDelegate dependencyProvider is nil"
                format:@"Delegate must provide a valid dependencyProvider"];
  }
#endif
  if ([_delegate respondsToSelector:@selector(getModuleInstanceFromClass:)]) {
    id<RCTTurboModule> moduleInstance = [_delegate getModuleInstanceFromClass:moduleClass];
    if (moduleInstance != nil) {
      return moduleInstance;
    }
  }
  return RCTAppSetupDefaultModuleFromClass(moduleClass, self.delegate.dependencyProvider);
}

- (NSArray<id<RCTBridgeModule>> *)extraModulesForBridge:(RCTBridge *)bridge
{
  if ([_delegate respondsToSelector:@selector(extraModulesForBridge:)]) {
    return [_delegate extraModulesForBridge:bridge];
  }

  return @[];
}

#pragma mark - RCTComponentViewFactoryComponentProvider

- (NSDictionary<NSString *, Class<RCTComponentViewProtocol>> *)thirdPartyFabricComponents
{
  if ([_delegate respondsToSelector:@selector(thirdPartyFabricComponents)]) {
    return _delegate.thirdPartyFabricComponents;
  }

  return self.delegate.dependencyProvider ? self.delegate.dependencyProvider.thirdPartyFabricComponents : @{};
}

#pragma mark - RCTHostDelegate

- (void)hostDidStart:(RCTHost *)host
{
  if ([_delegate respondsToSelector:@selector(hostDidStart:)]) {
    [_delegate hostDidStart:host];
  }
}

- (void)host:(RCTHost *)host didInitializeRuntime:(facebook::jsi::Runtime &)runtime
{
  if ([_delegate respondsToSelector:@selector(host:didInitializeRuntime:)]) {
    [_delegate host:host didInitializeRuntime:runtime];
  }
}

- (NSArray<NSString *> *)unstableModulesRequiringMainQueueSetup
{
#if RN_DISABLE_OSS_PLUGIN_HEADER
  return RCTTurboModulePluginUnstableModulesRequiringMainQueueSetup();
#else
  return self.delegate.dependencyProvider
      ? RCTAppSetupUnstableModulesRequiringMainQueueSetup(self.delegate.dependencyProvider)
      : @[];
#endif
}

- (RCTRootViewFactory *)createRCTRootViewFactory
{
  __weak __typeof(self) weakSelf = self;
  RCTBundleURLBlock bundleUrlBlock = ^{
    auto *strongSelf = weakSelf;
    return strongSelf.bundleURL;
  };

  RCTRootViewFactoryConfiguration *configuration =
      [[RCTRootViewFactoryConfiguration alloc] initWithBundleURLBlock:bundleUrlBlock];

  configuration.customizeRootView = ^(UIView *_Nonnull rootView) {
    [weakSelf.delegate customizeRootView:(RCTRootView *)rootView];
  };

  configuration.jsRuntimeConfiguratorDelegate = self;

  return [[RCTRootViewFactory alloc] initWithTurboModuleDelegate:self hostDelegate:self configuration:configuration];
}

#pragma mark - Feature Flags

- (void)_setUpFeatureFlags:(RCTReleaseLevel)releaseLevel overrides:(NSDictionary<NSString *, id> *_Nullable)overrides
{
  static BOOL initialized = NO;
  static RCTReleaseLevel chosenReleaseLevel;
  NSLog(@"_setUpFeatureFlags called with release level %li", releaseLevel);
  if (!initialized) {
    chosenReleaseLevel = releaseLevel;
    initialized = YES;
  } else if (chosenReleaseLevel != releaseLevel) {
    [NSException
         raise:@"RCTReactNativeFactory::_setUpFeatureFlags releaseLevel mismatch between React Native instances"
        format:@"The releaseLevel (%li) of the new instance does not match the previous instance's releaseLevel (%li)",
               releaseLevel,
               chosenReleaseLevel];
  }

  static dispatch_once_t setupFeatureFlagsToken;
  dispatch_once(&setupFeatureFlagsToken, ^{
    std::unique_ptr<ReactNativeFeatureFlagsProvider> provider = RCTFeatureFlagsProviderForReleaseLevel(releaseLevel);
    if (overrides.count > 0) {
      auto overrideValues = convertIdToFollyDynamic(overrides);
      auto overridesProvider =
          std::make_unique<ReactNativeFeatureFlagsDynamicProvider>(overrideValues, std::move(provider));
      auto unknownFlagNames = overridesProvider->getUnknownFlagNames();
      for (const auto &flagName : unknownFlagNames) {
        RCTLogWarn(@"Ignoring unknown ReactNativeFeatureFlags override: %s", flagName.c_str());
      }
      for (const auto &flagName : overridesProvider->getMistypedFlagNames()) {
        [NSException raise:NSInvalidArgumentException
                    format:@"ReactNativeFeatureFlags override has the wrong type: %s", flagName.c_str()];
      }
      NSString *appliedOverrides = RCTAppliedFeatureFlagOverridesDescription(overrideValues, unknownFlagNames);
      if (appliedOverrides.length > 0) {
        RCTLogInfo(@"Applying ReactNativeFeatureFlags overrides: %@", appliedOverrides);
      }
      provider = std::move(overridesProvider);
    }
    ReactNativeFeatureFlags::override(std::move(provider));
  });
}

@end
