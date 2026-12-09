/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTInvalidating.h>
#import <React/RCTURLRequestHandler.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSURLSessionConfiguration *_Nullable (^NSURLSessionConfigurationProvider)(void);
/**
 *  The block provided via this function will provide the NSURLSessionConfiguration for all HTTP requests made by the
 * app.
 */
RCT_EXTERN void RCTSetCustomNSURLSessionConfigurationProvider(NSURLSessionConfigurationProvider _Nullable /*provider*/);

typedef NSURLRequest *_Nullable (^RCTHTTPRequestInterceptor)(NSURLRequest *request);
/**
 * The block provided via this function can inspect/modify HTTP requests before
 * they are sent. Return a modified request to override, or nil to use the
 * original request unchanged.
 */
RCT_EXTERN void RCTSetCustomHTTPRequestInterceptor(RCTHTTPRequestInterceptor _Nullable /*interceptor*/);

/**
 * The URL cache of HTTP requests made through RCTHTTPRequestHandler. It's NSURLCache.sharedURLCache unless the
 * networkDiskCacheMegabytesIOS feature flag gives React Native a larger disk cache. In that case, an app that clears
 * cached responses (for example on logout) should also call removeAllCachedResponses on this cache. Call it after
 * feature flags are set up: the flag is read once.
 */
RCT_EXTERN NSURLCache *RCTHTTPURLCache(void);

/**
 * Used by RCTHTTPURLCache and exposed for tests; apps don't need to call it.
 * Returns a cache with `diskCapacity` bytes of disk at `directoryURL`, and the memory capacity of `sharedCache`.
 * Returns `sharedCache` when `diskCapacity` is 0, or when `sharedCache` has no disk or at least `diskCapacity` of it.
 */
RCT_EXTERN NSURLCache *RCTCreateHTTPURLCache(NSURLCache *sharedCache, NSUInteger diskCapacity, NSURL *directoryURL);

/**
 * This is the default RCTURLRequestHandler implementation for HTTP requests.
 */
@interface RCTHTTPRequestHandler : NSObject <RCTURLRequestHandler, RCTInvalidating>

@end

NS_ASSUME_NONNULL_END
