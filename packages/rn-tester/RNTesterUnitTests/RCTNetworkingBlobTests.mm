/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <FBReactNativeSpec/FBReactNativeSpec.h>
#import <React/RCTBlobManager.h>
#import <React/RCTNetworking.h>
#import <React/RCTURLRequestHandler.h>
#import <XCTest/XCTest.h>

// Records the requests that would go to the network.
@interface RCTTestBlobRequestHandler : NSObject <RCTURLRequestHandler>
@property (nonatomic, strong) NSMutableArray<NSURLRequest *> *requests;
@end

@implementation RCTTestBlobRequestHandler

- (BOOL)canHandleRequest:(__unused NSURLRequest *)request
{
  return YES;
}

- (id)sendRequest:(NSURLRequest *)request withDelegate:(__unused id<RCTURLRequestDelegate>)delegate
{
  [_requests addObject:request];
  return request;
}

@end

// Records the events that JavaScript receives.
@interface RCTTestBlobNetworking : RCTNetworking
@property (nonatomic, strong) NSMutableArray<NSArray *> *completions;
@end

@implementation RCTTestBlobNetworking

- (void)sendEventWithName:(NSString *)name body:(id)body
{
  if ([name isEqualToString:@"didCompleteNetworkResponse"]) {
    [_completions addObject:body];
  }
}

@end

@interface RCTNetworkingBlobTests : XCTestCase
@end

@implementation RCTNetworkingBlobTests {
  RCTBlobManager *_blobManager;
  RCTTestBlobRequestHandler *_handler;
  RCTTestBlobNetworking *_networking;
  NSNumber *_requestID;
}

- (void)setUp
{
  [super setUp];
  _blobManager = [RCTBlobManager new];
  [_blobManager initialize];
  _handler = [RCTTestBlobRequestHandler new];
  _handler.requests = [NSMutableArray new];
  RCTTestBlobRequestHandler *handler = _handler;
  _networking = [[RCTTestBlobNetworking alloc] initWithHandlersProvider:^(__unused RCTModuleRegistry *registry) {
    return @[ handler ];
  }];
  _networking.completions = [NSMutableArray new];
  [_networking setValue:dispatch_queue_create("RCTNetworkingBlobTests", DISPATCH_QUEUE_SERIAL) forKey:@"methodQueue"];
  [_networking addRequestHandler:(id<RCTNetworkingRequestHandler>)_blobManager];
  _requestID = nil;
}

- (void)testRequestWithBlobBody
{
  NSData *content = [@"file content" dataUsingEncoding:NSUTF8StringEncoding];
  [self sendBody:@{@"blob" : [self blobWithId:[_blobManager store:content] size:content.length]}];

  XCTAssertEqual(_handler.requests.count, 1u);
  XCTAssertEqualObjects(_handler.requests.firstObject.HTTPBody, content);
  XCTAssertNotNil(_requestID);
  XCTAssertEqual(_networking.completions.count, 0u);
}

- (void)testRequestWithUnreadableBlobBodyFails
{
  [self sendBody:@{@"blob" : [self blobWithId:[NSUUID UUID].UUIDString size:0]}];
  [self assertRequestFailed];
}

- (void)testRequestWithUnreadableBlobInFormDataFails
{
  NSDictionary *part = @{
    @"blob" : [self blobWithId:[NSUUID UUID].UUIDString size:0],
    @"headers" : @{@"content-disposition" : @"form-data; name=\"file\""},
  };
  [self sendBody:@{@"formData" : @[ part ]}];
  [self assertRequestFailed];
}

// JavaScript knows a request by its ID, so it must get the ID and then an error with this ID.
- (void)assertRequestFailed
{
  XCTAssertEqual(_handler.requests.count, 0u);
  XCTAssertNotNil(_requestID);
  XCTAssertEqual(_networking.completions.count, 1u);
  NSArray *expected = @[ _requestID ?: @0, @"The blob could not be read", @NO ];
  XCTAssertEqualObjects(_networking.completions.firstObject, expected);
}

- (NSDictionary *)blobWithId:(NSString *)blobId size:(NSUInteger)size
{
  return @{@"blobId" : blobId, @"offset" : @0, @"size" : @(size), @"type" : @"image/png"};
}

- (void)sendBody:(NSDictionary *)body
{
  JS::NativeNetworkingIOS::SpecSendRequestQuery query(@{
    @"method" : @"POST",
    @"url" : @"https://example.com/upload",
    @"data" : body,
    @"headers" : @{},
    @"responseType" : @"text",
    @"incrementalUpdates" : @NO,
    @"timeout" : @0,
    @"withCredentials" : @NO,
  });
  [(id<NativeNetworkingIOSSpec>)_networking sendRequest:query
                                               callback:^(NSArray *response) {
                                                 self->_requestID = response.firstObject;
                                               }];
  // The body of a request takes several steps on the method queue.
  for (int i = 0; i < 10; i++) {
    dispatch_sync(
        _networking.methodQueue,
        ^{
        });
  }
}

@end
