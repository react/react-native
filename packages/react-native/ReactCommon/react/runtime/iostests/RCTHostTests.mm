/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <RCTTestUtils/RCTMemoryUtils.h>
#import <RCTTestUtils/ShimRCTInstance.h>
#import <React/RCTBundleManager.h>
#import <React/RCTDevMenu.h>
#import <React/RCTLog.h>
#import <React/RCTMockDef.h>
#import <ReactCommon/RCTHermesInstance.h>
#import <ReactCommon/RCTHost+Internal.h>
#import <ReactCommon/RCTHost.h>
#import <ReactCommon/RCTInstance.h>
#import <ReactCommon/RCTTurboModuleManager.h>
#import <hermes/hermes.h>

#import <OCMock/OCMock.h>

RCT_MOCK_REF(RCTHost, _RCTLogNativeInternal);

RCTLogLevel gLogLevel;
int gLogCalledTimes = 0;
NSString *gLogMessage = nil;
static void RCTLogNativeInternalMock(RCTLogLevel level, const char *fileName, int lineNumber, NSString *format, ...)
{
  gLogLevel = level;
  gLogCalledTimes++;

  va_list args;
  va_start(args, format);
  gLogMessage = [[NSString alloc] initWithFormat:format arguments:args];
  va_end(args);
}

@interface RCTHostTests : XCTestCase
@end

@implementation RCTHostTests {
  RCTHost *_subject;
  id<RCTHostDelegate> _mockHostDelegate;
}

static ShimRCTInstance *shimmedRCTInstance;

- (void)setUp
{
  [super setUp];

  RCTAutoReleasePoolPush();

  shimmedRCTInstance = [ShimRCTInstance new];

  _mockHostDelegate = OCMProtocolMock(@protocol(RCTHostDelegate));
  _subject = [[RCTHost alloc] initWithBundleURL:OCMClassMock([NSURL class])
                                   hostDelegate:_mockHostDelegate
                     turboModuleManagerDelegate:OCMProtocolMock(@protocol(RCTTurboModuleManagerDelegate))
                               jsEngineProvider:^std::shared_ptr<facebook::react::JSRuntimeFactory>() {
                                 return std::make_shared<facebook::react::RCTHermesInstance>();
                               }
                                  launchOptions:nil];
}

- (void)tearDown
{
  RCTAutoReleasePoolPop();

  _subject = nil;
  XCTAssertEqual(RCTGetRetainCount(_subject), 0);

  _mockHostDelegate = nil;
  XCTAssertEqual(RCTGetRetainCount(_mockHostDelegate), 0);

  [shimmedRCTInstance reset];
  gLogCalledTimes = 0;
  gLogMessage = nil;

  [super tearDown];
}

- (void)testStart
{
  RCT_MOCK_SET(RCTHost, _RCTLogNativeInternal, RCTLogNativeInternalMock);

  XCTAssertEqual(shimmedRCTInstance.initCount, 0);
  [_subject start];
  OCMVerify(OCMTimes(1), [_mockHostDelegate hostDidStart:_subject]);
  XCTAssertEqual(shimmedRCTInstance.initCount, 1);
  XCTAssertEqual(gLogCalledTimes, 0);

  XCTAssertEqual(shimmedRCTInstance.invalidateCount, 0);
  [_subject start];
  XCTAssertEqual(shimmedRCTInstance.initCount, 2);
  XCTAssertEqual(shimmedRCTInstance.invalidateCount, 1);
  OCMVerify(OCMTimes(2), [_mockHostDelegate hostDidStart:_subject]);
  XCTAssertEqual(gLogLevel, RCTLogLevelWarning);
  XCTAssertEqual(gLogCalledTimes, 1);
  XCTAssertEqualObjects(
      gLogMessage,
      @"RCTHost should not be creating a new instance if one already exists. This implies there is a bug with how/when this method is being called.");

  RCT_MOCK_RESET(RCTHost, _RCTLogNativeInternal);
}

- (RCTHost *)makeHostWithAsyncBundleURLProvider:(RCTHostAsyncBundleURLProvider)provider
{
  return [self makeHostWithAsyncBundleURLProvider:provider
                              bundleConfiguration:[RCTBundleConfiguration defaultConfiguration]];
}

- (RCTHost *)makeHostWithAsyncBundleURLProvider:(RCTHostAsyncBundleURLProvider)provider
                            bundleConfiguration:(RCTBundleConfiguration *)bundleConfiguration
{
  return [[RCTHost alloc] initWithAsyncBundleURLProvider:provider
                                            hostDelegate:_mockHostDelegate
                              turboModuleManagerDelegate:OCMProtocolMock(@protocol(RCTTurboModuleManagerDelegate))
                                        jsEngineProvider:^std::shared_ptr<facebook::react::JSRuntimeFactory>() {
                                          return std::make_shared<facebook::react::RCTHermesInstance>();
                                        }
                                           launchOptions:nil
                                     bundleConfiguration:bundleConfiguration
                                    devMenuConfiguration:[RCTDevMenuConfiguration defaultConfiguration]];
}

// XCTest and OCMock assertion macros expand to C varargs calls and catch-by-value handlers.
// NOLINTBEGIN(cppcoreguidelines-pro-type-vararg,misc-throw-by-value-catch-by-reference)
- (void)testResolveBundleURLWithSyncProviderCompletesImmediately
{
  [_subject start];

  __block BOOL resolved = NO;
  [(id<RCTInstanceDelegate>)_subject instance:[OCMArg any]
                             resolveBundleURL:^(NSURL *_) {
                               resolved = YES;
                             }];

  XCTAssertTrue(resolved);
}

- (void)testStartWithAsyncProviderCreatesInstanceBeforeURLResolves
{
  __block RCTHostBundleURLCompletion providerCompletion = nil;
  RCTHost *host = [self makeHostWithAsyncBundleURLProvider:^(RCTHostBundleURLCompletion completion) {
    providerCompletion = completion;
  }];

  [host start];

  XCTAssertEqual(shimmedRCTInstance.initCount, 1);
  OCMVerify(OCMTimes(1), [_mockHostDelegate hostDidStart:host]);
  XCTAssertNotNil(providerCompletion);
}

- (void)testResolveBundleURLWaitsForAsyncProvider
{
  __block RCTHostBundleURLCompletion providerCompletion = nil;
  RCTHost *host = [self makeHostWithAsyncBundleURLProvider:^(RCTHostBundleURLCompletion completion) {
    providerCompletion = completion;
  }];
  [host start];

  __block NSURL *resolvedURL = nil;
  [(id<RCTInstanceDelegate>)host instance:[OCMArg any]
                         resolveBundleURL:^(NSURL *bundleURL) {
                           resolvedURL = bundleURL;
                         }];
  XCTAssertNil(resolvedURL);

  NSURL *bundleURL = [NSURL URLWithString:@"http://localhost:8081/index.bundle"];
  providerCompletion(bundleURL);

  XCTAssertEqualObjects(resolvedURL, bundleURL);
  XCTAssertEqualObjects(host.bundleManager.bundleURL, bundleURL);
}

- (void)testReloadIgnoresSupersededAsyncResolution
{
  NSMutableArray<RCTHostBundleURLCompletion> *providerCompletions = [NSMutableArray new];
  RCTHost *host = [self makeHostWithAsyncBundleURLProvider:^(RCTHostBundleURLCompletion completion) {
    [providerCompletions addObject:completion];
  }];
  [host start];
  [host reload];
  XCTAssertEqual(providerCompletions.count, 2u);
  XCTAssertEqual(shimmedRCTInstance.initCount, 2);

  __block NSURL *resolvedURL = nil;
  [(id<RCTInstanceDelegate>)host instance:[OCMArg any]
                         resolveBundleURL:^(NSURL *bundleURL) {
                           resolvedURL = bundleURL;
                         }];

  providerCompletions[0]([NSURL URLWithString:@"http://localhost:8081/stale.bundle"]);
  XCTAssertNil(resolvedURL);

  NSURL *bundleURL = [NSURL URLWithString:@"http://localhost:8081/index.bundle"];
  providerCompletions[1](bundleURL);
  XCTAssertEqualObjects(resolvedURL, bundleURL);
}

- (void)testSetBundleURLWinsOverPendingAsyncResolution
{
  __block RCTHostBundleURLCompletion providerCompletion = nil;
  RCTHost *host = [self makeHostWithAsyncBundleURLProvider:^(RCTHostBundleURLCompletion completion) {
    providerCompletion = completion;
  }];
  [host start];

  __block NSURL *resolvedURL = nil;
  [(id<RCTInstanceDelegate>)host instance:[OCMArg any]
                         resolveBundleURL:^(NSURL *bundleURL) {
                           resolvedURL = bundleURL;
                         }];

  NSURL *bundleURL = [NSURL URLWithString:@"http://localhost:8081/index.bundle"];
  [host.bundleManager setBundleURL:bundleURL];
  XCTAssertEqualObjects(resolvedURL, bundleURL);

  providerCompletion([NSURL URLWithString:@"http://localhost:8081/stale.bundle"]);
  XCTAssertEqualObjects(host.bundleManager.bundleURL, bundleURL);
}

- (void)testSwitchingToSyncProviderDropsPendingAsyncResolution
{
  __block RCTHostBundleURLCompletion providerCompletion = nil;
  RCTHost *host = [self makeHostWithAsyncBundleURLProvider:^(RCTHostBundleURLCompletion completion) {
    providerCompletion = completion;
  }];
  [host start];

  NSURL *bundleURL = [NSURL URLWithString:@"http://localhost:8081/index.bundle"];
  [host setBundleURLProvider:^NSURL * {
    return bundleURL;
  }];
  [host reload];

  __block NSURL *resolvedURL = nil;
  [(id<RCTInstanceDelegate>)host instance:[OCMArg any]
                         resolveBundleURL:^(NSURL *url) {
                           resolvedURL = url;
                         }];
  XCTAssertEqualObjects(resolvedURL, bundleURL);

  providerCompletion([NSURL URLWithString:@"http://localhost:8081/stale.bundle"]);
  XCTAssertEqualObjects(host.bundleManager.bundleURL, bundleURL);
}

- (void)testAsyncResolutionAnswersWithBundleConfigurationURL
{
  __block RCTHostBundleURLCompletion providerCompletion = nil;
  NSURL *bundleFileURL = [NSURL fileURLWithPath:@"/tmp/main.jsbundle"];
  RCTHost *host = [self
      makeHostWithAsyncBundleURLProvider:^(RCTHostBundleURLCompletion completion) {
        providerCompletion = completion;
      }
                     bundleConfiguration:[[RCTBundleConfiguration alloc] initWithBundleFilePath:bundleFileURL]];
  [host start];

  __block NSURL *resolvedURL = nil;
  [(id<RCTInstanceDelegate>)host instance:[OCMArg any]
                         resolveBundleURL:^(NSURL *url) {
                           resolvedURL = url;
                         }];
  providerCompletion([NSURL URLWithString:@"http://localhost:8081/index.bundle"]);

  XCTAssertEqualObjects(resolvedURL, bundleFileURL);
}

// NOLINTEND(cppcoreguidelines-pro-type-vararg,misc-throw-by-value-catch-by-reference)

- (void)testCallFunctionOnJSModule
{
  [_subject start];

  NSArray *args = @[ @"hi", @(5), @(NO) ];
  [_subject callFunctionOnJSModule:@"jsModule" method:@"method" args:args];

  XCTAssertEqualObjects(shimmedRCTInstance.jsModuleName, @"jsModule");
  XCTAssertEqualObjects(shimmedRCTInstance.method, @"method");
  XCTAssertEqualObjects(shimmedRCTInstance.args, args);
}

- (void)testDidReceiveErrorStack
{
  id<RCTInstanceDelegate> instanceDelegate = (id<RCTInstanceDelegate>)_subject;

  NSMutableArray<NSDictionary<NSString *, id> *> *stack = [NSMutableArray array];

  NSMutableDictionary<NSString *, id> *stackFrame0 = [NSMutableDictionary dictionary];
  stackFrame0[@"linenumber"] = @(3);
  stackFrame0[@"column"] = @(4);
  stackFrame0[@"methodname"] = @"method1";
  stackFrame0[@"file"] = @"file1.js";
  [stack addObject:stackFrame0];

  NSMutableDictionary<NSString *, id> *stackFrame1 = [NSMutableDictionary dictionary];
  stackFrame0[@"linenumber"] = @(63);
  stackFrame0[@"column"] = @(44);
  stackFrame0[@"methodname"] = @"method2";
  stackFrame0[@"file"] = @"file2.js";
  [stack addObject:stackFrame1];

  id extraData = [NSDictionary dictionary];

  [instanceDelegate instance:[OCMArg any]
      didReceiveJSErrorStack:stack
                     message:@"message"
             originalMessage:nil
                        name:nil
              componentStack:nil
                 exceptionId:5
                     isFatal:YES
                   extraData:extraData];

  OCMVerify(
      OCMTimes(1),
      [_mockHostDelegate host:_subject
          didReceiveJSErrorStack:stack
                         message:@"message"
                 originalMessage:nil
                            name:nil
                  componentStack:nil
                     exceptionId:5
                         isFatal:YES
                       extraData:extraData]);
}

- (void)testDidInitializeRuntime
{
  auto hermesRuntime = facebook::hermes::makeHermesRuntime();
  facebook::jsi::Runtime *rt = hermesRuntime.get();

  id<RCTInstanceDelegate> instanceDelegate = (id<RCTInstanceDelegate>)_subject;
  [instanceDelegate instance:[OCMArg any] didInitializeRuntime:*rt];

  OCMVerify(OCMTimes(1), [_mockHostDelegate host:_subject didInitializeRuntime:*rt]);
}

- (void)testDidInitializeRuntime_DEPRECATED
{
  id<RCTHostRuntimeDelegate> mockRuntimeDelegate = OCMProtocolMock(@protocol(RCTHostRuntimeDelegate));
  _subject.runtimeDelegate = mockRuntimeDelegate;

  auto hermesRuntime = facebook::hermes::makeHermesRuntime();
  facebook::jsi::Runtime *rt = hermesRuntime.get();

  id<RCTInstanceDelegate> instanceDelegate = (id<RCTInstanceDelegate>)_subject;
  [instanceDelegate instance:[OCMArg any] didInitializeRuntime:*rt];

  OCMVerify(OCMTimes(1), [mockRuntimeDelegate host:_subject didInitializeRuntime:*rt]);
}

@end
