/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <SocketRocket/SRWebSocket.h>

NS_ASSUME_NONNULL_BEGIN

/**
 * An `SRWebSocket` whose connection is an `NSURLSessionWebSocketTask`.
 *
 * SocketRocket runs TLS on CFStream, which never negotiates TLS 1.3, so it
 * cannot reach a server that accepts only TLS 1.3, and cannot use the
 * post-quantum key exchange (X25519MLKEM768) that URLSession offers by default
 * from iOS 26. This class keeps SocketRocket's interface and delegate callbacks,
 * so `RCTWebSocketModule` drives it exactly as it drives `SRWebSocket`.
 */
@interface RCTURLSessionWebSocket : SRWebSocket <NSURLSessionWebSocketDelegate>
@end

NS_ASSUME_NONNULL_END
