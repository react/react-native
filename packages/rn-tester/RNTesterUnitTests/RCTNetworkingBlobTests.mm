/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <FBReactNativeSpec/FBReactNativeSpec.h>
#import <React/RCTBlobManager.h>
#import <React/RCTFileRequestHandler.h>
#import <React/RCTNetworking.h>
#import <React/RCTURLRequestHandler.h>
#import <XCTest/XCTest.h>

// Records the requests that would go to the network.
@interface RCTTestBlobRequestHandler : NSObject <RCTURLRequestHandler>
@property (nonatomic, strong) NSMutableArray<NSURLRequest *> *requests;
@end

@implementation RCTTestBlobRequestHandler

- (BOOL)canHandleRequest:(NSURLRequest *)request
{
  return [request.URL.scheme isEqualToString:@"https"];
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
  NSArray *handlers = @[ _handler, _blobManager, [RCTFileRequestHandler new] ];
  _networking = [[RCTTestBlobNetworking alloc] initWithHandlersProvider:^(__unused RCTModuleRegistry *registry) {
    return handlers;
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
  XCTAssertEqualObjects(_networking.completions.firstObject[1], @"The blob could not be read");
}

- (void)testRequestWithBlobURLInFormData
{
  NSData *content = [@"file content" dataUsingEncoding:NSUTF8StringEncoding];
  [self sendFormDataWithURI:[self blobURLWithId:[_blobManager store:content] size:content.length]];

  XCTAssertEqual(_handler.requests.count, 1u);
  NSData *body = _handler.requests.firstObject.HTTPBody;
  XCTAssertNotEqual([body rangeOfData:content options:0 range:NSMakeRange(0, body.length)].location, NSNotFound);
  XCTAssertEqual(_networking.completions.count, 0u);
}

- (void)testRequestWithUnreadableBlobURLInFormDataFails
{
  [self sendFormDataWithURI:[self blobURLWithId:[NSUUID UUID].UUIDString size:0]];
  [self assertRequestFailed];
}

- (void)testRequestWithMissingFileInFormDataFails
{
  [self sendFormDataWithURI:@"file:///missing/photo.jpg"];
  [self assertRequestFailed];
}

// JavaScript knows a request by its ID, so it must get the ID and then an error with this ID.
- (void)assertRequestFailed
{
  XCTAssertEqual(_handler.requests.count, 0u);
  XCTAssertNotNil(_requestID);
  XCTAssertEqual(_networking.completions.count, 1u);
  NSArray *completion = _networking.completions.firstObject;
  XCTAssertEqualObjects(completion.firstObject, _requestID);
  XCTAssertTrue([completion[1] isKindOfClass:[NSString class]]);
}

// The URL that `URL.createObjectURL` gives.
- (NSString *)blobURLWithId:(NSString *)blobId size:(NSUInteger)size
{
  return [NSString stringWithFormat:@"blob:%@?offset=0&size=%lu", blobId, (unsigned long)size];
}

// The same data as `formData.append('file', {uri, name, type})` gives.
- (void)sendFormDataWithURI:(NSString *)uri
{
  [self sendBody:@{
    @"formData" : @[ @{
      @"uri" : uri,
      @"name" : @"image.png",
      @"type" : @"image/png",
      @"fieldName" : @"file",
      @"headers" : @{@"content-disposition" : @"form-data; name=\"file\"; filename=\"image.png\""},
    } ]
  }];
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
  // The body of a request loads on other queues. Then the request is sent, or it fails.
  __block BOOL finished = NO;
  NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:10];
  while (!finished && deadline.timeIntervalSinceNow > 0) {
    dispatch_sync(_networking.methodQueue, ^{
      finished = self->_handler.requests.count > 0 || self->_networking.completions.count > 0;
    });
    [NSThread sleepForTimeInterval:0.001];
  }
}

@end
