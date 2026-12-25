/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTWebSocketModule.h>

#import <objc/runtime.h>

#import <FBReactNativeSpec/FBReactNativeSpec.h>
#import <React/RCTAssert.h>
#import <React/RCTConvert.h>
#import <React/RCTUtils.h>
#import <SocketRocket/SRWebSocket.h>

#import "CoreModulesPlugins.h"
#import "RCTInspectorWebSocketReporter.h"
#import "RCTURLSessionWebSocket.h"

@interface SRWebSocket (React)

/**
 * The CDP request ID used to report this connection's events to the modern
 * debugger server, via `RCTInspectorWebSocketReporter`.
 */
@property (nonatomic, copy) NSString *inspectorRequestId;

@end

@implementation SRWebSocket (React)

- (NSNumber *)reactTag
{
  return objc_getAssociatedObject(self, _cmd);
}

- (void)setReactTag:(NSNumber *)reactTag
{
  objc_setAssociatedObject(self, @selector(reactTag), reactTag, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

- (NSString *)inspectorRequestId
{
  return objc_getAssociatedObject(self, _cmd);
}

- (void)setInspectorRequestId:(NSString *)inspectorRequestId
{
  objc_setAssociatedObject(self, @selector(inspectorRequestId), inspectorRequestId, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

@end

@interface RCTWebSocketModule () <SRWebSocketDelegate, NativeWebSocketModuleSpec>

@end

static SRWebSocketProvider srWebSocketProvider;

void RCTSetCustomSRWebSocketProvider(SRWebSocketProvider provider)
{
  srWebSocketProvider = provider;
}

@implementation RCTWebSocketModule {
  NSMutableDictionary<NSNumber *, SRWebSocket *> *_sockets;
  NSMutableDictionary<NSNumber *, id<RCTWebSocketContentHandler>> *_contentHandlers;
}

RCT_EXPORT_MODULE()

- (dispatch_queue_t)methodQueue
{
  return dispatch_get_main_queue();
}

- (NSArray *)supportedEvents
{
  return @[ @"websocketMessage", @"websocketOpen", @"websocketFailed", @"websocketClosed" ];
}

- (void)invalidate
{
  [super invalidate];

  _contentHandlers = nil;
  for (SRWebSocket *socket in _sockets.allValues) {
    socket.delegate = nil;
    [socket close];
  }
}

- (void)connect:(NSString *)urlString
      protocols:(NSArray *)protocols
        options:(JS::NativeWebSocketModule::SpecConnectOptions &)options
       socketID:(double)socketID
{
  NSURL *URL = [RCTConvert NSURL:urlString];
  if (URL == nil || URL.absoluteString.length == 0u) {
    RCTAssert(NO, @"RCTWebSocketModule: Invalid WebSocket URL passed to connect");
    [self sendEventWithName:@"websocketFailed" body:@{@"message" : @"Invalid WebSocket URL", @"id" : @(socketID)}];
    return;
  }

  NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:URL];

  // We load cookies from sharedHTTPCookieStorage (shared with XHR and
  // fetch). To get secure cookies for wss URLs, replace wss with https
  // in the URL.
  NSURLComponents *components = [NSURLComponents componentsWithURL:URL resolvingAgainstBaseURL:true];
  if ([components.scheme.lowercaseString isEqualToString:@"wss"]) {
    components.scheme = @"https";
  }

  // Load and set the cookie header.
  if (components != nil && components.URL != nil) {
    NSArray<NSHTTPCookie *> *cookies = [[NSHTTPCookieStorage sharedHTTPCookieStorage] cookiesForURL:components.URL];
    request.allHTTPHeaderFields = [NSHTTPCookie requestHeaderFieldsWithCookies:cookies];
  } else {
    RCTLogError(@"RCTWebSocketModule: Invalid URL components - components or components.URL is nil");
  }

  // Load supplied headers
  if ([options.headers() isKindOfClass:NSDictionary.class]) {
    NSDictionary *headers = (NSDictionary *)options.headers();
    [headers enumerateKeysAndObjectsUsingBlock:^(id key, id value, BOOL *stop) {
      NSString *headerKey = [RCTConvert NSString:key];
      NSString *headerValue = [RCTConvert NSString:value];

      if (headerKey == nil || headerValue == nil) {
        RCTLogError(
            @"RCTWebSocketModule: Invalid header key and/or value types. "
             "Expected NSString for both, got key of type %@ and value of type %@.",
            NSStringFromClass([key class]),
            NSStringFromClass([value class]));
      }

      if (headerKey == nil) {
        return;
      }

      [request addValue:headerValue == nil ? @"" : headerValue forHTTPHeaderField:headerKey];
    }];
  }

  SRWebSocket *webSocket;
  if (srWebSocketProvider != nullptr) {
    webSocket = srWebSocketProvider(request);
  }
  if (webSocket == nil) {
    // wss:// goes through URLSession, which negotiates TLS 1.3 (and, from iOS 26, the
    // post-quantum X25519MLKEM768 key exchange). SocketRocket's CFStream TLS stops at 1.2.
    Class socketClass =
        [URL.scheme.lowercaseString isEqualToString:@"wss"] ? RCTURLSessionWebSocket.class : SRWebSocket.class;
    webSocket = [[socketClass alloc] initWithURLRequest:request protocols:protocols];
  }
  [webSocket setDelegateDispatchQueue:[self methodQueue]];
  webSocket.delegate = self;
  webSocket.reactTag = @(socketID);
  // Prefer the DevTools request ID created by the JS caller, which carries the
  // request initiator stack trace for CDP reporting.
  NSString *devToolsRequestId = options.unstable_devToolsRequestId();
  webSocket.inspectorRequestId = devToolsRequestId.length > 0 ? devToolsRequestId : [[NSUUID UUID] UUIDString];
  if (!_sockets) {
    _sockets = [NSMutableDictionary new];
  }
  _sockets[@(socketID)] = webSocket;

  [RCTInspectorWebSocketReporter reportWebSocketCreated:webSocket.inspectorRequestId url:URL];
  [RCTInspectorWebSocketReporter reportWillSendHandshakeRequest:webSocket.inspectorRequestId request:request];

  [webSocket open];
}

- (void)send:(NSString *)message forSocketID:(double)socketID
{
  SRWebSocket *webSocket = _sockets[@(socketID)];
  [RCTInspectorWebSocketReporter reportMessageSent:webSocket.inspectorRequestId message:message];
  [webSocket sendString:message error:nil];
}

- (void)sendBinary:(NSString *)base64String forSocketID:(double)socketID
{
  [self sendData:[[NSData alloc] initWithBase64EncodedString:base64String options:0] forSocketID:@(socketID)];
}

- (void)sendData:(NSData *)data forSocketID:(NSNumber *__nonnull)socketID
{
  SRWebSocket *webSocket = _sockets[socketID];
  [RCTInspectorWebSocketReporter reportMessageSent:webSocket.inspectorRequestId message:data];
  [webSocket sendData:data error:nil];
}

- (void)ping:(double)socketID
{
  [_sockets[@(socketID)] sendPing:nil error:nil];
}

- (void)close:(double)code reason:(NSString *)reason socketID:(double)socketID
{
  [_sockets[@(socketID)] closeWithCode:code reason:reason];
  [_sockets removeObjectForKey:@(socketID)];
}

- (void)setContentHandler:(id<RCTWebSocketContentHandler>)handler forSocketID:(NSString *)socketID
{
  if (!_contentHandlers) {
    _contentHandlers = [NSMutableDictionary new];
  }
  _contentHandlers[socketID] = handler;
}

#pragma mark - RCTSRWebSocketDelegate methods

- (void)webSocket:(SRWebSocket *)webSocket didReceiveMessage:(id)message
{
  NSString *type;

  NSNumber *socketID = [webSocket reactTag];
  if (!socketID) {
    return;
  }
  [RCTInspectorWebSocketReporter reportMessageReceived:webSocket.inspectorRequestId message:message];
  id contentHandler = _contentHandlers[socketID];
  if (contentHandler) {
    message = [contentHandler processWebsocketMessage:message forSocketID:socketID withType:&type];
  } else {
    if ([message isKindOfClass:[NSData class]]) {
      type = @"binary";
      message = [message base64EncodedStringWithOptions:0];
    } else {
      type = @"text";
    }
  }

  [self sendEventWithName:@"websocketMessage" body:@{@"data" : message, @"type" : type, @"id" : socketID}];
}

- (void)webSocketDidOpen:(SRWebSocket *)webSocket
{
  NSNumber *socketID = [webSocket reactTag];
  if (!socketID) {
    return;
  }
  [RCTInspectorWebSocketReporter reportHandshakeResponseReceived:webSocket.inspectorRequestId
                                                     httpMessage:webSocket.receivedHTTPHeaders];
  [self sendEventWithName:@"websocketOpen"
                     body:@{@"id" : socketID, @"protocol" : webSocket.protocol ? webSocket.protocol : @""}];
}

- (void)webSocket:(SRWebSocket *)webSocket didFailWithError:(NSError *)error
{
  NSNumber *socketID = [webSocket reactTag];
  if (!socketID) {
    return;
  }
  [RCTInspectorWebSocketReporter reportWebSocketClosed:webSocket.inspectorRequestId];
  _contentHandlers[socketID] = nil;
  _sockets[socketID] = nil;
  NSDictionary *body =
      @{@"message" : error.localizedDescription ?: @"Undefined, error is nil", @"id" : socketID ?: @(-1)};
  [self sendEventWithName:@"websocketFailed" body:body];
}

- (void)webSocket:(SRWebSocket *)webSocket
    didCloseWithCode:(NSInteger)code
              reason:(NSString *)reason
            wasClean:(BOOL)wasClean
{
  NSNumber *socketID = [webSocket reactTag];
  if (!socketID) {
    return;
  }
  [RCTInspectorWebSocketReporter reportWebSocketClosed:webSocket.inspectorRequestId];
  _contentHandlers[socketID] = nil;
  _sockets[socketID] = nil;
  [self sendEventWithName:@"websocketClosed"
                     body:@{
                       @"code" : @(code),
                       @"reason" : RCTNullIfNil(reason),
                       @"clean" : @(wasClean),
                       @"id" : socketID
                     }];
}

- (std::shared_ptr<facebook::react::TurboModule>)getTurboModule:
    (const facebook::react::ObjCTurboModule::InitParams &)params
{
  return std::make_shared<facebook::react::NativeWebSocketModuleSpecJSI>(params);
}

@end

@implementation RCTBridgeProxy (RCTWebSocketModule)

- (RCTWebSocketModule *)webSocketModule
{
  return [self moduleForClass:[RCTWebSocketModule class]];
}

@end

Class RCTWebSocketModuleCls(void)
{
  return RCTWebSocketModule.class;
}
