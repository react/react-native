/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <React/RCTBridgeModule.h>
#import <React/RCTImageLoader.h>
#import <React/RCTNetworking.h>
#import <React/RCTURLRequestHandler.h>

unsigned char blackGIF[] = {0x47, 0x49, 0x46, 0x38, 0x39, 0x61, 0x01, 0x00, 0x01, 0x00, 0x80, 0x00,
                            0x00, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0x2c, 0x00, 0x00, 0x00, 0x00,
                            0x01, 0x00, 0x01, 0x00, 0x00, 0x02, 0x02, 0x44, 0x01, 0x00, 0x3b};

@interface RCTImageLoaderTestsImageCache : NSObject <RCTImageCache>

@property (nonatomic, strong) UIImage *image;
@property (nonatomic, copy) NSString *URLString;
@property (nonatomic, assign) CGSize requestedSize;
@property (nonatomic, assign) BOOL didMissRequestedSize;
@property (nonatomic, assign) BOOL didHitOriginalSize;

@end

@implementation RCTImageLoaderTestsImageCache

- (UIImage *)imageForUrl:(NSString *)url size:(CGSize)size scale:(CGFloat)scale resizeMode:(RCTResizeMode)resizeMode
{
  if (![url isEqualToString:self.URLString] || scale != 1 || resizeMode != RCTResizeModeStretch) {
    return nil;
  }
  if (CGSizeEqualToSize(size, self.requestedSize)) {
    self.didMissRequestedSize = YES;
    return nil;
  }
  if (CGSizeEqualToSize(size, CGSizeZero)) {
    self.didHitOriginalSize = YES;
    return self.image;
  }
  return nil;
}

- (void)addImageToCache:(__unused UIImage *)image
                    URL:(__unused NSString *)url
                   size:(__unused CGSize)size
                  scale:(__unused CGFloat)scale
             resizeMode:(__unused RCTResizeMode)resizeMode
               response:(__unused NSURLResponse *)response
{
}

@end

@interface RCTImageLoaderCacheTests : XCTestCase

@end

@implementation RCTImageLoaderCacheTests

- (void)testCachedImagePreservesNaturalSizeWhenNotClipped
{
  CGSize imageSize = CGSizeMake(200, 100);
  UIGraphicsBeginImageContextWithOptions(imageSize, YES, 1);
  UIImage *image = UIGraphicsGetImageFromCurrentImageContext();
  UIGraphicsEndImageContext();

  RCTImageLoaderTestsImageCache *imageCache = [RCTImageLoaderTestsImageCache new];
  imageCache.image = image;
  imageCache.URLString = @"https://reactnative.dev/img/opengraph.png";
  imageCache.requestedSize = CGSizeMake(100, 100);

  NS_VALID_UNTIL_END_OF_SCOPE RCTImageLoader *imageLoader = [[RCTImageLoader alloc] initWithRedirectDelegate:nil
      loadersProvider:^NSArray<id<RCTImageURLLoader>> *(__unused RCTModuleRegistry *moduleRegistry) {
        return @[];
      }
      decodersProvider:^NSArray<id<RCTImageDataDecoder>> *(__unused RCTModuleRegistry *moduleRegistry) {
        return @[];
      }];
  [imageLoader setImageCache:imageCache];

  XCTestExpectation *expectation = [self expectationWithDescription:@"Image loaded from cache"];
  NSURLRequest *request = [NSURLRequest requestWithURL:[NSURL URLWithString:imageCache.URLString]];
  [imageLoader loadImageWithURLRequest:request
                                  size:imageCache.requestedSize
                                 scale:1
                               clipped:NO
                            resizeMode:RCTResizeModeStretch
                         progressBlock:nil
                      partialLoadBlock:nil
                       completionBlock:^(NSError *error, UIImage *loadedImage) {
                         XCTAssertNil(error);
                         XCTAssertEqualObjects(loadedImage, image);
                         [expectation fulfill];
                       }];
  [self waitForExpectations:@[ expectation ] timeout:1];
  XCTAssertTrue(imageCache.didMissRequestedSize);
  XCTAssertTrue(imageCache.didHitOriginalSize);
}

@end

// Records the requests it is asked to send and never completes them.
@interface RCTImageLoaderTestsStalledHandler : NSObject

@property (nonatomic, readonly) NSMutableArray<NSURL *> *startedURLs;

@end

@implementation RCTImageLoaderTestsStalledHandler {
  // RCTNetworkTask only holds its token weakly, and a task without a token gives up its slot.
  NSMutableArray<NSUUID *> *_tokens;
}

- (instancetype)init
{
  if (self = [super init]) {
    _startedURLs = [NSMutableArray new];
    _tokens = [NSMutableArray new];
  }
  return self;
}

- (BOOL)canHandleRequest:(__unused NSURLRequest *)request
{
  return YES;
}

- (id)sendRequest:(NSURLRequest *)request withDelegate:(__unused id<RCTURLRequestDelegate>)delegate
{
  NSUUID *token = [NSUUID UUID];
  @synchronized(self) {
    [_startedURLs addObject:request.URL];
    [_tokens addObject:token];
  }
  return token;
}

@end

@interface RCTImageLoaderTestsModuleRegistry : RCTModuleRegistry

@property (nonatomic, strong) RCTNetworking *networking;

@end

@implementation RCTImageLoaderTestsModuleRegistry

- (id)moduleForName:(const char *)moduleName
{
  return strcmp(moduleName, "Networking") == 0 ? _networking : nil;
}

@end

@interface RCTImageLoaderQueueTests : XCTestCase

@end

@implementation RCTImageLoaderQueueTests

// Queues requests that never complete, with maxConcurrentLoadingTasks set to 2, and returns the ones that started.
- (NSArray<NSString *> *)startedURLsForURLStrings:(NSArray<NSString *> *)URLStrings
                        reservedLocalLoadingTasks:(NSUInteger)reservedLocalLoadingTasks
{
  RCTImageLoaderTestsStalledHandler *handler = [RCTImageLoaderTestsStalledHandler new];

  RCTNetworking *networking = [[RCTNetworking alloc]
      initWithHandlersProvider:^NSArray<id<RCTURLRequestHandler>> *(__unused RCTModuleRegistry *moduleRegistry) {
        return @[ (id<RCTURLRequestHandler>)handler ];
      }];
  [networking setValue:dispatch_queue_create("RCTImageLoaderQueueTests", DISPATCH_QUEUE_SERIAL) forKey:@"methodQueue"];
  NS_VALID_UNTIL_END_OF_SCOPE RCTImageLoaderTestsModuleRegistry *moduleRegistry =
      [RCTImageLoaderTestsModuleRegistry new];
  moduleRegistry.networking = networking;

  NS_VALID_UNTIL_END_OF_SCOPE RCTImageLoader *imageLoader = [[RCTImageLoader alloc] initWithRedirectDelegate:nil
      loadersProvider:^NSArray<id<RCTImageURLLoader>> *(__unused RCTModuleRegistry *registry) {
        return @[];
      }
      decodersProvider:^NSArray<id<RCTImageDataDecoder>> *(__unused RCTModuleRegistry *registry) {
        return @[];
      }];
  [imageLoader setValue:moduleRegistry forKey:@"moduleRegistry"];
  imageLoader.maxConcurrentLoadingTasks = 2;

  imageLoader.reservedLocalLoadingTasks = reservedLocalLoadingTasks;

  for (NSString *URLString in URLStrings) {
    [imageLoader loadImageWithURLRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:URLString]]
                                callback:^(__unused NSError *error, __unused UIImage *image){
                                }];
  }

  // Give any request over the limit time to start if nothing holds it back.
  [NSThread sleepForTimeInterval:0.5];
  @synchronized(handler) {
    return [[handler.startedURLs valueForKey:@"absoluteString"] copy];
  }
}

- (void)testLocalFilesDoNotWaitForStalledDownloads
{
  NSArray<NSString *> *URLStrings = @[
    @"https://example.com/1.webp",
    @"https://example.com/2.webp",
    @"https://example.com/3.webp",
    @"file:///1.webp",
    @"file:///2.webp",
  ];
  NSArray<NSString *> *started = [self startedURLsForURLStrings:URLStrings reservedLocalLoadingTasks:1];
  NSArray<NSString *> *expected = @[ URLStrings[0], URLStrings[1], URLStrings[3] ];
  XCTAssertEqualObjects(started, expected);
}

- (void)testDownloadsDoNotWaitForReservedLocalTasks
{
  NSArray<NSString *> *URLStrings = @[
    @"file:///1.webp",
    @"file:///2.webp",
    @"https://example.com/1.webp",
    @"file:///3.webp",
  ];
  NSArray<NSString *> *started = [self startedURLsForURLStrings:URLStrings reservedLocalLoadingTasks:1];
  XCTAssertEqualObjects(started, [URLStrings subarrayWithRange:NSMakeRange(0, 3)]);
}

- (void)testReservedLocalTasksCanBeTurnedOff
{
  NSArray<NSString *> *URLStrings =
      @[ @"https://example.com/1.webp", @"https://example.com/2.webp", @"file:///1.webp" ];
  NSArray<NSString *> *started = [self startedURLsForURLStrings:URLStrings reservedLocalLoadingTasks:0];
  XCTAssertEqualObjects(started, [URLStrings subarrayWithRange:NSMakeRange(0, 2)]);
}

@end
