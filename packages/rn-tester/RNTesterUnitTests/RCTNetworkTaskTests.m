/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <OCMock/OCMock.h>
#import <React/RCTInspectorNetworkReporter.h>
#import <React/RCTNetworkTask.h>
#import <React/RCTURLRequestHandler.h>
#import <XCTest/XCTest.h>

@interface TestHandler<RCTURLRequestHandler> : NSObject
@property (nonatomic, strong) id token;
@end

@implementation TestHandler
- (BOOL)canHandleRequest:(NSURLRequest *)request
{
  return YES;
}
- (id)sendRequest:(NSURLRequest *)request withDelegate:(id<RCTURLRequestDelegate>)delegate
{
  self.token = [[NSUUID UUID] UUIDString];
  return self.token;
}
@end

@interface TestReleaseObserver : NSObject
@property (nonatomic, copy) void (^onRelease)(void);
@end

@implementation TestReleaseObserver
- (void)dealloc
{
  if (_onRelease) {
    _onRelease();
  }
}
@end

@interface RCTNetworkTaskTests : XCTestCase

@end

@implementation RCTNetworkTaskTests {
  NSURLRequest *_request;
  TestHandler *_handler;
  dispatch_queue_t _callbackQueue;
  id _reporter;
}

- (void)setUp
{
  _request = [[NSURLRequest alloc] initWithURL:[[NSURL alloc] initWithString:@"https://developers.facebook.com"]];
  _handler = [[TestHandler alloc] init];
  _callbackQueue = dispatch_queue_create("RCTNetworkTaskTests", DISPATCH_QUEUE_SERIAL);
}

- (void)tearDown
{
  [_reporter stopMocking];
}

- (void)testCanReadTaskStatus
{
  NSURL *url = [[NSURL alloc] initWithString:@"https://developers.facebook.com"];
  NSURLRequest *request = [[NSURLRequest alloc] initWithURL:url];
  dispatch_queue_t callbackQueue =
      dispatch_queue_create("RCTNetworkTaskTests-testCanReadTaskStatus", DISPATCH_QUEUE_SERIAL);
  id<RCTURLRequestHandler> testHandler = (id<RCTURLRequestHandler>)[[TestHandler alloc] init];
  RCTNetworkTask *task = [[RCTNetworkTask alloc] initWithRequest:request
                                                         handler:testHandler
                                                   callbackQueue:callbackQueue];
  XCTAssertEqual(task.status, RCTNetworkTaskPending);
  [task start];
  XCTAssertEqual(task.status, RCTNetworkTaskInProgress);
  [task cancel];
  XCTAssertEqual(task.status, RCTNetworkTaskFinished);
}

- (void)testTracksResponseServedFromCache
{
  NSURL *url = [[NSURL alloc] initWithString:@"https://developers.facebook.com"];
  NSURLRequest *request = [[NSURLRequest alloc] initWithURL:url];
  dispatch_queue_t callbackQueue =
      dispatch_queue_create("RCTNetworkTaskTests-testTracksResponseServedFromCache", DISPATCH_QUEUE_SERIAL);
  TestHandler *testHandler = [[TestHandler alloc] init];
  RCTNetworkTask *task = [[RCTNetworkTask alloc] initWithRequest:request
                                                         handler:(id<RCTURLRequestHandler>)testHandler
                                                   callbackQueue:callbackQueue];
  [task start];
  XCTAssertFalse(task.servedFromCache);

  [task URLRequestWasServedFromCache:testHandler.token];

  XCTAssertTrue(task.servedFromCache);
}

- (void)testReportsOwnLifecycleToInspector
{
  _reporter = OCMClassMock([RCTInspectorNetworkReporter class]);
  RCTNetworkTask *task = [[RCTNetworkTask alloc] initWithRequest:_request
                                                         handler:(id<RCTURLRequestHandler>)_handler
                                                   callbackQueue:_callbackQueue];
  NSString *requestId = task.devToolsRequestId;
  NSHTTPURLResponse *response = [[NSHTTPURLResponse alloc] initWithURL:_request.URL
                                                            statusCode:404
                                                           HTTPVersion:@"HTTP/1.1"
                                                          headerFields:@{@"Content-Type" : @"image/png"}];
  NSData *data = [@"data" dataUsingEncoding:NSUTF8StringEncoding];

  [task start];
  [task URLRequest:_handler.token didReceiveResponse:response];
  [task URLRequest:_handler.token didReceiveData:data];
  [task URLRequest:_handler.token didCompleteWithError:nil];

  OCMVerify([_reporter reportRequestStart:requestId request:_request encodedDataLength:0]);
  OCMVerify([_reporter reportConnectionTiming:requestId request:_request]);
  OCMVerify([_reporter reportResponseStart:requestId
                                  response:response
                                statusCode:404
                                   headers:response.allHeaderFields]);
  OCMVerify([_reporter reportDataReceived:requestId data:data]);
  OCMVerify([_reporter maybeStoreResponseBody:requestId data:data base64Encoded:YES]);
  OCMVerify([_reporter reportResponseEnd:requestId encodedDataLength:(int)data.length]);
}

- (void)testReportsResponseServedFromCacheToInspector
{
  _reporter = OCMClassMock([RCTInspectorNetworkReporter class]);
  RCTNetworkTask *task = [[RCTNetworkTask alloc] initWithRequest:_request
                                                         handler:(id<RCTURLRequestHandler>)_handler
                                                   callbackQueue:_callbackQueue];
  NSString *requestId = task.devToolsRequestId;
  NSHTTPURLResponse *response = [[NSHTTPURLResponse alloc] initWithURL:_request.URL
                                                            statusCode:200
                                                           HTTPVersion:nil
                                                          headerFields:nil];

  [task start];
  [task URLRequest:_handler.token didReceiveResponse:response];
  [task URLRequest:_handler.token didReceiveData:[@"cached" dataUsingEncoding:NSUTF8StringEncoding]];
  [task URLRequestWasServedFromCache:_handler.token];
  [task URLRequest:_handler.token didCompleteWithError:nil];

  OCMVerify([_reporter reportServedFromCache:requestId]);
  OCMVerify([_reporter reportResponseEnd:requestId encodedDataLength:0]);
}

- (void)testReportsFailureToInspector
{
  _reporter = OCMClassMock([RCTInspectorNetworkReporter class]);
  RCTNetworkTask *task = [[RCTNetworkTask alloc] initWithRequest:_request
                                                         handler:(id<RCTURLRequestHandler>)_handler
                                                   callbackQueue:_callbackQueue];

  [task start];
  [task URLRequest:_handler.token
      didCompleteWithError:[NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorCannotConnectToHost userInfo:nil]];

  OCMVerify([_reporter reportRequestFailed:task.devToolsRequestId cancelled:NO]);
}

- (void)testReportsCancellationToInspectorOnce
{
  _reporter = OCMClassMock([RCTInspectorNetworkReporter class]);
  RCTNetworkTask *task = [[RCTNetworkTask alloc] initWithRequest:_request
                                                         handler:(id<RCTURLRequestHandler>)_handler
                                                   callbackQueue:_callbackQueue];
  OCMReject([_reporter reportRequestFailed:task.devToolsRequestId cancelled:NO]);

  [task start];
  [task cancel];
  [task URLRequest:_handler.token
      didCompleteWithError:[NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorCancelled userInfo:nil]];

  OCMVerify(times(1), [_reporter reportRequestFailed:task.devToolsRequestId cancelled:YES]);
}

- (void)testDoesNotReportToInspectorWithDevToolsRequestId
{
  _reporter = OCMStrictClassMock([RCTInspectorNetworkReporter class]);
  RCTNetworkTask *task = [[RCTNetworkTask alloc] initWithDevToolsRequestId:@"caller-reported"
                                                                   request:_request
                                                                   handler:(id<RCTURLRequestHandler>)_handler
                                                             callbackQueue:_callbackQueue];

  [task start];
  [task URLRequest:_handler.token didReceiveResponse:[[NSURLResponse alloc] init]];
  [task URLRequest:_handler.token didReceiveData:[NSData data]];
  [task URLRequest:_handler.token didCompleteWithError:nil];
}

- (void)testIgnoresHandlerAfterCancellation
{
  RCTNetworkTask *task = [[RCTNetworkTask alloc] initWithRequest:_request
                                                         handler:(id<RCTURLRequestHandler>)_handler
                                                   callbackQueue:_callbackQueue];
  __block NSInteger callbacks = 0;
  task.responseBlock = ^(NSURLResponse *response) {
    callbacks++;
  };
  task.downloadProgressBlock = ^(int64_t progress, int64_t total) {
    callbacks++;
  };
  task.completionBlock = ^(NSURLResponse *response, NSData *data, NSError *error) {
    callbacks++;
  };

  [task start];
  [task cancel];
  [task URLRequest:_handler.token didReceiveResponse:[[NSURLResponse alloc] init]];
  [task URLRequest:_handler.token didReceiveData:[NSData data]];
  [task URLRequest:_handler.token didCompleteWithError:nil];
  dispatch_sync(
      _callbackQueue,
      ^{
      });

  XCTAssertEqual(callbacks, 0);
  XCTAssertNil(task.requestToken);
  XCTAssertEqual(task.status, RCTNetworkTaskFinished);
}

- (void)testStaysFinishedWhenHandlerCompletesWhileStarting
{
  id handler = OCMPartialMock(_handler);
  OCMStub([handler sendRequest:[OCMArg any] withDelegate:[OCMArg any]]).andDo(^(NSInvocation *invocation) {
    __unsafe_unretained id<RCTURLRequestDelegate> delegate;
    [invocation getArgument:&delegate atIndex:3];
    __unsafe_unretained id token = @"token";
    [delegate URLRequest:token didCompleteWithError:nil];
    [invocation setReturnValue:&token];
  });
  RCTNetworkTask *task = [[RCTNetworkTask alloc] initWithRequest:_request
                                                         handler:(id<RCTURLRequestHandler>)handler
                                                   callbackQueue:_callbackQueue];

  [task start];

  XCTAssertEqual(task.status, RCTNetworkTaskFinished);
}

- (void)testCanUseTaskWhileItsBlocksAreReleased
{
  RCTNetworkTask *task = [[RCTNetworkTask alloc] initWithRequest:_request
                                                         handler:(id<RCTURLRequestHandler>)_handler
                                                   callbackQueue:_callbackQueue];
  __weak RCTNetworkTask *weakTask = task;
  __block RCTNetworkTaskStatus statusOnRelease = RCTNetworkTaskPending;
  @autoreleasepool {
    TestReleaseObserver *observer = [[TestReleaseObserver alloc] init];
    observer.onRelease = ^{
      // Takes the lock of the task.
      weakTask.completionBlock = nil;
      statusOnRelease = weakTask.status;
    };
    task.downloadProgressBlock = ^(int64_t progress, int64_t total) {
      [observer self];
    };
  }

  [task start];
  [task cancel];

  XCTAssertEqual(statusOnRelease, RCTNetworkTaskFinished);
}

- (void)testCancelWhileHandlerDeliversData
{
  dispatch_queue_t handlerQueue = dispatch_queue_create("RCTNetworkTaskTests-handler", DISPATCH_QUEUE_CONCURRENT);
  dispatch_group_t group = dispatch_group_create();
  NSData *data = [@"data" dataUsingEncoding:NSUTF8StringEncoding];

  for (NSInteger i = 0; i < 20000; i++) {
    @autoreleasepool {
      TestHandler *handler = [[TestHandler alloc] init];
      RCTNetworkTask *task = [[RCTNetworkTask alloc] initWithDevToolsRequestId:@"test"
                                                                       request:_request
                                                                       handler:(id<RCTURLRequestHandler>)handler
                                                                 callbackQueue:_callbackQueue];
      NSObject *captured = [[NSObject alloc] init];
      task.downloadProgressBlock = ^(int64_t progress, int64_t total) {
        [captured self];
      };
      task.completionBlock = ^(NSURLResponse *response, NSData *receivedData, NSError *error) {
        [captured self];
      };
      [task start];
      id token = handler.token;
      dispatch_group_async(group, handlerQueue, ^{
        [task URLRequest:token didReceiveData:data];
        [task URLRequest:token didCompleteWithError:nil];
      });
      [task cancel];
      XCTAssertEqual(task.status, RCTNetworkTaskFinished);
    }
  }

  dispatch_group_wait(group, DISPATCH_TIME_FOREVER);
  dispatch_sync(
      _callbackQueue,
      ^{
      });
}

@end
