/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTReconnectingWebSocket.h>

#import <React/RCTConvert.h>
#import <React/RCTDefines.h>
#import <React/RCTDevSupportHttpHeaders.h>

#import <SocketRocket/SRWebSocket.h>

#if RCT_DEV // Only supported in dev mode

static const NSTimeInterval RCTReconnectDelay = 2.0;

@interface RCTReconnectingWebSocket () <SRWebSocketDelegate>
@end

@implementation RCTReconnectingWebSocket {
  NSURL *_url;
  SRWebSocket *_socket;
  BOOL _stopped;
  BOOL _reconnectPending;
  BOOL _hasOpened;
  uint64_t _reconnectToken;
}

- (instancetype)initWithURL:(NSURL *)url queue:(dispatch_queue_t)queue
{
  if (self = [super init]) {
    _url = url;
    _delegateDispatchQueue = queue;
  }
  return self;
}

- (instancetype)initWithURL:(NSURL *)url
{
  return [self initWithURL:url queue:dispatch_get_main_queue()];
}

- (void)send:(id)data
{
  SRWebSocket *socket = nil;
  @synchronized(self) {
    socket = _socket;
  }
  // SRWebSocket's sendData: calls -bytes, which NSString does not implement.
  if ([data isKindOfClass:[NSString class]]) {
    [socket sendString:data error:nil];
  } else {
    [socket sendData:data error:nil];
  }
}

- (void)connectWithExpectedToken:(uint64_t)expectedToken isReconnect:(BOOL)isReconnect
{
  SRWebSocket *socketToClose = nil;
  SRWebSocket *socket = nil;

  @synchronized(self) {
    if (isReconnect) {
      if (_stopped || !_reconnectPending || _reconnectToken != expectedToken) {
        return;
      }
    } else {
      _stopped = NO;
      _hasOpened = NO;
      _reconnectToken++;
    }
    _reconnectPending = NO;

    socketToClose = _socket;
    _socket.delegate = nil;
    _socket = nil;

    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:_url];
    [[RCTDevSupportHttpHeaders sharedInstance] applyHeadersToRequest:request];
    socket = [[SRWebSocket alloc] initWithURLRequest:request];
    socket.delegate = self;
    [socket setDelegateDispatchQueue:_delegateDispatchQueue];
    _socket = socket;
    [socket open];
  }

  [socketToClose closeWithCode:1000 reason:@"Invalidated"];
}

- (void)start
{
  [self connectWithExpectedToken:0 isReconnect:NO];
}

- (void)stop
{
  SRWebSocket *socketToClose = nil;
  @synchronized(self) {
    _stopped = YES;
    _reconnectPending = NO;
    _hasOpened = NO;
    _reconnectToken++;
    socketToClose = _socket;
    _socket.delegate = nil;
    _socket = nil;
  }
  [socketToClose closeWithCode:1000 reason:@"Invalidated"];
}

- (void)reconnect
{
  uint64_t token = 0;
  @synchronized(self) {
    if (_stopped || _reconnectPending || _socket != nil) {
      return;
    }
    _reconnectPending = YES;
    token = ++_reconnectToken;
  }

  __weak __typeof(self) weakSelf = self;
  dispatch_after(
      dispatch_time(DISPATCH_TIME_NOW, (int64_t)(RCTReconnectDelay * NSEC_PER_SEC)),
      dispatch_get_main_queue(),
      ^{
        [weakSelf connectWithExpectedToken:token isReconnect:YES];
      });
}

- (void)webSocketDidOpen:(SRWebSocket *)webSocket
{
  @synchronized(self) {
    if (webSocket != _socket) {
      return;
    }
    _hasOpened = YES;
  }
  [_delegate reconnectingWebSocketDidOpen:self];
}

- (void)webSocket:(SRWebSocket *)webSocket didReceiveMessage:(id)message
{
  @synchronized(self) {
    if (webSocket != _socket) {
      return;
    }
  }
  [_delegate reconnectingWebSocket:self didReceiveMessage:message];
}

- (void)webSocket:(SRWebSocket *)webSocket didFailWithError:(NSError *)error
{
  BOOL shouldReconnect = NO;
  @synchronized(self) {
    if (webSocket != _socket) {
      return;
    }
    _socket.delegate = nil;
    _socket = nil;
    shouldReconnect = _hasOpened || [error code] != ECONNREFUSED;
  }
  [_delegate reconnectingWebSocketDidClose:self];
  if (shouldReconnect) {
    [self reconnect];
  }
}

- (void)webSocket:(SRWebSocket *)webSocket
    didCloseWithCode:(NSInteger)code
              reason:(NSString *)reason
            wasClean:(BOOL)wasClean
{
  @synchronized(self) {
    if (webSocket != _socket) {
      return;
    }
    _socket.delegate = nil;
    _socket = nil;
  }
  [_delegate reconnectingWebSocketDidClose:self];
  [self reconnect];
}

@end

#endif
