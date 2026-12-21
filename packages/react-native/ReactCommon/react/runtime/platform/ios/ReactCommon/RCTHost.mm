/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTHost.h"
#import "RCTHost+Internal.h"

#import <React/RCTAssert.h>
#import <React/RCTBridgeModule.h>
#import <React/RCTConvert.h>
#import <React/RCTDevMenu.h>
#import <React/RCTFabricSurface.h>
#import <React/RCTFrameTimingsObserver.h>
#import <React/RCTInspectorDevServerHelper.h>
#import <React/RCTInspectorNetworkHelper.h>
#import <React/RCTInspectorUtils.h>
#import <React/RCTJSThread.h>
#import <React/RCTLog.h>
#import <React/RCTMockDef.h>
#import <React/RCTPausedInDebuggerOverlayController.h>
#import <React/RCTPerformanceLogger.h>
#import <React/RCTReloadCommand.h>
#import <React/RCTUtils.h>
#import <ReactCommon/RuntimeExecutorSyncUIThreadUtils.h>
#import <jsinspector-modern/InspectorFlags.h>
#import <jsinspector-modern/InspectorInterfaces.h>
#import <jsinspector-modern/ReactCdp.h>
#import <atomic>
#import <chrono>
#import <future>
#import <memory>
#import <mutex>
#import <optional>

RCT_MOCK_DEF(RCTHost, _RCTLogNativeInternal);
#define _RCTLogNativeInternal RCT_MOCK_USE(RCTHost, _RCTLogNativeInternal)

using namespace facebook::react;

/**
 * Runs work on the main thread and waits for it for at most the timeout, as `executeOnMainThreadSyncWithTimeout` does.
 * Builds whose `RuntimeExecutorSyncUIThreadUtils` has no main thread coordinator, as on tvOS, dispatch the work to the
 * main queue instead, with the same bound, so there the main thread doesn't run it while it waits for a runtime.
 */
static bool RCTExecuteOnMainThreadWithTimeout(std::function<void()> work, std::chrono::milliseconds timeout)
{
#if TARGET_OS_TV
  if (RCTIsMainQueue()) {
    work();
    return true;
  }
  enum class State { Pending, Started, Abandoned };
  auto state = std::make_shared<std::atomic<State>>(State::Pending);
  auto done = std::make_shared<std::promise<void>>();
  std::future<void> isDone = done->get_future();
  dispatch_async(dispatch_get_main_queue(), ^{
    auto expected = State::Pending;
    if (!state->compare_exchange_strong(expected, State::Started)) {
      return;
    }
    work();
    done->set_value();
  });
  if (isDone.wait_for(timeout) == std::future_status::ready) {
    return true;
  }
  auto expected = State::Pending;
  if (state->compare_exchange_strong(expected, State::Abandoned)) {
    return false;
  }
  // The main thread started the work, so it finishes it.
  isDone.wait();
  return true;
#else
  return executeOnMainThreadSyncWithTimeout(std::move(work), timeout);
#endif
}

@interface RCTHost () <RCTReloadListener, RCTInstanceDelegate>
@property (nonatomic, readonly) jsinspector_modern::HostTarget *inspectorTarget;
@end

#if TARGET_OS_IPHONE && defined(REACT_NATIVE_DEBUGGER_ENABLED)
class RCTHostTracingDelegate : public jsinspector_modern::HostTargetTracingDelegate {
 public:
  explicit RCTHostTracingDelegate(RCTHost *host) : host_(host) {}

  void onTracingStarted(jsinspector_modern::tracing::Mode /*tracingMode*/, bool screenshotsCategoryEnabled) override
  {
    RCTHost *host = host_;
    if (host == nil || host.inspectorTarget == nullptr) {
      return;
    }
    __weak RCTHost *weakHost = host;

    observer_ = [[RCTFrameTimingsObserver alloc]
        initWithScreenshotsEnabled:screenshotsCategoryEnabled
                          callback:^(jsinspector_modern::tracing::FrameTimingSequence sequence) {
                            RCTHost *strongHost = weakHost;
                            if (strongHost != nil && strongHost.inspectorTarget != nullptr) {
                              strongHost.inspectorTarget->recordFrameTimings(std::move(sequence));
                            }
                          }];
    [observer_ start];
  }

  void onTracingStopped() override
  {
    [observer_ stop];
    observer_ = nil;
  }

 private:
  __weak RCTHost *host_;
  RCTFrameTimingsObserver *observer_{nil};
};
#endif

class RCTHostHostTargetDelegate : public facebook::react::jsinspector_modern::HostTargetDelegate {
  // How long the inspector waits for the main thread to start work it needs there. The main thread can be blocked by
  // JS paused in the debugger, which only the inspector can resume.
  static constexpr std::chrono::milliseconds kMainThreadTimeout{2000};

 public:
  RCTHostHostTargetDelegate(RCTHost *host)
      : host_(host)
#if TARGET_OS_IPHONE && defined(REACT_NATIVE_DEBUGGER_ENABLED)
        ,
        tracingDelegate_(host)
#endif
  {
    // With the host rather than at the first pause, when the main thread may already be blocked: creating it gets the
    // app's windows ready to show its banner then.
    pauseOverlayController_ = [RCTPausedInDebuggerOverlayController new];
  }

  jsinspector_modern::HostTargetMetadata getMetadata() override
  {
    auto metadata = [RCTInspectorUtils getHostMetadata];
#if TARGET_OS_IPHONE
    NSString *osName = [[UIDevice currentDevice] systemName];
#else
    NSString *osName = @"macOS";
#endif

    return {
        .appDisplayName = [metadata.appDisplayName UTF8String],
        .appIdentifier = [metadata.appIdentifier UTF8String],
        .deviceName = [metadata.deviceName UTF8String],
        .integrationName = [[NSString stringWithFormat:@"%@ Bridgeless (RCTHost)", osName] UTF8String],
        .platform = [metadata.platform UTF8String],
        .reactNativeVersion = [metadata.reactNativeVersion UTF8String],
    };
  }

  void onReload(const PageReloadRequest &request) override
  {
    __weak RCTHost *hostWeak = host_;
    RCTExecuteOnMainQueue(^{
      [static_cast<id<RCTReloadListener>>(hostWeak) didReceiveReloadCommand];
    });
  }

  void onSetPausedInDebuggerMessage(const OverlaySetPausedInDebuggerMessageRequest &request) override
  {
    RCTPausedInDebuggerOverlayController *pauseOverlayController = pauseOverlayController_;
    if (!request.message.has_value()) {
      RCTExecuteOnMainQueue(^{
        [pauseOverlayController hide];
      });
      return;
    }

    __weak RCTHost *hostWeak = host_;
    NSString *message = @(request.message->c_str());
    void (^onResume)(void) = ^{
      RCTHost *hostStrong = hostWeak;
      if (hostStrong == nil || hostStrong.inspectorTarget == nullptr) {
        return;
      }
      hostStrong.inspectorTarget->sendCommand(jsinspector_modern::HostCommand::DebuggerResume);
    };

    auto didShow = std::make_shared<std::atomic<bool>>(false);
    RCTExecuteOnMainQueue(^{
      if (!didShow->exchange(true)) {
        [pauseOverlayController showWithMessage:message onResume:onResume];
      }
    });
    // With the inspector on the main queue, this isn't called while the main thread is blocked.
    if (RCTGetInspectorOrMainQueue() == dispatch_get_main_queue()) {
      return;
    }
    // The main queue is blocked while JS is paused on the main thread, or while the main thread waits for the
    // paused JS thread. Debugger interrupts still run on the paused thread.
    request.scheduleDebuggerInterrupt(^{
      // Runs inline when JS is paused on the main thread, and inside the main thread's wait when it waits for this
      // runtime. Bounded, so a main thread blocked by anything else doesn't keep the paused runtime from handling the
      // debugger's resume; the main queue then shows the banner once it's free.
      RCTExecuteOnMainThreadWithTimeout(
          [didShow, pauseOverlayController, message]() {
            if (didShow->exchange(true)) {
              return;
            }
            // No resume on tap: the main thread is blocked, so it can't receive taps.
            [pauseOverlayController showWithMessage:message onResume:nil];
          },
          kMainThreadTimeout);
    });
  }

  void loadNetworkResource(const RCTInspectorLoadNetworkResourceRequest &params, RCTInspectorNetworkExecutor executor)
      override
  {
    if (networkHelper_ == nil) {
      networkHelper_ = [[RCTInspectorNetworkHelper alloc] init];
    }
    [networkHelper_ loadNetworkResourceWithParams:params executor:executor];
  }

#if TARGET_OS_IPHONE
  bool onSetEmulatedMedia(const SetEmulatedMediaRequest &request) override
  {
    bool result = false;
    // Waits because the CDP response needs the result and UIKit is main-queue only. Fails if the main thread is
    // blocked, e.g. by JS paused on it.
    RCTExecuteOnMainThreadWithTimeout([&]() { result = setEmulatedMediaOnMainQueue(request); }, kMainThreadTimeout);
    return result;
  }

  bool setEmulatedMediaOnMainQueue(const SetEmulatedMediaRequest &request)
  {
    RCTAssertMainQueue();
    UIWindow *keyWindow = nil;
    for (UIScene *scene in RCTSharedApplication().connectedScenes) {
      if (scene.activationState == UISceneActivationStateForegroundActive &&
          [scene isKindOfClass:[UIWindowScene class]]) {
        auto *windowScene = (UIWindowScene *)scene;
        for (UIWindow *win in windowScene.windows) {
          if (win.isKeyWindow) {
            keyWindow = win;
            break;
          }
        }
      }
      if (keyWindow != nil) {
        break;
      }
    }

    if (keyWindow == nil) {
      return false;
    }

    UIUserInterfaceStyle style = UIUserInterfaceStyleUnspecified;
    if (request.colorScheme == "dark") {
      style = UIUserInterfaceStyleDark;
    } else if (request.colorScheme == "light") {
      style = UIUserInterfaceStyleLight;
    }

    keyWindow.overrideUserInterfaceStyle = style;
    return true;
  }
#endif

#if TARGET_OS_IPHONE && defined(REACT_NATIVE_DEBUGGER_ENABLED)
  std::optional<std::string> captureScreenshot(const PageCaptureScreenshotRequest &request) override
  {
    std::optional<std::string> result;
    // Waits, and fails if the main thread is blocked, as in onSetEmulatedMedia.
    RCTExecuteOnMainThreadWithTimeout([&]() { result = captureScreenshotOnMainQueue(request); }, kMainThreadTimeout);
    return result;
  }

  std::optional<std::string> captureScreenshotOnMainQueue(const PageCaptureScreenshotRequest &request)
  {
    RCTAssertMainQueue();
    UIWindow *keyWindow = nil;
    for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
      if (scene.activationState == UISceneActivationStateForegroundActive &&
          [scene isKindOfClass:[UIWindowScene class]]) {
        auto *windowScene = (UIWindowScene *)scene;
        for (UIWindow *win in windowScene.windows) {
          if (win.isKeyWindow) {
            keyWindow = win;
            break;
          }
        }
      }
      if (keyWindow != nil) {
        break;
      }
    }

    if (keyWindow == nil) {
      return std::nullopt;
    }

    UIView *rootView = keyWindow.rootViewController.view != nil ? keyWindow.rootViewController.view : keyWindow;
    CGSize viewSize = rootView.bounds.size;

    UIGraphicsImageRendererFormat *format = [UIGraphicsImageRendererFormat defaultFormat];
    format.scale = 1.0;
    UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc] initWithSize:viewSize format:format];

    UIImage *image = [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) {
      [rootView drawViewHierarchyInRect:CGRectMake(0, 0, viewSize.width, viewSize.height) afterScreenUpdates:NO];
    }];

    if (image == nil) {
      return std::nullopt;
    }

    NSData *encodedData = nil;
    std::string formatStr = request.format.value_or("png");

    if (formatStr == "jpeg") {
      CGFloat quality = request.quality.has_value() ? (*request.quality / 100.0) : 0.8;
      encodedData = UIImageJPEGRepresentation(image, quality);
    } else {
      // Default to PNG for "png" and "webp" (WebP encoding not available via UIKit)
      encodedData = UIImagePNGRepresentation(image);
    }

    if (encodedData == nil) {
      return std::nullopt;
    }

    NSString *base64String = [encodedData base64EncodedStringWithOptions:0];
    return std::string([base64String UTF8String]);
  }
#endif

#if TARGET_OS_IPHONE && defined(REACT_NATIVE_DEBUGGER_ENABLED)
  jsinspector_modern::HostTargetTracingDelegate *getTracingDelegate() override
  {
    auto &inspectorFlags = jsinspector_modern::InspectorFlags::getInstance();
    if (!inspectorFlags.getFrameRecordingEnabled()) {
      return nullptr;
    }

    return &tracingDelegate_;
  }
#endif

 private:
  __weak RCTHost *host_;
  RCTPausedInDebuggerOverlayController *pauseOverlayController_;
  RCTInspectorNetworkHelper *networkHelper_;
#if TARGET_OS_IPHONE && defined(REACT_NATIVE_DEBUGGER_ENABLED)
  RCTHostTracingDelegate tracingDelegate_;
#endif
};

@implementation RCTHost {
  RCTInstance *_instance;

  __weak id<RCTHostDelegate> _hostDelegate;
  __weak id<RCTTurboModuleManagerDelegate> _turboModuleManagerDelegate;
  __weak id<RCTContextContainerHandling> _contextContainerHandler;

  NSURL *_oldDelegateBundleURL;
  NSURL *_bundleURL;
  RCTBundleManager *_bundleManager;
  RCTHostBundleURLProvider _bundleURLProvider;
  RCTHostAsyncBundleURLProvider _asyncBundleURLProvider;
  std::mutex _bundleURLMutex;
  // Non-nil while an async bundle URL resolution is in flight.
  NSMutableArray<RCTHostBundleURLCompletion> *_pendingBundleURLCompletions;
  RCTHostJSEngineProvider _jsEngineProvider;

  NSDictionary *_launchOptions;

  std::vector<__weak RCTFabricSurface *> _attachedSurfaces;

  RCTModuleRegistry *_moduleRegistry;
  RCTDevMenuConfiguration *_devMenuConfiguration;

  std::unique_ptr<RCTHostHostTargetDelegate> _inspectorHostDelegate;
  std::shared_ptr<jsinspector_modern::HostTarget> _inspectorTarget;
  std::optional<int> _inspectorPageId;
}

+ (void)initialize
{
  _RCTInitializeJSThreadConstantInternal();
}

- (instancetype)initWithBundleURL:(NSURL *)bundleURL
                     hostDelegate:(id<RCTHostDelegate>)hostDelegate
       turboModuleManagerDelegate:(id<RCTTurboModuleManagerDelegate>)turboModuleManagerDelegate
                 jsEngineProvider:(RCTHostJSEngineProvider)jsEngineProvider
                    launchOptions:(nullable NSDictionary *)launchOptions
{
  return [self
       initWithBundleURLProvider:^{
         return bundleURL;
       }
                    hostDelegate:hostDelegate
      turboModuleManagerDelegate:turboModuleManagerDelegate
                jsEngineProvider:jsEngineProvider
                   launchOptions:launchOptions];
}

- (instancetype)initWithBundleURLProvider:(RCTHostBundleURLProvider)provider
                             hostDelegate:(id<RCTHostDelegate>)hostDelegate
               turboModuleManagerDelegate:(id<RCTTurboModuleManagerDelegate>)turboModuleManagerDelegate
                         jsEngineProvider:(RCTHostJSEngineProvider)jsEngineProvider
                            launchOptions:(nullable NSDictionary *)launchOptions
{
  return [self initWithBundleURLProvider:provider
                            hostDelegate:hostDelegate
              turboModuleManagerDelegate:turboModuleManagerDelegate
                        jsEngineProvider:jsEngineProvider
                           launchOptions:launchOptions
                     bundleConfiguration:[RCTBundleConfiguration defaultConfiguration]
                    devMenuConfiguration:[RCTDevMenuConfiguration defaultConfiguration]];
}

- (instancetype)initWithBundleURLProvider:(RCTHostBundleURLProvider)provider
                             hostDelegate:(id<RCTHostDelegate>)hostDelegate
               turboModuleManagerDelegate:(id<RCTTurboModuleManagerDelegate>)turboModuleManagerDelegate
                         jsEngineProvider:(RCTHostJSEngineProvider)jsEngineProvider
                            launchOptions:(nullable NSDictionary *)launchOptions
                      bundleConfiguration:(RCTBundleConfiguration *)bundleConfiguration
                     devMenuConfiguration:(RCTDevMenuConfiguration *)devMenuConfiguration
{
  if (self = [super init]) {
    [self setBundleURLProvider:provider];
    [self _setUpWithHostDelegate:hostDelegate
        turboModuleManagerDelegate:turboModuleManagerDelegate
                  jsEngineProvider:jsEngineProvider
                     launchOptions:launchOptions
               bundleConfiguration:bundleConfiguration
              devMenuConfiguration:devMenuConfiguration];
  }
  return self;
}

- (instancetype)initWithAsyncBundleURLProvider:(RCTHostAsyncBundleURLProvider)provider
                                  hostDelegate:(id<RCTHostDelegate>)hostDelegate
                    turboModuleManagerDelegate:(id<RCTTurboModuleManagerDelegate>)turboModuleManagerDelegate
                              jsEngineProvider:(RCTHostJSEngineProvider)jsEngineProvider
                                 launchOptions:(nullable NSDictionary *)launchOptions
                           bundleConfiguration:(RCTBundleConfiguration *)bundleConfiguration
                          devMenuConfiguration:(RCTDevMenuConfiguration *)devMenuConfiguration
{
  if (self = [super init]) {
    _asyncBundleURLProvider = [provider copy];
    [self _setUpWithHostDelegate:hostDelegate
        turboModuleManagerDelegate:turboModuleManagerDelegate
                  jsEngineProvider:jsEngineProvider
                     launchOptions:launchOptions
               bundleConfiguration:bundleConfiguration
              devMenuConfiguration:devMenuConfiguration];
  }
  return self;
}

/**
 Host initialization should not be resource intensive. A host may be created before any intention of using React Native
 has been expressed.
 */
- (void)_setUpWithHostDelegate:(id<RCTHostDelegate>)hostDelegate
    turboModuleManagerDelegate:(id<RCTTurboModuleManagerDelegate>)turboModuleManagerDelegate
              jsEngineProvider:(RCTHostJSEngineProvider)jsEngineProvider
                 launchOptions:(nullable NSDictionary *)launchOptions
           bundleConfiguration:(RCTBundleConfiguration *)bundleConfiguration
          devMenuConfiguration:(RCTDevMenuConfiguration *)devMenuConfiguration
{
  _hostDelegate = hostDelegate;
  _turboModuleManagerDelegate = turboModuleManagerDelegate;
  _bundleManager = [[RCTBundleManager alloc] initWithBundleConfig:bundleConfiguration];
  _moduleRegistry = [RCTModuleRegistry new];
  _jsEngineProvider = [jsEngineProvider copy];
  _launchOptions = [launchOptions copy];

  __weak RCTHost *weakSelf = self;
  auto bundleURLGetter = ^NSURL *() {
    RCTHost *strongSelf = weakSelf;
    if (!strongSelf) {
      return nil;
    }

    std::lock_guard<std::mutex> lock(strongSelf->_bundleURLMutex);
    return strongSelf->_bundleURL;
  };

  auto bundleURLSetter = ^(NSURL *bundleURL_) {
    [weakSelf _overrideBundleURL:bundleURL_];
  };

  auto defaultBundleURLGetter = ^NSURL *() {
    RCTHost *strongSelf = weakSelf;
    if (!strongSelf || !strongSelf->_bundleURLProvider) {
      return nil;
    }

    return strongSelf->_bundleURLProvider();
  };

  [_bundleManager setBridgelessBundleURLGetter:bundleURLGetter
                                     andSetter:bundleURLSetter
                              andDefaultGetter:defaultBundleURLGetter];

  RCTExecuteOnMainQueue(^{
    // Listen to reload commands
    RCTRegisterReloadCommandListener(self);
  });

  _inspectorHostDelegate = std::make_unique<RCTHostHostTargetDelegate>(self);
  _devMenuConfiguration = devMenuConfiguration;
}

#pragma mark - Public

- (void)start
{
  [self _resolveBundleURL];
  auto &inspectorFlags = jsinspector_modern::InspectorFlags::getInstance();
  if (inspectorFlags.getFuseboxEnabled() && !_inspectorPageId.has_value()) {
    _inspectorTarget =
        facebook::react::jsinspector_modern::HostTarget::create(*_inspectorHostDelegate, [](auto callback) {
          RCTExecuteOnInspectorOrMainQueue(^{
            callback();
          });
        });
    __weak RCTHost *weakSelf = self;
    _inspectorPageId = facebook::react::jsinspector_modern::getInspectorInstance().addPage(
        "React Native Bridgeless",
        /* vm */ "",
        [weakSelf](std::unique_ptr<facebook::react::jsinspector_modern::IRemoteConnection> remote)
            -> std::unique_ptr<facebook::react::jsinspector_modern::ILocalConnection> {
          RCTHost *strongSelf = weakSelf;
          if (!strongSelf) {
            // This can happen if we're about to be dealloc'd. Reject the connection.
            return nullptr;
          }
          return strongSelf->_inspectorTarget->connect(std::move(remote));
        },
        {.nativePageReloads = true});
  }
  if (_instance) {
    RCTLogWarn(
        @"RCTHost should not be creating a new instance if one already exists. This implies there is a bug with how/when this method is being called.");
    [_instance invalidate];
  }
  _instance = [[RCTInstance alloc] initWithDelegate:self
                                   jsRuntimeFactory:[self _provideJSEngine]
                                      bundleManager:_bundleManager
                         turboModuleManagerDelegate:_turboModuleManagerDelegate
                                     moduleRegistry:_moduleRegistry
                              parentInspectorTarget:_inspectorTarget.get()
                                      launchOptions:_launchOptions
                               devMenuConfiguration:_devMenuConfiguration];
  [_hostDelegate hostDidStart:self];
}

- (RCTFabricSurface *)createSurfaceWithModuleName:(NSString *)moduleName
                                             mode:(DisplayMode)displayMode
                                initialProperties:(NSDictionary *)properties
{
  RCTFabricSurface *surface = [[RCTFabricSurface alloc] initWithSurfacePresenter:self.surfacePresenter
                                                                      moduleName:moduleName
                                                               initialProperties:properties];
  surface.surfaceHandler.setDisplayMode(displayMode);
  [self _attachSurface:surface];

  __weak RCTFabricSurface *weakSurface = surface;
  // Use the BufferedRuntimeExecutor to start the surface after the main JS bundle was fully executed.
  [_instance callFunctionOnBufferedRuntimeExecutor:[weakSurface](facebook::jsi::Runtime &_) { [weakSurface start]; }];
  return surface;
}

- (RCTFabricSurface *)createSurfaceWithModuleName:(NSString *)moduleName initialProperties:(NSDictionary *)properties
{
  return [self createSurfaceWithModuleName:moduleName mode:DisplayMode::Visible initialProperties:properties];
}

- (RCTModuleRegistry *)moduleRegistry
{
  return _moduleRegistry;
}

- (RCTSurfacePresenter *)surfacePresenter
{
  return [_instance surfacePresenter];
}

- (RCTBundleManager *)bundleManager
{
  return _bundleManager;
}

- (void)callFunctionOnJSModule:(NSString *)moduleName method:(NSString *)method args:(NSArray *)args
{
  [_instance callFunctionOnJSModule:moduleName method:method args:args];
}

- (std::shared_ptr<facebook::react::CallInvoker>)jsCallInvoker
{
  RCTInstance *instance = _instance;
  return instance ? instance.jsCallInvoker : nullptr;
}

#pragma mark - RCTReloadListener

- (void)didReceiveReloadCommand
{
  [self _reloadWithShouldRestartSurfaces:YES];
}

- (void)dealloc
{
  [_instance invalidate];
  if (_inspectorPageId.has_value()) {
    int inspectorPageId = *_inspectorPageId;
    // Shared by the blocks below, which release its members explicitly: copies of a block keep only
    // the holder alive, so each member is destroyed on the queue that resets it.
    struct InspectorTeardown {
      std::shared_ptr<facebook::react::jsinspector_modern::HostTarget> target;
      std::shared_ptr<RCTHostHostTargetDelegate> delegate;
    };
    auto teardown = std::make_shared<InspectorTeardown>(
        InspectorTeardown{.target = std::move(_inspectorTarget), .delegate = std::move(_inspectorHostDelegate)});
    _inspectorPageId.reset();
    // Runs after the instance's unregistration, which invalidate above queued. The target references
    // the delegate, so it's destroyed first. The delegate owns UIKit objects, so it's released on the
    // main queue.
    RCTExecuteOnInspectorOrMainQueue(^{
      facebook::react::jsinspector_modern::getInspectorInstance().removePage(inspectorPageId);
      teardown->target.reset();
      RCTExecuteOnMainQueue(^{
        teardown->delegate.reset();
      });
    });
  }
}

#pragma mark - RCTInstanceDelegate

- (NSArray<NSString *> *)unstableModulesRequiringMainQueueSetup
{
  if ([_hostDelegate respondsToSelector:@selector(unstableModulesRequiringMainQueueSetup)]) {
    return [_hostDelegate unstableModulesRequiringMainQueueSetup];
  }
  return @[];
}

- (BOOL)instance:(RCTInstance *)instance
    didReceiveJSErrorStack:(NSArray<NSDictionary<NSString *, id> *> *)stack
                   message:(NSString *)message
           originalMessage:(NSString *_Nullable)originalMessage
                      name:(NSString *_Nullable)name
            componentStack:(NSString *_Nullable)componentStack
               exceptionId:(NSUInteger)exceptionId
                   isFatal:(BOOL)isFatal
                 extraData:(NSDictionary<NSString *, id> *)extraData
{
  if (![_hostDelegate respondsToSelector:@selector(host:
                                             didReceiveJSErrorStack:message:originalMessage:name:componentStack
                                                                   :exceptionId:isFatal:extraData:)]) {
    return NO;
  }

  [_hostDelegate host:self
      didReceiveJSErrorStack:stack
                     message:message
             originalMessage:originalMessage
                        name:name
              componentStack:componentStack
                 exceptionId:exceptionId
                     isFatal:isFatal
                   extraData:extraData];
  return YES;
}

- (void)instance:(RCTInstance *)instance didInitializeRuntime:(facebook::jsi::Runtime &)runtime
{
  if ([_hostDelegate respondsToSelector:@selector(host:didInitializeRuntime:)]) {
    [_hostDelegate host:self didInitializeRuntime:runtime];
  }
  // Runtime delegate is deprecated as of 0.84
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
  [self.runtimeDelegate host:self didInitializeRuntime:runtime];
#pragma clang diagnostic pop
}

- (void)instance:(RCTInstance *)instance resolveBundleURL:(RCTHostBundleURLCompletion)completion
{
  {
    std::lock_guard<std::mutex> lock(_bundleURLMutex);
    if (_pendingBundleURLCompletions != nil) {
      [_pendingBundleURLCompletions addObject:[completion copy]];
      return;
    }
  }
  completion(_bundleManager.bundleURL);
}

- (void)loadBundleAtURL:(NSURL *)sourceURL
             onProgress:(RCTSourceLoadProgressBlock)onProgress
             onComplete:(RCTSourceLoadBlock)loadCallback
{
  __weak RCTHost *weakSelf = self;
  RCTSourceLoadBlock onComplete = ^(NSError *error, RCTSource *source) {
    RCTHost *strongSelf = weakSelf;
    if (strongSelf != nil && source != nil) {
      strongSelf->_bundleManager.downloadedBundleFileURL = source.downloadedBundleFileURL;
    }
    loadCallback(error, source);
  };
  if ([_hostDelegate respondsToSelector:@selector(loadBundleAtURL:onProgress:onComplete:)]) {
    [_hostDelegate loadBundleAtURL:sourceURL onProgress:onProgress onComplete:onComplete];
  } else {
    [RCTJavaScriptLoader loadBundleAtURL:sourceURL onProgress:onProgress onComplete:onComplete];
  }
}

#pragma mark - RCTContextContainerHandling

- (void)didCreateContextContainer:(std::shared_ptr<facebook::react::ContextContainer>)contextContainer
{
  [_contextContainerHandler didCreateContextContainer:contextContainer];
}

#pragma mark - Internal

- (void)registerSegmentWithId:(NSNumber *)segmentId path:(NSString *)path
{
  [_instance registerSegmentWithId:segmentId path:path];
}

- (void)setBundleURLProvider:(RCTHostBundleURLProvider)bundleURLProvider
{
  _bundleURLProvider = [bundleURLProvider copy];
  _asyncBundleURLProvider = nil;
}

- (void)setContextContainerHandler:(id<RCTContextContainerHandling>)contextContainerHandler
{
  _contextContainerHandler = contextContainerHandler;
}

- (void)reload
{
  [self _reloadWithShouldRestartSurfaces:NO];
}

#pragma mark - Private

- (void)_attachSurface:(RCTFabricSurface *)surface
{
  _attachedSurfaces.push_back(surface);
}

- (NSArray<RCTFabricSurface *> *)_getAttachedSurfaces
{
  NSMutableArray<RCTFabricSurface *> *surfaces = [NSMutableArray new];
  for (RCTFabricSurface *surface : _attachedSurfaces) {
    if (surface) {
      [surfaces addObject:surface];
    }
  }

  return surfaces;
}

- (std::shared_ptr<facebook::react::JSRuntimeFactory>)_provideJSEngine
{
  RCTAssert(_jsEngineProvider, @"_jsEngineProvider must be non-nil");
  std::shared_ptr<facebook::react::JSRuntimeFactory> jsEngine = _jsEngineProvider();
  RCTAssert(jsEngine != nullptr, @"_jsEngineProvider must return a nonnull pointer");

  return jsEngine;
}

- (void)_resolveBundleURL
{
  if (!_asyncBundleURLProvider) {
    NSURL *bundleURL = _bundleURLProvider ? _bundleURLProvider() : nil;
    std::lock_guard<std::mutex> lock(_bundleURLMutex);
    _pendingBundleURLCompletions = nil;
    if (_bundleURLProvider) {
      [self _setBundleURL:bundleURL];
    }
    return;
  }

  NSMutableArray<RCTHostBundleURLCompletion> *pendingCompletions = [NSMutableArray new];
  {
    std::lock_guard<std::mutex> lock(_bundleURLMutex);
    _pendingBundleURLCompletions = pendingCompletions;
  }
  __weak RCTHost *weakSelf = self;
  _asyncBundleURLProvider(^(NSURL *bundleURL) {
    [weakSelf _didResolveBundleURL:bundleURL pendingCompletions:pendingCompletions];
  });
}

- (void)_didResolveBundleURL:(NSURL *)bundleURL
          pendingCompletions:(NSMutableArray<RCTHostBundleURLCompletion> *)pendingCompletions
{
  {
    std::lock_guard<std::mutex> lock(_bundleURLMutex);
    // A later start or reload, or an explicitly set URL, has superseded this resolution.
    if (_pendingBundleURLCompletions != pendingCompletions) {
      return;
    }
    _pendingBundleURLCompletions = nil;
    [self _setBundleURL:bundleURL];
  }
  NSURL *resolvedURL = _bundleManager.bundleURL;
  for (RCTHostBundleURLCompletion completion in pendingCompletions) {
    completion(resolvedURL);
  }
}

// An explicitly set non-nil URL wins over an in-flight async resolution.
- (void)_overrideBundleURL:(NSURL *)bundleURL
{
  NSMutableArray<RCTHostBundleURLCompletion> *pendingCompletions = nil;
  {
    std::lock_guard<std::mutex> lock(_bundleURLMutex);
    if (bundleURL) {
      pendingCompletions = _pendingBundleURLCompletions;
      _pendingBundleURLCompletions = nil;
    }
    [self _setBundleURL:bundleURL];
  }
  NSURL *resolvedURL = _bundleManager.bundleURL;
  for (RCTHostBundleURLCompletion completion in pendingCompletions) {
    completion(resolvedURL);
  }
}

// Requires _bundleURLMutex.
- (void)_setBundleURL:(NSURL *)bundleURL
{
  // Reset the _bundleURL ivar if the RCTHost delegate presents a new bundleURL
  NSURL *newDelegateBundleURL = bundleURL;
  if (newDelegateBundleURL && ![newDelegateBundleURL isEqual:_oldDelegateBundleURL]) {
    _oldDelegateBundleURL = newDelegateBundleURL;
    _bundleURL = newDelegateBundleURL;
  }

  // Sanitize the bundle URL
  _bundleURL = [RCTConvert NSURL:_bundleURL.absoluteString];

  // Update the global bundle URL
  RCTReloadCommandSetBundleURL(_bundleURL);
}

- (void)_reloadWithShouldRestartSurfaces:(BOOL)shouldRestartSurfaces
{
  [_instance invalidate];
  _instance = nil;
  [self _resolveBundleURL];

  _instance = [[RCTInstance alloc] initWithDelegate:self
                                   jsRuntimeFactory:[self _provideJSEngine]
                                      bundleManager:_bundleManager
                         turboModuleManagerDelegate:_turboModuleManagerDelegate
                                     moduleRegistry:_moduleRegistry
                              parentInspectorTarget:_inspectorTarget.get()
                                      launchOptions:_launchOptions
                               devMenuConfiguration:_devMenuConfiguration];
  [_hostDelegate hostDidStart:self];

  for (RCTFabricSurface *surface in [self _getAttachedSurfaces]) {
    [surface resetWithSurfacePresenter:self.surfacePresenter];
    if (shouldRestartSurfaces) {
      [_instance callFunctionOnBufferedRuntimeExecutor:[surface](facebook::jsi::Runtime &_) { [surface start]; }];
    }
  }
}

#pragma mark - jsinspector_modern

- (jsinspector_modern::HostTarget *)inspectorTarget
{
  return _inspectorTarget.get();
}

@end
