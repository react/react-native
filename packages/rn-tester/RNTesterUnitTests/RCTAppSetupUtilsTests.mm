/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <React-RCTAppDelegate/RCTAppSetupUtils.h>
#import <React/RCTBlobManager.h>
#import <React/RCTBridgeModule.h>
#import <React/RCTNetworking.h>
#import <React/RCTTurboModuleRegistry.h>

#include <cstring>

// Answers `blobModule` for "BlobModule" and nil for every other name. With a
// nil `blobModule` it answers like an RCTTurboModuleManager that is being
// invalidated, as during a reload.
@interface RCTAppSetupUtilsTestsTurboModuleRegistry : NSObject <RCTTurboModuleRegistry>
@property (nonatomic, strong, nullable) id blobModule;
@end

@implementation RCTAppSetupUtilsTestsTurboModuleRegistry

- (id)moduleForName:(const char *)moduleName
{
  return [self moduleForName:moduleName warnOnLookupFailure:YES];
}

- (id)moduleForName:(const char *)moduleName warnOnLookupFailure:(BOOL)warnOnLookupFailure
{
  return std::strcmp(moduleName, "BlobModule") == 0 ? self.blobModule : nil;
}

- (BOOL)moduleIsInitialized:(const char *)moduleName
{
  return [self moduleForName:moduleName] != nil;
}

@end

@interface RCTAppSetupUtilsTests : XCTestCase
@end

@implementation RCTAppSetupUtilsTests {
  RCTAppSetupUtilsTestsTurboModuleRegistry *_turboModuleRegistry;
  RCTModuleRegistry *_moduleRegistry;
  RCTNetworking *_networking;
}

- (void)setUp
{
  [super setUp];

  _turboModuleRegistry = [RCTAppSetupUtilsTestsTurboModuleRegistry new];
  _moduleRegistry = [RCTModuleRegistry new];
  [_moduleRegistry setTurboModuleRegistry:_turboModuleRegistry];

  _networking = (RCTNetworking *)RCTAppSetupDefaultModuleFromClass(RCTNetworking.class, nil);
  // RCTNetworking holds its module registry weakly, so the test keeps it alive.
  _networking.moduleRegistry = _moduleRegistry;
}

- (NSURLRequest *)requestWithURLString:(NSString *)URLString
{
  return [NSURLRequest requestWithURL:[NSURL URLWithString:URLString]];
}

- (void)testNetworkingHandlersIncludeBlobModule
{
  _turboModuleRegistry.blobModule = [RCTBlobManager new];

  XCTAssertTrue([_networking canHandleRequest:[self requestWithURLString:@"https://reactnative.dev"]]);
  XCTAssertTrue([_networking canHandleRequest:[self requestWithURLString:@"blob:1234?offset=0&size=1"]]);
}

- (void)testNetworkingHandlersSkipBlobModuleTheRegistryNoLongerAnswers
{
  _turboModuleRegistry.blobModule = nil;

  XCTAssertNoThrow([_networking canHandleRequest:[self requestWithURLString:@"https://reactnative.dev"]]);
  XCTAssertTrue([_networking canHandleRequest:[self requestWithURLString:@"https://reactnative.dev"]]);
  XCTAssertTrue([_networking canHandleRequest:[self requestWithURLString:@"data:text/plain,hello"]]);
  XCTAssertFalse([_networking canHandleRequest:[self requestWithURLString:@"blob:1234?offset=0&size=1"]]);
}

@end
