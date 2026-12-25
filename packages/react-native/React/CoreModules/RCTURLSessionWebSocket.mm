/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTURLSessionWebSocket.h"

// The handshake response as SocketRocket exposes it, for the DevTools reporter.
static CFHTTPMessageRef RCTCreateHandshakeResponse(NSURLResponse *response)
{
  if (![response isKindOfClass:NSHTTPURLResponse.class]) {
    return NULL;
  }
  NSHTTPURLResponse *http = (NSHTTPURLResponse *)response;
  NSMutableString *head = [NSMutableString stringWithFormat:@"HTTP/1.1 %ld %@\r\n",
                                                            (long)http.statusCode,
                                                            [NSHTTPURLResponse localizedStringForStatusCode:http.statusCode]];
  [http.allHeaderFields enumerateKeysAndObjectsUsingBlock:^(id name, id value, BOOL *stop) {
    [head appendFormat:@"%@: %@\r\n", name, value];
  }];
  [head appendString:@"\r\n"];
  NSData *bytes = [head dataUsingEncoding:NSUTF8StringEncoding];
  CFHTTPMessageRef message = CFHTTPMessageCreateEmpty(kCFAllocatorDefault, false);
  CFHTTPMessageAppendBytes(message, (const UInt8 *)bytes.bytes, (CFIndex)bytes.length);
  return message;
}

@implementation RCTURLSessionWebSocket {
  NSMutableURLRequest *_request;
  NSURLSessionWebSocketTask *_task;
  // Read and written on the delegate queue, which is also where RCTWebSocketModule calls in.
  SRReadyState _state;
  NSString *_protocol;
  CFHTTPMessageRef _handshakeResponse;
  BOOL _closeRequested;
  NSInteger _closeCode;
  NSString *_closeReason;
}

- (instancetype)initWithURLRequest:(NSURLRequest *)request
                         protocols:(NSArray<NSString *> *)protocols
                    securityPolicy:(SRSecurityPolicy *)securityPolicy
{
  if ((self = [super initWithURLRequest:request protocols:protocols securityPolicy:securityPolicy])) {
    _request = [request mutableCopy];
    if (protocols.count > 0) {
      [_request setValue:[protocols componentsJoinedByString:@", "] forHTTPHeaderField:@"Sec-WebSocket-Protocol"];
    }
    _state = SR_CONNECTING;
  }
  return self;
}

- (void)dealloc
{
  if (_handshakeResponse != NULL) {
    CFRelease(_handshakeResponse);
  }
}

- (SRReadyState)readyState
{
  return _state;
}

- (NSString *)protocol
{
  return _protocol;
}

- (CFHTTPMessageRef)receivedHTTPHeaders
{
  return _handshakeResponse;
}

- (void)open
{
  NSURLSessionConfiguration *configuration = NSURLSessionConfiguration.defaultSessionConfiguration;
  // RCTWebSocketModule already puts the shared cookies in the request, as it does for SocketRocket.
  configuration.HTTPShouldSetCookies = NO;
  configuration.HTTPCookieStorage = nil;
  NSURLSession *session = [NSURLSession sessionWithConfiguration:configuration delegate:self delegateQueue:nil];
  _task = [session webSocketTaskWithRequest:_request];
  // URLSession refuses messages over 1 MiB by default; SocketRocket has no such limit.
  _task.maximumMessageSize = NSIntegerMax;
  [_task resume];
  // The session holds its delegate (self) until the task ends, then lets go.
  [session finishTasksAndInvalidate];
}

- (void)close
{
  [self closeWithCode:SRStatusCodeNormal reason:nil];
}

- (void)closeWithCode:(NSInteger)code reason:(NSString *)reason
{
  if (_state == SR_CLOSING || _state == SR_CLOSED) {
    return;
  }
  _state = SR_CLOSING;
  _closeRequested = YES;
  _closeCode = code;
  _closeReason = reason;
  [_task cancelWithCloseCode:(NSURLSessionWebSocketCloseCode)code reason:[reason dataUsingEncoding:NSUTF8StringEncoding]];
}

- (BOOL)sendString:(NSString *)string error:(NSError **)error
{
  return [self sendMessage:[[NSURLSessionWebSocketMessage alloc] initWithString:string] error:error];
}

- (BOOL)sendData:(NSData *)data error:(NSError **)error
{
  return [self sendMessage:[[NSURLSessionWebSocketMessage alloc] initWithData:data ?: [NSData data]] error:error];
}

- (BOOL)sendDataNoCopy:(NSData *)data error:(NSError **)error
{
  return [self sendData:data error:error];
}

- (BOOL)sendPing:(NSData *)data error:(NSError **)error
{
  if (![self isOpen:error]) {
    return NO;
  }
  [_task sendPingWithPongReceiveHandler:^(NSError *pongError){
  }];
  return YES;
}

#pragma mark - Private

- (BOOL)sendMessage:(NSURLSessionWebSocketMessage *)message error:(NSError **)error
{
  if (![self isOpen:error]) {
    return NO;
  }
  // A failed send also ends the task, which reports the error through didCompleteWithError.
  [_task sendMessage:message
      completionHandler:^(NSError *sendError){
      }];
  return YES;
}

- (BOOL)isOpen:(NSError **)error
{
  if (_state == SR_OPEN) {
    return YES;
  }
  if (error != NULL) {
    *error = [NSError errorWithDomain:SRWebSocketErrorDomain
                                 code:2134
                             userInfo:@{NSLocalizedDescriptionKey : @"Invalid State: Cannot call send: until connection is open"}];
  }
  return NO;
}

- (void)onDelegateQueue:(dispatch_block_t)block
{
  NSOperationQueue *operationQueue = self.delegateOperationQueue;
  if (operationQueue != nil) {
    [operationQueue addOperationWithBlock:block];
  } else {
    dispatch_async(self.delegateDispatchQueue ?: dispatch_get_main_queue(), block);
  }
}

- (void)receiveNextMessage
{
  [_task receiveMessageWithCompletionHandler:^(NSURLSessionWebSocketMessage *message, NSError *error) {
    if (message == nil) {
      return; // The task has ended; didCompleteWithError says how.
    }
    id payload = message.type == NSURLSessionWebSocketMessageTypeString ? message.string : message.data;
    [self onDelegateQueue:^{
      id<SRWebSocketDelegate> delegate = self.delegate;
      if ((self->_state == SR_OPEN || self->_state == SR_CLOSING) &&
          [delegate respondsToSelector:@selector(webSocket:didReceiveMessage:)]) {
        [delegate webSocket:self didReceiveMessage:payload];
      }
    }];
    [self receiveNextMessage];
  }];
}

- (void)finishWithCode:(NSInteger)code reason:(NSString *)reason wasClean:(BOOL)wasClean
{
  if (_state == SR_CLOSED) {
    return;
  }
  _state = SR_CLOSED;
  id<SRWebSocketDelegate> delegate = self.delegate;
  if ([delegate respondsToSelector:@selector(webSocket:didCloseWithCode:reason:wasClean:)]) {
    [delegate webSocket:self didCloseWithCode:code reason:reason wasClean:wasClean];
  }
}

- (void)failWithError:(NSError *)error
{
  if (_state == SR_CLOSED) {
    return;
  }
  _state = SR_CLOSED;
  id<SRWebSocketDelegate> delegate = self.delegate;
  if ([delegate respondsToSelector:@selector(webSocket:didFailWithError:)]) {
    [delegate webSocket:self didFailWithError:error];
  }
}

#pragma mark - NSURLSessionWebSocketDelegate

- (void)URLSession:(NSURLSession *)session
          webSocketTask:(NSURLSessionWebSocketTask *)webSocketTask
    didOpenWithProtocol:(NSString *)protocol
{
  CFHTTPMessageRef handshakeResponse = RCTCreateHandshakeResponse(webSocketTask.response);
  [self onDelegateQueue:^{
    if (self->_state != SR_CONNECTING) {
      if (handshakeResponse != NULL) {
        CFRelease(handshakeResponse);
      }
      return;
    }
    self->_handshakeResponse = handshakeResponse;
    self->_protocol = protocol;
    self->_state = SR_OPEN;
    id<SRWebSocketDelegate> delegate = self.delegate;
    if ([delegate respondsToSelector:@selector(webSocketDidOpen:)]) {
      [delegate webSocketDidOpen:self];
    }
  }];
  [self receiveNextMessage];
}

- (void)URLSession:(NSURLSession *)session
       webSocketTask:(NSURLSessionWebSocketTask *)webSocketTask
    didCloseWithCode:(NSURLSessionWebSocketCloseCode)closeCode
              reason:(NSData *)reason
{
  NSString *reasonText = reason.length > 0 ? [[NSString alloc] initWithData:reason encoding:NSUTF8StringEncoding] : nil;
  [self onDelegateQueue:^{
    [self finishWithCode:closeCode reason:reasonText wasClean:YES];
  }];
}

- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task didCompleteWithError:(NSError *)error
{
  [self onDelegateQueue:^{
    if (self->_closeRequested) {
      [self finishWithCode:self->_closeCode reason:self->_closeReason wasClean:YES];
    } else if (error != nil) {
      [self failWithError:error];
    } else {
      [self finishWithCode:((NSURLSessionWebSocketTask *)task).closeCode reason:nil wasClean:YES];
    }
  }];
}

@end
