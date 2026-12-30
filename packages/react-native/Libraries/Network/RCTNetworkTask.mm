/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <atomic>
#import <mutex>
#import <optional>
#import <utility>

#import <React/RCTLog.h>
#import <React/RCTNetworkTask.h>
#import <React/RCTUtils.h>

#import "RCTInspectorNetworkReporter.h"
#import "RCTNetworkConversions.h"

namespace {

struct RCTNetworkTaskCallbacks {
  RCTURLRequestCompletionBlock completion;
  RCTURLRequestProgressBlock downloadProgress;
  RCTURLRequestIncrementalDataBlock incrementalData;
  RCTURLRequestResponseBlock response;
  RCTURLRequestProgressBlock uploadProgress;
};

/**
 * What a task held when it finished. Keeps the task alive too, as its reference to itself may be the last one.
 */
struct RCTFinishedNetworkTask {
  RCTNetworkTask *task;
  RCTNetworkTaskCallbacks callbacks;
  NSURLResponse *response;
  NSData *data;
};

} // namespace

@implementation RCTNetworkTask {
  id<RCTURLRequestHandler> _handler;
  dispatch_queue_t _callbackQueue;
  // The task is started, cancelled and called by its handler on different threads. The mutex guards the data, the
  // response, the token, the callbacks, the reference to itself and changes of the status. Do not call other code or
  // release a callback while holding it: they may use this task.
  std::mutex _mutex;
  NSMutableData *_data;
  NSURLResponse *_response;
  RCTNetworkTaskCallbacks _callbacks;
  std::atomic<RCTNetworkTaskStatus> _atomicStatus;
  std::atomic<bool> _servedFromCache;
  RCTNetworkTask *_selfReference;
  BOOL _reportsToInspector;
  std::atomic<bool> _isRequestOpenInInspector;
}

static constinit auto currentRequestId = std::atomic<NSUInteger>(0);

- (instancetype)initWithRequest:(NSURLRequest *)request
                        handler:(id<RCTURLRequestHandler>)handler
                  callbackQueue:(dispatch_queue_t)callbackQueue
{
  if ((self = [self initWithDevToolsRequestId:nil request:request handler:handler callbackQueue:callbackQueue])) {
#ifdef REACT_NATIVE_DEBUGGER_ENABLED
    _reportsToInspector = YES;
#endif
  }
  return self;
}

- (instancetype)initWithDevToolsRequestId:(NSString *)devToolsRequestId
                                  request:(NSURLRequest *)request
                                  handler:(id<RCTURLRequestHandler>)handler
                            callbackQueue:(dispatch_queue_t)callbackQueue
{
  RCTAssertParam(request);
  RCTAssertParam(handler);
  RCTAssertParam(callbackQueue);

  if ((self = [super init])) {
    _requestID = @(currentRequestId++);
    _devToolsRequestId = devToolsRequestId;
    if (_devToolsRequestId == nil) {
      _devToolsRequestId = [[NSUUID UUID] UUIDString];
    }
    _request = request;
    _handler = handler;
    _callbackQueue = callbackQueue;
    _atomicStatus = RCTNetworkTaskPending;

    dispatch_queue_set_specific(callbackQueue, (__bridge void *)self, (__bridge void *)self, NULL);
  }
  return self;
}

RCT_NOT_IMPLEMENTED(-(instancetype)init)

- (RCTNetworkTaskStatus)status
{
  return _atomicStatus;
}

- (BOOL)servedFromCache
{
  return _servedFromCache;
}

- (NSURLResponse *)response
{
  std::lock_guard<std::mutex> lock(_mutex);
  return _response;
}

- (RCTURLRequestCompletionBlock)completionBlock
{
  std::lock_guard<std::mutex> lock(_mutex);
  return _callbacks.completion;
}

- (void)setCompletionBlock:(RCTURLRequestCompletionBlock)completionBlock
{
  NS_VALID_UNTIL_END_OF_SCOPE RCTURLRequestCompletionBlock block = [completionBlock copy];
  std::lock_guard<std::mutex> lock(_mutex);
  std::swap(_callbacks.completion, block);
}

- (RCTURLRequestProgressBlock)downloadProgressBlock
{
  std::lock_guard<std::mutex> lock(_mutex);
  return _callbacks.downloadProgress;
}

- (void)setDownloadProgressBlock:(RCTURLRequestProgressBlock)downloadProgressBlock
{
  NS_VALID_UNTIL_END_OF_SCOPE RCTURLRequestProgressBlock block = [downloadProgressBlock copy];
  std::lock_guard<std::mutex> lock(_mutex);
  std::swap(_callbacks.downloadProgress, block);
}

- (RCTURLRequestIncrementalDataBlock)incrementalDataBlock
{
  std::lock_guard<std::mutex> lock(_mutex);
  return _callbacks.incrementalData;
}

- (void)setIncrementalDataBlock:(RCTURLRequestIncrementalDataBlock)incrementalDataBlock
{
  NS_VALID_UNTIL_END_OF_SCOPE RCTURLRequestIncrementalDataBlock block = [incrementalDataBlock copy];
  std::lock_guard<std::mutex> lock(_mutex);
  std::swap(_callbacks.incrementalData, block);
}

- (RCTURLRequestResponseBlock)responseBlock
{
  std::lock_guard<std::mutex> lock(_mutex);
  return _callbacks.response;
}

- (void)setResponseBlock:(RCTURLRequestResponseBlock)responseBlock
{
  NS_VALID_UNTIL_END_OF_SCOPE RCTURLRequestResponseBlock block = [responseBlock copy];
  std::lock_guard<std::mutex> lock(_mutex);
  std::swap(_callbacks.response, block);
}

- (RCTURLRequestProgressBlock)uploadProgressBlock
{
  std::lock_guard<std::mutex> lock(_mutex);
  return _callbacks.uploadProgress;
}

- (void)setUploadProgressBlock:(RCTURLRequestProgressBlock)uploadProgressBlock
{
  NS_VALID_UNTIL_END_OF_SCOPE RCTURLRequestProgressBlock block = [uploadProgressBlock copy];
  std::lock_guard<std::mutex> lock(_mutex);
  std::swap(_callbacks.uploadProgress, block);
}

/**
 * Moves the task to its final status. Returns nothing if it was finished already, so that only one caller ends it.
 */
- (std::optional<RCTFinishedNetworkTask>)finish
{
  std::lock_guard<std::mutex> lock(_mutex);
  if (_atomicStatus.exchange(RCTNetworkTaskFinished) == RCTNetworkTaskFinished) {
    return std::nullopt;
  }
  _requestToken = nil;
  return RCTFinishedNetworkTask{
      .task = std::exchange(_selfReference, nil),
      .callbacks = std::exchange(_callbacks, {}),
      .response = _response,
      .data = std::exchange(_data, nil),
  };
}

- (void)finishWithError:(NSError *)error
{
  auto finished = [self finish];
  if (!finished) {
    return;
  }
  [self reportRequestFailedToInspector:NO];
  if (RCTURLRequestCompletionBlock completionBlock = finished->callbacks.completion) {
    NSURLResponse *response = finished->response;
    [self dispatchCallback:^{
      completionBlock(response, nil, error);
    }];
  }
}

- (void)dispatchCallback:(dispatch_block_t)callback
{
  if (dispatch_get_specific((__bridge void *)self) == (__bridge void *)self) {
    callback();
  } else {
    dispatch_async(_callbackQueue, callback);
  }
}

- (void)start
{
  if (_atomicStatus != RCTNetworkTaskPending) {
    RCTLogError(@"RCTNetworkTask was already started or completed");
    return;
  }

  if (self.requestToken == nil) {
    if (_reportsToInspector) {
      _isRequestOpenInInspector = true;
      [RCTInspectorNetworkReporter reportRequestStart:_devToolsRequestId request:_request encodedDataLength:0];
      [RCTInspectorNetworkReporter reportConnectionTiming:_devToolsRequestId request:_request];
    }
    id token = [_handler sendRequest:_request withDelegate:self];
    if ([self validateRequestToken:token]) {
      std::lock_guard<std::mutex> lock(_mutex);
      // The handler may have completed the request already, or another thread cancelled it.
      if (_atomicStatus == RCTNetworkTaskPending) {
        _selfReference = self;
        _atomicStatus = RCTNetworkTaskInProgress;
      }
    }
  }
}

- (void)cancel
{
  id token = self.requestToken;
  auto finished = [self finish];
  if (!finished) {
    return;
  }

  if (token && [_handler respondsToSelector:@selector(cancelRequest:)]) {
    [_handler cancelRequest:token];
  }
  [self reportRequestFailedToInspector:YES];
}

- (void)reportRequestFailedToInspector:(BOOL)cancelled
{
  if (_isRequestOpenInInspector.exchange(false)) {
    [RCTInspectorNetworkReporter reportRequestFailed:_devToolsRequestId cancelled:cancelled];
  }
}

- (void)reportResponseEndToInspector:(NSData *)data
{
  if (_isRequestOpenInInspector.exchange(false)) {
    [RCTInspectorNetworkReporter maybeStoreResponseBody:_devToolsRequestId data:data base64Encoded:YES];
    if (_servedFromCache) {
      [RCTInspectorNetworkReporter reportServedFromCache:_devToolsRequestId];
    }
    [RCTInspectorNetworkReporter reportResponseEnd:_devToolsRequestId
                                 encodedDataLength:_servedFromCache ? 0 : (int)data.length];
  }
}

/**
 * Returns `NO` if the call that brought `requestToken` must be ignored: the task has ended, or it is not its token.
 */
- (BOOL)validateRequestToken:(id)requestToken
{
  id expectedToken;
  {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_atomicStatus == RCTNetworkTaskFinished) {
      return NO;
    }
    expectedToken = _requestToken;
    if (expectedToken == nil) {
      _requestToken = requestToken;
      return YES;
    }
  }

  if ([requestToken isEqual:expectedToken]) {
    return YES;
  }
  if (RCT_DEBUG) {
    RCTLogError(@"Unrecognized request token: %@ expected: %@", requestToken, expectedToken);
  }
  [self finishWithError:RCTErrorWithMessage(@"Invalid request token.")];
  return NO;
}

- (void)URLRequest:(id)requestToken didSendDataWithProgress:(int64_t)bytesSent
{
  if (![self validateRequestToken:requestToken]) {
    return;
  }

  RCTURLRequestProgressBlock uploadProgressBlock = self.uploadProgressBlock;
  if (uploadProgressBlock) {
    int64_t length = _request.HTTPBody.length;
    [self dispatchCallback:^{
      uploadProgressBlock(bytesSent, length);
    }];
  }
}

- (void)URLRequest:(id)requestToken didReceiveResponse:(NSURLResponse *)response
{
  if (![self validateRequestToken:requestToken]) {
    return;
  }

  RCTURLRequestResponseBlock responseBlock;
  {
    std::lock_guard<std::mutex> lock(_mutex);
    _response = response;
    responseBlock = _callbacks.response;
  }
  if (_isRequestOpenInInspector) {
    [RCTInspectorNetworkReporter reportResponseStart:_devToolsRequestId
                                            response:response
                                          statusCode:(int)RCTStatusCodeFromURLResponse(response)
                                             headers:RCTHeadersFromURLResponse(response)];
  }
  if (responseBlock) {
    [self dispatchCallback:^{
      responseBlock(response);
    }];
  }
}

- (void)URLRequest:(id)requestToken didReceiveData:(NSData *)data
{
  if (![self validateRequestToken:requestToken]) {
    return;
  }

  if (_isRequestOpenInInspector) {
    [RCTInspectorNetworkReporter reportDataReceived:_devToolsRequestId data:data];
  }

  int64_t length = 0;
  int64_t total = 0;
  RCTURLRequestIncrementalDataBlock incrementalDataBlock;
  RCTURLRequestProgressBlock downloadProgressBlock;
  NSError *error;

  {
    // NSData is not thread-safe and this method could be called from different threads as
    // RCTURLRequestHandlers does not provide any guarantee of which thread we are called on.
    std::lock_guard<std::mutex> lock(_mutex);
    if (_atomicStatus == RCTNetworkTaskFinished) {
      return;
    }
    if (!_data) {
      _data = [NSMutableData new];
    }
    @try {
      [_data appendData:data];
    } @catch (NSException *exception) {
      error = RCTErrorWithMessage(exception.reason ?: @"Request's received data too long.");
    }

    length = _data.length;
    total = _response.expectedContentLength;
    incrementalDataBlock = _callbacks.incrementalData;
    downloadProgressBlock = _callbacks.downloadProgress;
  }

  if (error) {
    [self finishWithError:error];
    return;
  }

  if (incrementalDataBlock) {
    [self dispatchCallback:^{
      incrementalDataBlock(data, length, total);
    }];
  }
  if (downloadProgressBlock) {
    [self dispatchCallback:^{
      downloadProgressBlock(length, total);
    }];
  }
}

- (void)URLRequestWasServedFromCache:(id)requestToken
{
  if ([self validateRequestToken:requestToken]) {
    _servedFromCache = true;
  }
}

- (void)URLRequest:(id)requestToken didCompleteWithError:(NSError *)error
{
  if (![self validateRequestToken:requestToken]) {
    return;
  }

  auto finished = [self finish];
  if (!finished) {
    return;
  }

  NSData *data = finished->data;
  if (error) {
    [self reportRequestFailedToInspector:NO];
  } else {
    [self reportResponseEndToInspector:data];
  }
  if (RCTURLRequestCompletionBlock completionBlock = finished->callbacks.completion) {
    NSURLResponse *response = finished->response;
    [self dispatchCallback:^{
      completionBlock(response, data, error);
    }];
  }
}

@end
