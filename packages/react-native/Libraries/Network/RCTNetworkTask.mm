/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <atomic>
#import <mutex>

#import <React/RCTLog.h>
#import <React/RCTNetworkTask.h>
#import <React/RCTUtils.h>

#import "RCTInspectorNetworkReporter.h"
#import "RCTNetworkConversions.h"

@implementation RCTNetworkTask {
  NSMutableData *_data;
  id<RCTURLRequestHandler> _handler;
  dispatch_queue_t _callbackQueue;
  std::mutex _mutex;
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

- (void)invalidate
{
  _selfReference = nil;
  _completionBlock = nil;
  _downloadProgressBlock = nil;
  _incrementalDataBlock = nil;
  _responseBlock = nil;
  _uploadProgressBlock = nil;
  _requestToken = nil;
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

  if (_requestToken == nil) {
    if (_reportsToInspector) {
      _isRequestOpenInInspector = true;
      [RCTInspectorNetworkReporter reportRequestStart:_devToolsRequestId request:_request encodedDataLength:0];
      [RCTInspectorNetworkReporter reportConnectionTiming:_devToolsRequestId request:_request];
    }
    id token = [_handler sendRequest:_request withDelegate:self];
    if ([self validateRequestToken:token]) {
      _selfReference = self;
      _atomicStatus = RCTNetworkTaskInProgress;
    }
  }
}

- (void)cancel
{
  if (_atomicStatus.exchange(RCTNetworkTaskFinished) == RCTNetworkTaskFinished) {
    return;
  }

  id token = _requestToken;
  if (token && [_handler respondsToSelector:@selector(cancelRequest:)]) {
    [_handler cancelRequest:token];
  }
  [self reportRequestFailedToInspector:YES];
  [self invalidate];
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

- (BOOL)validateRequestToken:(id)requestToken
{
  BOOL valid = YES;
  if (_requestToken == nil) {
    _requestToken = requestToken;
  } else if (![requestToken isEqual:_requestToken]) {
    if (RCT_DEBUG) {
      RCTLogError(@"Unrecognized request token: %@ expected: %@", requestToken, _requestToken);
    }
    valid = NO;
  }

  if (!valid) {
    _atomicStatus = RCTNetworkTaskFinished;
    [self reportRequestFailedToInspector:NO];
    if (_completionBlock) {
      RCTURLRequestCompletionBlock completionBlock = _completionBlock;
      [self dispatchCallback:^{
        completionBlock(self->_response, nil, RCTErrorWithMessage(@"Invalid request token."));
      }];
    }
    [self invalidate];
  }
  return valid;
}

- (void)URLRequest:(id)requestToken didSendDataWithProgress:(int64_t)bytesSent
{
  if (![self validateRequestToken:requestToken]) {
    return;
  }

  if (_uploadProgressBlock) {
    RCTURLRequestProgressBlock uploadProgressBlock = _uploadProgressBlock;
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

  _response = response;
  if (_isRequestOpenInInspector) {
    [RCTInspectorNetworkReporter reportResponseStart:_devToolsRequestId
                                            response:response
                                          statusCode:(int)RCTStatusCodeFromURLResponse(response)
                                             headers:RCTHeadersFromURLResponse(response)];
  }
  if (_responseBlock) {
    RCTURLRequestResponseBlock responseBlock = _responseBlock;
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

  {
    // NSData is not thread-safe and this method could be called from different threads as
    // RCTURLRequestHandlers does not provide any guarantee of which thread we are called on.
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_data) {
      _data = [NSMutableData new];
    }
    @try {
      [_data appendData:data];
    } @catch (NSException *exception) {
      _atomicStatus = RCTNetworkTaskFinished;
      [self reportRequestFailedToInspector:NO];
      if (_completionBlock) {
        RCTURLRequestCompletionBlock completionBlock = _completionBlock;
        [self dispatchCallback:^{
          completionBlock(
              self->_response, nil, RCTErrorWithMessage(exception.reason ?: @"Request's received data too long."));
        }];
      }
      [self invalidate];
      return;
    }

    length = _data.length;
  }

  int64_t total = _response.expectedContentLength;

  if (_incrementalDataBlock) {
    RCTURLRequestIncrementalDataBlock incrementalDataBlock = _incrementalDataBlock;
    [self dispatchCallback:^{
      incrementalDataBlock(data, length, total);
    }];
  }
  if (_downloadProgressBlock) {
    RCTURLRequestProgressBlock downloadProgressBlock = _downloadProgressBlock;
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

  _atomicStatus = RCTNetworkTaskFinished;
  NSData *dataCopy = nil;
  {
    std::lock_guard<std::mutex> lock(self->_mutex);
    dataCopy = _data;
    _data = nil;
  }
  if (error) {
    [self reportRequestFailedToInspector:NO];
  } else {
    [self reportResponseEndToInspector:dataCopy];
  }
  if (_completionBlock) {
    RCTURLRequestCompletionBlock completionBlock = _completionBlock;
    [self dispatchCallback:^{
      completionBlock(self->_response, dataCopy, error);
    }];
  }
  [self invalidate];
}

@end
